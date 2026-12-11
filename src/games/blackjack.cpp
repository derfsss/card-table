// Blackjack (docs/rules/blackjack.md): 1-5 players, each against a computer
// dealer who is not a seat. Bets from 1000 chips; hit, stand, double, split
// and insurance; the dealer draws to 17. The game lasts a set number of
// rounds, or until everyone is broke; the most chips wins.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using chips::chipsText;
using chips::listCards;

enum Opt { kOptDecks, kOptSoft17, kOptInsurance, kOptRounds, kOptDoubleAfterSplit };
// A bet is chosen (kBet, may be changed) and then confirmed (kReady); the
// cards are dealt when every player is ready. Until then bets are secret.
enum ActType { kBet = 0, kInsure = 1, kHit = 2, kStand = 3, kDouble = 4, kSplit = 5, kReady = 6 };
enum Phase { kBetting, kInsurance, kPlaying, kOver };
enum ZoneId { kZoneDealer = 1, kZoneShoe = 2, kZoneDiscards = 3, kZoneBox = 100 }; // + seat * 10 + hand
enum ButtonId { kBtnBet = 1, kBtnReady = 10, kBtnInsure = 20, kBtnNoInsure = 21, kBtnHit = 30, kBtnStand, kBtnDouble, kBtnSplit };

constexpr int kStartChips = 1000;
constexpr int kBets[] = {10, 20, 50, 100, 200, 500}; // all even, so 3 to 2 and half bets are whole chips
constexpr int kBetCount = 6;
constexpr int kMinBet = 10;
constexpr int kMaxHands = 4; // splitting to at most four hands
constexpr float kMyHandsLeft = 470, kMyHandsRight = 1080; // the viewer's hands (the log is to the right)

template <class T> T& at(std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }
template <class T> const T& at(const std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }

// The count of a card: Ace 1 (or 11), picture cards 10.
int pointsOf(Card c) {
    const int r = rankOf(c);
    if (r == kAce) return 1;
    return r >= 10 ? 10 : r;
}

struct Total {
    int value = 0;
    bool soft = false; // an Ace counts 11
};
Total totalOf(const std::vector<Card>& cs) {
    int sum = 0;
    bool ace = false;
    for (Card c : cs) {
        sum += pointsOf(c);
        ace = ace || rankOf(c) == kAce;
    }
    if (ace && sum + 10 <= 21) return {sum + 10, true};
    return {sum, false};
}
std::string totalText(const std::vector<Card>& cs) {
    const Total t = totalOf(cs);
    if (t.value > 21) return "bust";
    return (t.soft && t.value < 21 ? "soft " : "") + std::to_string(t.value);
}

// "Queen, 6, Ace": the ranks of a hand, for the round summary.
std::string rankList(const std::vector<Card>& cs) {
    std::string s;
    for (Card c : cs) s += (s.empty() ? "" : ", ") + std::string(rankName(rankOf(c)));
    return s;
}

struct Hand {
    std::vector<Card> cards;
    int bet = 0;
    bool doubled = false, fromSplit = false, splitAces = false, done = false, settled = false;
};

class Blackjack : public Match {
public:
    explicit Blackjack(const Setup& s) : Match(s) {
        const int n = seats();
        chips_.assign(static_cast<size_t>(n), kStartChips);
        pending_.assign(static_cast<size_t>(n), 0);
        ready_.assign(static_cast<size_t>(n), 0);
        insurance_.assign(static_cast<size_t>(n), 0);
        insureDecided_.assign(static_cast<size_t>(n), true);
        net_.assign(static_cast<size_t>(n), 0);
        out_.assign(static_cast<size_t>(n), false);
        hands_.assign(static_cast<size_t>(n), {});
        shoe_ = makeDeck(packs());
        rng_.shuffle(shoe_);
        startRound();
    }
    Blackjack(const Setup& s, const chips::BlackjackPosition& p) : Blackjack(s) {
        const int n = seats();
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(n), kStartChips);
        for (int i = 0; i < n; ++i) at(out_, i) = at(chips_, i) < kMinBet;
        round_ = p.round;
        log_.clear();
        // The given cards come off the shoe first.
        for (Card c : p.next) {
            auto it = std::find(shoe_.begin(), shoe_.end(), c);
            if (it != shoe_.end()) shoe_.erase(it);
        }
        for (auto it = p.next.rbegin(); it != p.next.rend(); ++it) shoe_.push_back(*it);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Blackjack>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        if (phase_ == kBetting) {
            for (int s = 0; s < seats(); ++s)
                if (!at(out_, s) && !at(ready_, s)) w.push_back(s);
        } else if (phase_ == kInsurance) {
            for (int s = 0; s < seats(); ++s)
                if (!at(insureDecided_, s)) w.push_back(s);
        } else if (phase_ == kPlaying) {
            w.push_back(turn_);
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        const int s = a.seat;
        switch (a.type) {
        case kBet:
            return phase_ == kBetting && !at(out_, s) && !at(ready_, s) && a.args.size() == 1 && isBetAmount(a.args[0]) &&
                   a.args[0] <= at(chips_, s) && a.args[0] != at(pending_, s);
        case kReady: return phase_ == kBetting && !at(out_, s) && !at(ready_, s) && a.args.empty() && at(pending_, s) > 0;
        case kInsure:
            return phase_ == kInsurance && !at(insureDecided_, s) && a.args.size() == 1 &&
                   (a.args[0] == 0 || (a.args[0] == 1 && mayInsure(s)));
        case kHit: return a.args.empty() && myHand(s) != nullptr;
        case kStand: return a.args.empty() && myHand(s) != nullptr;
        case kDouble: return a.args.empty() && mayDouble(s);
        case kSplit: return a.args.empty() && maySplit(s);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        const int types[] = {kHit, kStand, kDouble, kSplit};
        if (phase_ == kBetting) {
            v.push_back({kReady, seat, {}});
            for (int b : kBets) v.push_back({kBet, seat, {b}});
        }
        else if (phase_ == kInsurance)
            for (int i = 1; i >= 0; --i) v.push_back({kInsure, seat, {i}});
        else
            for (int t : types) v.push_back({t, seat, {}});
        std::vector<Action> ok;
        for (const Action& a : v)
            if (isLegal(a)) ok.push_back(a);
        return ok;
    }

    std::vector<int> standings() const override { return chips::standingsByChips(chips_, outOrder_); }
    std::string resultScore(int s) const override { return chipsText(at(chips_, s)) + (at(out_, s) ? " (out)" : ""); }
    std::string resultText() const override {
        if (seats() == 1) {
            const int c = at(chips_, 0);
            if (c > kStartChips) return seatName(0) + " beats the dealer: " + chipsText(c) + ", up " + std::to_string(c - kStartChips) + ".";
            if (c == kStartChips) return seatName(0) + " breaks even with " + chipsText(c) + ".";
            return seatName(0) + " ends with " + chipsText(c) + (c < kMinBet ? ": broke." : ", down " + std::to_string(kStartChips - c) + ".");
        }
        return chips::resultByChips(*this, chips_, outOrder_);
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Blackjack. You play against the dealer, not the other players: get closer to 21 "
                     "than the dealer without going over. Number cards count their number, picture cards 10, and "
                     "an Ace 1 or 11. You start with " + chipsText(kStartChips) + "; the game lasts " +
                         std::to_string(rounds()) + " rounds, and the most chips wins.",
                     kPointNothing});
        t.push_back({"This is your betting box. Each round starts with your bet, before any cards are dealt. Your "
                     "cards come here, face up, with your total and your bet above them.",
                     kZoneBox + v * 10});
        t.push_back({"The dealer plays here. The dealer takes one card face up and one face down (the hole card), "
                     "and plays last, by fixed rules: draw to 16, stand on 17" +
                         std::string(hitsSoft17() ? " (but hit a soft 17, one with an Ace counted 11)." : " or more."),
                     kZoneDealer});
        t.push_back({"The cards come from the shoe: " + std::to_string(packs()) + (packs() == 1 ? " pack" : " packs") +
                         " shuffled together. When it runs low the used cards are shuffled back in.",
                     kZoneShoe});
        t.push_back({"On your turn: Hit takes another card; Stand keeps what you have; Double doubles your bet for "
                     "exactly one more card; Split turns a pair into two hands, each with your bet. Go over 21 "
                     "and you lose at once, whatever the dealer does.",
                     kPointButtons});
        t.push_back({"Two cards making 21 (an Ace and a ten or picture card) is a blackjack: it pays 3 to 2. A win "
                     "pays even money, and a tie (a push) gives your bet back." +
                         std::string(insuranceOn() ? " When the dealer shows an Ace you may take insurance against "
                                                     "a dealer blackjack." : ""),
                     kPointNothing});
        t.push_back({"Your name plate shows your chips.", kPointTags});
        t.push_back({"The round, the rules and everyone's chips are here.", kPointSidebar});
        t.push_back({"Every card dealt and every result is written here.", kPointLog});
        t.push_back({"This line always says what to do now.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (phase_ == kBetting) {
            if (at(ready_, seat)) return "You have bet " + std::to_string(at(pending_, seat)) + ". Waiting for the others to bet.";
            if (at(pending_, seat) > 0)
                return "Your bet is " + std::to_string(at(pending_, seat)) +
                       ". Press Deal to play the round with it, or press another Bet button to change it.";
            return "Choose your bet for this round with the Bet buttons, then press Deal. You have " + chipsText(at(chips_, seat)) +
                   ". The bet is taken from your chips; win and you get it back with as much again. A small bet of "
                   "about a twentieth of your chips lets you play many rounds.";
        }
        if (phase_ == kInsurance) {
            if (at(insureDecided_, seat)) return "Waiting for the others to decide on insurance.";
            return "The dealer shows an Ace. Insurance is a side bet of half your bet that the dealer's hole card "
                   "is a ten or picture card (a dealer blackjack); it pays 2 to 1. Fewer than a third of the "
                   "cards are tens, so it usually loses: most players say no.";
        }
        if (seat != turn_ || myHand(seat) == nullptr) return waitingText();
        const Hand& h = *myHand(seat);
        const Total t = totalOf(h.cards);
        const int up = upValue();
        std::string s = "Your " + std::string(at(hands_, seat).size() > 1 ? "hand " + std::to_string(handIdx_ + 1) + " " : "") +
                        "is " + totalText(h.cards) + " against the dealer's " + cardName(dealer_[0]) + ". ";
        if (maySplit(seat)) s += "You hold a pair, so you may Split it into two hands (another " + std::to_string(h.bet) +
                                 " chips). Always split Aces and Eights; never split Tens or Fives. ";
        if (mayDouble(seat)) s += "You may Double: twice the bet, and exactly one more card. Doubling on 10 or 11 is "
                                  "good when the dealer's card is lower. ";
        if (t.soft) s += "Your Ace counts 11 but can drop to 1, so a Hit can't bust you. ";
        else if (t.value >= 12 && t.value <= 16)
            s += up <= 6 ? "The dealer's low card often busts the dealer: standing on 12 to 16 is usually right. "
                         : "The dealer's high card will often make 17 or more: hitting 12 to 16 is usually right. ";
        else if (t.value <= 11) s += "You can't bust with one more card: Hit. ";
        else s += "With 17 or more, Stand. ";
        return s;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kBetting) {
            if (at(pending_, seat) > 0) return {kReady, seat, {}};
            return {kBet, seat, {chooseBet(seat, level, rng)}};
        }
        if (phase_ == kInsurance) {
            bool yes = false;
            if (level <= 1) yes = rng.below(2) == 0;
            else if (level >= 3) yes = trueCount() >= 3;
            return {kInsure, seat, {yes && mayInsure(seat) ? 1 : 0}};
        }
        if (phase_ != kPlaying || seat != turn_) return {};
        if (level <= 1) return beginnerPlay(seat, rng);
        return {strategy(seat, level >= 3), seat, {}};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>&) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const int view = seated ? viewer : 0;
        const auto waiting = waitingOn();

        // The dealer, the shoe and the discards along the top.
        Zone d;
        d.id = kZoneDealer;
        d.lay = Lay::Row;
        d.showEmpty = true;
        for (size_t i = 0; i < dealer_.size(); ++i) {
            SceneCard c;
            if (i == 1 && !holeShown_) c = SceneCard{kNoCard, false};
            else c.card = dealer_[i];
            c.dim = phase_ == kBetting; // last round's cards, greyed like the seats'
            d.cards.push_back(c);
        }
        const int dn = std::max(1, static_cast<int>(dealer_.size()));
        d.x = kScreenW / 2 - (dn * kCardW + (dn - 1) * 6) / 2;
        d.y = 120;
        if (dealer_.empty()) d.label = "Dealer";
        else if (phase_ == kBetting)
            d.label = "Last round: dealer " + (isNatural(dealer_) ? std::string("blackjack") : totalText(dealer_));
        else if (holeShown_) d.label = "Dealer: " + (isNatural(dealer_) ? std::string("blackjack") : totalText(dealer_));
        else d.label = "Dealer shows " + std::string(upValue() == 11 ? "an Ace" : std::to_string(upValue()));
        sc.zones.push_back(d);

        Zone shoe;
        shoe.id = kZoneShoe;
        shoe.lay = Lay::Pile;
        shoe.x = 1070; // right of the upper-right seat's hands
        shoe.y = 120;
        shoe.label = "Shoe";
        shoe.showEmpty = true;
        if (!shoe_.empty()) shoe.cards.push_back(SceneCard{kNoCard, false});
        shoe.count = static_cast<int>(shoe_.size());
        sc.zones.push_back(shoe);

        Zone disc;
        disc.id = kZoneDiscards;
        disc.lay = Lay::Pile;
        disc.x = 1160;
        disc.y = 120;
        disc.label = "Used";
        disc.showEmpty = true;
        if (!discards_.empty()) disc.cards.push_back(SceneCard{kNoCard, false});
        disc.count = static_cast<int>(discards_.size());
        sc.zones.push_back(disc);

        // Each seat's betting box: its hands, face up, with total and bet.
        for (int s = 0; s < n; ++s) {
            const bool me = s == view;
            const float scale = me ? 1.0f : 0.6f;
            float cx, y;
            float tagX, tagY;
            if (me) {
                // The plate at the left of the hands, which start beside it.
                cx = kScreenW / 2;
                y = 590;
                tagX = kMyHandsLeft - 90;
                tagY = 640;
            } else {
                const auto p = otherPlace(s, view);
                cx = p.first;
                y = p.second;
                tagX = cx;
                tagY = y + 92;
            }
            const auto& hs = at(hands_, s);
            const int k = std::max(1, static_cast<int>(hs.size()));
            // The viewer's hands run right from beside the name plate, clear of the log.
            const float slot = me ? std::min(340.0f, (kMyHandsRight - kMyHandsLeft) / static_cast<float>(k))
                                  : std::min(200.0f, 440.0f / static_cast<float>(k));
            const float handW = slot - (me ? 24 : 10);
            for (int h = 0; h < k; ++h) {
                Zone z;
                z.id = kZoneBox + s * 10 + h;
                z.lay = Lay::Fan;
                z.scale = scale;
                z.w = handW;
                z.showEmpty = true;
                const Hand* hand = h < static_cast<int>(hs.size()) ? &hs[static_cast<size_t>(h)] : nullptr;
                const bool current = phase_ == kPlaying && s == turn_ && h == handIdx_;
                if (hand)
                    for (Card c : hand->cards) {
                        SceneCard sc1;
                        sc1.card = c;
                        sc1.glow = current;
                        sc1.dim = phase_ == kBetting; // last round's cards
                        z.cards.push_back(sc1);
                    }
                const float cardW = kCardW * scale;
                const int nc = std::max(1, static_cast<int>(z.cards.size()));
                float step = cardW * 0.62f;
                if (nc > 1) step = std::min(step, (handW - cardW) / static_cast<float>(nc - 1));
                const float width = cardW + step * static_cast<float>(nc - 1);
                const float left = me ? kMyHandsLeft + slot * static_cast<float>(h)
                                      : cx - slot * static_cast<float>(k) / 2 + slot * static_cast<float>(h);
                z.x = me ? left : left + (slot - width) / 2;
                z.y = y;
                z.w = width; // the label centres over the cards
                z.label = boxLabel(s, h, hand, viewer);
                sc.zones.push_back(z);
            }
            SeatTag t;
            t.seat = s;
            t.x = tagX;
            t.y = tagY;
            t.active = std::find(waiting.begin(), waiting.end(), s) != waiting.end();
            t.line2 = tagLine(s);
            sc.tags.push_back(t);
        }

        // The prompt and the buttons.
        const bool myTurn = seated && std::find(waiting.begin(), waiting.end(), viewer) != waiting.end();
        switch (phase_) {
        case kBetting:
            if (myTurn) {
                const int b = at(pending_, viewer);
                sc.prompt = b > 0 ? "Round " + std::to_string(round_) + ": your bet is " + std::to_string(b) +
                                        ". Press Deal, or choose another bet."
                                  : "Round " + std::to_string(round_) + ": choose your bet (you have " +
                                        chipsText(at(chips_, viewer)) + "), then press Deal.";
                for (int i = 0; i < kBetCount; ++i)
                    sc.buttons.push_back({kBtnBet + i, "Bet " + std::to_string(kBets[i]),
                                          kBets[i] <= at(chips_, viewer) && kBets[i] != b});
                sc.buttons.push_back({kBtnReady, "Deal", b > 0});
            } else if (seated && !at(out_, viewer)) {
                sc.prompt = "You bet " + std::to_string(at(pending_, viewer)) + ". Waiting for the others to bet.";
            } else {
                sc.prompt = "Waiting for the bets.";
            }
            break;
        case kInsurance:
            if (myTurn) {
                sc.prompt = "The dealer shows an Ace. Take insurance for " + std::to_string(insuranceCost(viewer)) + "?";
                sc.buttons.push_back({kBtnInsure, "Insure for " + std::to_string(insuranceCost(viewer)), mayInsure(viewer)});
                sc.buttons.push_back({kBtnNoInsure, "No insurance"});
            } else {
                sc.prompt = "Waiting for the others to decide on insurance.";
            }
            break;
        case kPlaying:
            if (myTurn) {
                const Hand& h = *myHand(viewer);
                sc.prompt = std::string(at(hands_, viewer).size() > 1 ? "Hand " + std::to_string(handIdx_ + 1) + ": you have " : "You have ") +
                            totalText(h.cards) + " against the dealer's " + shortUp() + ". " +
                            (mayDouble(viewer) && maySplit(viewer) ? "Hit, stand, double or split?"
                             : mayDouble(viewer)                   ? "Hit, stand or double?"
                             : maySplit(viewer)                    ? "Hit, stand or split?"
                                                                   : "Hit or stand?");
                sc.buttons.push_back({kBtnHit, "Hit"});
                sc.buttons.push_back({kBtnStand, "Stand"});
                sc.buttons.push_back({kBtnDouble, "Double", mayDouble(viewer)});
                sc.buttons.push_back({kBtnSplit, "Split", maySplit(viewer)});
            } else {
                sc.prompt = waitingText();
            }
            break;
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Round " + std::to_string(std::min(round_, rounds())) + " of " + std::to_string(rounds()));
        // Short lines, so none wraps mid-phrase.
        sc.sidebar.push_back(countOf(packs(), "pack") + " in the shoe");
        sc.sidebar.push_back(std::string("Dealer ") + (hitsSoft17() ? "hits" : "stands on") + " soft 17");
        sc.sidebar.push_back("Blackjack pays 3 to 2");
        if (insuranceOn()) sc.sidebar.push_back("Insurance pays 2 to 1");
        sc.sidebar.push_back("Bets " + std::to_string(kMinBet) + " to " + std::to_string(kBets[kBetCount - 1]));
        if (n > 1) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Chips:");
            for (int s : standings()) sc.sidebar.push_back(seatName(s) + ": " + std::to_string(at(chips_, s)) + (at(out_, s) ? " (out)" : ""));
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || p.kind != Pick::ButtonPick) return r;
        Action a{-1, viewer, {}};
        if (p.button >= kBtnBet && p.button < kBtnBet + kBetCount) a = {kBet, viewer, {kBets[p.button - kBtnBet]}};
        else if (p.button == kBtnReady) a.type = kReady;
        else if (p.button == kBtnInsure) a = {kInsure, viewer, {1}};
        else if (p.button == kBtnNoInsure) a = {kInsure, viewer, {0}};
        else if (p.button == kBtnHit) a.type = kHit;
        else if (p.button == kBtnStand) a.type = kStand;
        else if (p.button == kBtnDouble) a.type = kDouble;
        else if (p.button == kBtnSplit) a.type = kSplit;
        if (isLegal(a)) {
            r.act = true;
            r.action = a;
            sel.clear();
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int s = a.seat;
        switch (a.type) {
        case kBet:
            at(pending_, s) = a.args[0];
            return;
        case kReady:
            at(ready_, s) = 1;
            say("You bet " + std::to_string(at(pending_, s)) + ".", s);
            if (waitingOn().empty()) deal();
            else say(seatName(s) + " is ready.");
            return;
        case kInsure:
            at(insureDecided_, s) = true;
            if (a.args[0] == 1) {
                const int cost = insuranceCost(s);
                at(insurance_, s) = cost;
                at(chips_, s) -= cost;
                say(seatName(s) + " takes insurance for " + std::to_string(cost) + ".");
            } else {
                say(seatName(s) + " declines insurance.");
            }
            if (waitingOn().empty()) afterInsurance();
            return;
        case kHit: {
            Hand& h = at(at(hands_, s), handIdx_);
            const Card c = draw();
            h.cards.push_back(c);
            const Total t = totalOf(h.cards);
            say(seatName(s) + " hits: " + cardName(c) + ", " + (t.value > 21 ? "bust with " + std::to_string(t.value) : totalText(h.cards)) + ".");
            if (t.value >= 21) h.done = true;
            advance();
            return;
        }
        case kStand: {
            Hand& h = at(at(hands_, s), handIdx_);
            say(seatName(s) + " stands on " + std::to_string(totalOf(h.cards).value) + ".");
            h.done = true;
            advance();
            return;
        }
        case kDouble: {
            Hand& h = at(at(hands_, s), handIdx_);
            at(chips_, s) -= h.bet;
            h.bet *= 2;
            h.doubled = true;
            const Card c = draw();
            h.cards.push_back(c);
            const Total t = totalOf(h.cards);
            say(seatName(s) + " doubles to " + std::to_string(h.bet) + " and draws " + cardName(c) + ": " +
                (t.value > 21 ? "bust with " + std::to_string(t.value) : totalText(h.cards)) + ".");
            h.done = true;
            advance();
            return;
        }
        case kSplit: {
            auto& hs = at(hands_, s);
            Hand& h = at(hs, handIdx_);
            at(chips_, s) -= h.bet;
            Hand second;
            second.bet = h.bet;
            second.fromSplit = h.fromSplit = true;
            const bool aces = rankOf(h.cards[0]) == kAce;
            second.splitAces = h.splitAces = aces;
            second.cards.push_back(h.cards[1]);
            h.cards.pop_back();
            h.cards.push_back(draw());
            second.cards.push_back(draw());
            say(seatName(s) + " splits " + rankPlural(rankOf(h.cards[0])) + ": " + cardName(h.cards[1]) + " and " +
                cardName(second.cards[1]) + " are dealt to the two hands.");
            hs.insert(hs.begin() + handIdx_ + 1, second);
            // Split Aces take one card each; a hand of 21 needs nothing more.
            for (int i = handIdx_; i <= handIdx_ + 1; ++i) {
                Hand& x = at(hs, i);
                if (aces || totalOf(x.cards).value == 21) x.done = true;
            }
            if (aces) say("Split Aces take one card each.");
            advance();
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown to everyone: the shoe and the dealer's hole card.
        std::vector<Card*> slots;
        for (Card& c : shoe_) slots.push_back(&c);
        if (dealer_.size() > 1 && !holeShown_) slots.push_back(&dealer_[1]);
        shuffleSlots(slots, rng);
        // Other players' bets are secret until everyone has bet: any bet
        // they could afford, other than the real one. (Insurance choices are
        // announced as they are made, so there is nothing to hide there.)
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            if (phase_ == kBetting && at(pending_, s) > 0) {
                std::vector<int> can;
                for (int b : kBets)
                    if (b <= at(chips_, s) && b != at(pending_, s)) can.push_back(b);
                if (!can.empty()) at(pending_, s) = can[static_cast<size_t>(rng.below(static_cast<int>(can.size())))];
            }
        }
    }

private:
    std::vector<Card> shoe_, discards_, dealer_;
    std::vector<std::vector<Hand>> hands_;
    std::vector<int> chips_, pending_, ready_, insurance_, net_, outOrder_;
    std::vector<int> insureDecided_, out_; // flags

public:
    bool seatOut(int s) const override { return at(out_, s) != 0; }

private:
    Phase phase_ = kBetting;
    int round_ = 0, turn_ = 0, handIdx_ = 0;
    bool holeShown_ = false;

    int packs() const {
        static const int v[] = {6, 1, 2, 4, 8};
        return v[std::clamp(setup_.opt(kOptDecks), 0, 4)];
    }
    bool hitsSoft17() const { return setup_.opt(kOptSoft17) == 1; }
    bool insuranceOn() const { return setup_.opt(kOptInsurance) == 0; }
    int rounds() const {
        static const int v[] = {10, 5, 20, 50};
        return v[std::clamp(setup_.opt(kOptRounds), 0, 3)];
    }
    bool doubleAfterSplit() const { return setup_.opt(kOptDoubleAfterSplit) == 0; }

    static bool isBetAmount(int b) {
        for (int x : kBets)
            if (x == b) return true;
        return false;
    }
    static std::string rankPlural(int r) {
        static const char* const w[] = {"Twos", "Threes", "Fours", "Fives", "Sixes", "Sevens", "Eights",
                                        "Nines", "Tens", "Jacks", "Queens", "Kings", "Aces"};
        return r >= 2 && r <= 14 ? w[r - 2] : "?";
    }
    static bool isNatural(const std::vector<Card>& cs) { return cs.size() == 2 && totalOf(cs).value == 21; }
    bool handNatural(int s, const Hand& h) const { return !h.fromSplit && at(hands_, s).size() == 1 && isNatural(h.cards); }

    // The dealer's up card as a value 2..11 (Ace 11).
    int upValue() const {
        if (dealer_.empty()) return 0;
        const int p = pointsOf(dealer_[0]);
        return p == 1 ? 11 : p;
    }
    // Whose turn it is; after the last seat (turn_ == seats()) it is the
    // dealer's, as on the table frozen behind the end-of-round box.
    std::string waitingText() const {
        return turn_ >= 0 && turn_ < seats() ? "Waiting for " + seatName(turn_) + "." : "The dealer plays.";
    }
    std::string shortUp() const { return dealer_.empty() ? "?" : cardName(dealer_[0]); }

    const Hand* myHand(int s) const {
        if (phase_ != kPlaying || s != turn_) return nullptr;
        const auto& hs = at(hands_, s);
        if (handIdx_ < 0 || handIdx_ >= static_cast<int>(hs.size())) return nullptr;
        const Hand& h = at(hs, handIdx_);
        return h.done ? nullptr : &h;
    }
    bool mayDouble(int s) const {
        const Hand* h = myHand(s);
        return h && h->cards.size() == 2 && !h->splitAces && at(chips_, s) >= h->bet && (!h->fromSplit || doubleAfterSplit());
    }
    bool maySplit(int s) const {
        const Hand* h = myHand(s);
        return h && h->cards.size() == 2 && rankOf(h->cards[0]) == rankOf(h->cards[1]) && !h->splitAces &&
               static_cast<int>(at(hands_, s).size()) < kMaxHands && at(chips_, s) >= h->bet;
    }
    int insuranceCost(int s) const { return at(hands_, s).empty() ? 0 : at(hands_, s)[0].bet / 2; }
    bool mayInsure(int s) const { return insuranceCost(s) > 0 && at(chips_, s) >= insuranceCost(s); }

    Card draw() {
        if (shoe_.empty()) {
            shoe_ = discards_;
            discards_.clear();
            if (shoe_.empty()) shoe_ = makeDeck(1); // cannot happen with the seat and hand limits
            rng_.shuffle(shoe_);
            say("The shoe is empty: the used cards are shuffled into a new shoe.");
        }
        const Card c = shoe_.back();
        shoe_.pop_back();
        return c;
    }

    std::string boxLabel(int s, int index, const Hand* h, int viewer) const {
        if (at(out_, s)) return index == 0 ? "Out" : "";
        if (phase_ == kBetting) {
            if (index > 0) return "";
            if (s == viewer && at(pending_, s) > 0) return "Bet " + std::to_string(at(pending_, s)) + (at(ready_, s) ? "" : "?");
            if (at(ready_, s)) return "Bet placed";
            return at(pending_, s) > 0 ? "Choosing a bet" : "No bet yet";
        }
        if (!h) return "";
        std::string l = handNatural(s, *h) ? "Blackjack" : totalText(h->cards);
        l += " - bet " + std::to_string(h->bet);
        return l;
    }
    std::string tagLine(int s) const {
        std::string l = chipsText(at(chips_, s));
        if (at(out_, s)) return l + " - out";
        if (phase_ == kBetting) l += at(ready_, s) ? " - ready" : " - betting";
        if (at(insurance_, s) > 0 && phase_ != kBetting) l += " - insured";
        return l;
    }

    // Others round the betting arc, clockwise from the viewer's left.
    std::pair<float, float> otherPlace(int s, int viewer) const {
        const int n = seats();
        const int rel = ((s - viewer) % n + n) % n; // 1 .. n-1
        static const float pos[4][2] = {{310, 365}, {340, 215}, {940, 215}, {970, 365}}; // the lower ones clear of the buttons
        static const int pick1[] = {0}, pick2[] = {0, 3}, pick3[] = {0, 1, 3}, pick4[] = {0, 1, 2, 3};
        static const int* const picks[] = {pick1, pick1, pick2, pick3, pick4};
        const int others = n - 1;
        const int slot = picks[std::clamp(others, 1, 4)][std::clamp(rel - 1, 0, 3)];
        return {pos[slot][0], pos[slot][1]};
    }

    // ---- The round ------------------------------------------------------------

    void startRound() {
        ++round_;
        bool anyone = false;
        for (int s = 0; s < seats(); ++s) anyone = anyone || !at(out_, s);
        if (round_ > rounds() || !anyone) {
            round_ = std::min(round_, rounds());
            phase_ = kOver;
            say(resultText());
            return;
        }
        phase_ = kBetting;
        std::fill(pending_.begin(), pending_.end(), 0);
        std::fill(ready_.begin(), ready_.end(), 0);
        say("Round " + std::to_string(round_) + ": place your bets.");
    }

    void deal() {
        const int n = seats();
        // The last round's cards go to the used pile.
        for (auto& hs : hands_)
            for (const Hand& h : hs) discards_.insert(discards_.end(), h.cards.begin(), h.cards.end());
        discards_.insert(discards_.end(), dealer_.begin(), dealer_.end());
        dealer_.clear();
        holeShown_ = false;
        // Past the cut card (a quarter of the shoe left): shuffle everything.
        const int total = packs() * 52;
        if (static_cast<int>(shoe_.size()) < total / 4 + 10) {
            shoe_.insert(shoe_.end(), discards_.begin(), discards_.end());
            discards_.clear();
            rng_.shuffle(shoe_);
            say("The cut card is out: the dealer shuffles the shoe.");
        }
        for (int s = 0; s < n; ++s) {
            at(hands_, s).clear();
            at(insurance_, s) = 0;
            at(net_, s) = 0;
            at(insureDecided_, s) = true;
            if (at(out_, s)) continue;
            Hand h;
            h.bet = at(pending_, s);
            at(chips_, s) -= h.bet;
            at(hands_, s).push_back(h);
            say(seatName(s) + " bets " + std::to_string(h.bet) + ".");
        }
        for (int round = 0; round < 2; ++round) {
            for (int s = 0; s < n; ++s)
                if (!at(hands_, s).empty()) at(hands_, s)[0].cards.push_back(draw());
            dealer_.push_back(draw());
        }
        for (int s = 0; s < n; ++s) {
            if (at(hands_, s).empty()) continue;
            const auto& cs = at(hands_, s)[0].cards;
            say(seatName(s) + " is dealt " + listCards(cs) + (isNatural(cs) ? ": blackjack!" : " (" + totalText(cs) + ")."));
        }
        say("The dealer shows the " + cardName(dealer_[0]) + ".");
        if (insuranceOn() && upValue() == 11) {
            bool any = false;
            for (int s = 0; s < n; ++s)
                if (mayInsure(s)) at(insureDecided_, s) = false, any = true;
            if (any) {
                phase_ = kInsurance;
                return;
            }
        }
        afterInsurance();
    }

    void afterInsurance() {
        const int n = seats();
        // The dealer peeks at the hole card under an Ace or a ten.
        if (upValue() >= 10 && isNatural(dealer_)) {
            holeShown_ = true;
            say("The dealer turns over the " + cardName(dealer_[1]) + ": blackjack!");
            for (int s = 0; s < n; ++s)
                if (at(insurance_, s) > 0) {
                    const int ins = at(insurance_, s);
                    at(chips_, s) += ins * 3;
                    at(net_, s) += ins * 2;
                    say(seatName(s) + "'s insurance pays " + std::to_string(ins * 2) + ".");
                }
            settle();
            return;
        }
        if (upValue() == 11) {
            say("The dealer peeks: no blackjack.");
            for (int s = 0; s < n; ++s)
                if (at(insurance_, s) > 0) {
                    at(net_, s) -= at(insurance_, s);
                    say(seatName(s) + " loses the insurance bet.");
                }
        } else if (upValue() == 10) {
            say("The dealer peeks: no blackjack.");
        }
        // Blackjacks are paid at once.
        for (int s = 0; s < n; ++s) {
            if (at(hands_, s).empty()) continue;
            Hand& h = at(hands_, s)[0];
            if (!isNatural(h.cards)) continue;
            const int win = h.bet * 3 / 2;
            at(chips_, s) += h.bet + win;
            at(net_, s) += win;
            h.done = h.settled = true;
            say(seatName(s) + "'s blackjack is paid " + std::to_string(win) + ".");
        }
        phase_ = kPlaying;
        turn_ = 0;
        handIdx_ = 0;
        advance();
    }

    // On to the next hand that still needs playing, or the dealer.
    void advance() {
        const int n = seats();
        while (turn_ < n) {
            const auto& hs = at(hands_, turn_);
            while (handIdx_ < static_cast<int>(hs.size()) && at(hs, handIdx_).done) ++handIdx_;
            if (handIdx_ < static_cast<int>(hs.size())) return;
            ++turn_;
            handIdx_ = 0;
        }
        dealerPlays();
    }

    void dealerPlays() {
        holeShown_ = true;
        say("The dealer turns over the " + cardName(dealer_[1]) + ": " + totalText(dealer_) + ".");
        bool live = false;
        for (int s = 0; s < seats(); ++s)
            for (const Hand& h : at(hands_, s)) live = live || (!h.settled && totalOf(h.cards).value <= 21);
        if (live) {
            while (true) {
                const Total t = totalOf(dealer_);
                if (t.value > 17 || (t.value == 17 && !(t.soft && hitsSoft17()))) break;
                const Card c = draw();
                dealer_.push_back(c);
                const Total u = totalOf(dealer_);
                say("The dealer draws " + cardName(c) + ": " + (u.value > 21 ? "bust with " + std::to_string(u.value) : totalText(dealer_)) + ".");
            }
            const Total t = totalOf(dealer_);
            if (t.value <= 21) say("The dealer stands on " + std::to_string(t.value) + ".");
        }
        settle();
    }

    // Pays or takes every bet still open, then ends the round.
    void settle() {
        const int n = seats();
        holeShown_ = true;
        const Total dt = totalOf(dealer_);
        const bool dealerBJ = isNatural(dealer_);
        std::ostringstream sum;
        sum << "Round " << round_ << " of " << rounds() << "\n\n";
        // A line a hand: the ranks (suits don't count), the total, the result.
        sum << "Dealer: " << rankList(dealer_) << " = " << (dealerBJ ? std::string("blackjack") : dt.value > 21 ? "bust" : std::to_string(dt.value))
            << "\n\n";
        std::vector<std::string> lines(static_cast<size_t>(n)); // each seat's hands and insurance
        std::vector<int> merged(static_cast<size_t>(n), 0);      // one hand, no insurance: chips on the same line
        for (int s = 0; s < n; ++s) {
            auto& hs = at(hands_, s);
            if (hs.empty()) continue;
            for (size_t i = 0; i < hs.size(); ++i) {
                Hand& h = hs[i];
                const int pv = totalOf(h.cards).value;
                const bool natural = handNatural(s, h);
                const bool paid = h.settled; // a blackjack paid before play
                std::string what;
                if (paid) {
                    what = "blackjack, wins " + std::to_string(h.bet * 3 / 2);
                } else if (pv > 21) {
                    at(net_, s) -= h.bet;
                    what = "bust, loses " + std::to_string(h.bet);
                } else if (dealerBJ) {
                    if (natural) {
                        at(chips_, s) += h.bet;
                        what = "blackjack against blackjack: push";
                    } else {
                        at(net_, s) -= h.bet;
                        what = std::to_string(pv) + ", loses " + std::to_string(h.bet);
                    }
                } else if (dt.value > 21 || pv > dt.value) {
                    at(chips_, s) += h.bet * 2;
                    at(net_, s) += h.bet;
                    what = std::to_string(pv) + ", wins " + std::to_string(h.bet);
                } else if (pv == dt.value) {
                    at(chips_, s) += h.bet;
                    what = std::to_string(pv) + ", push";
                } else {
                    at(net_, s) -= h.bet;
                    what = std::to_string(pv) + ", loses " + std::to_string(h.bet);
                }
                h.settled = h.done = true;
                if (!paid) say(seatName(s) + (hs.size() > 1 ? " (hand " + std::to_string(i + 1) + ")" : "") + ": " + what + ".");
                at(lines, s) += seatName(s) + (hs.size() > 1 ? " hand " + std::to_string(i + 1) : "") + ": " + rankList(h.cards) +
                                " = " + what + (hs.size() > 1 ? ".\n" : ".");
            }
            if (at(insurance_, s) > 0)
                at(lines, s) += (hs.size() > 1 ? "" : "\n") + seatName(s) + ": insurance " +
                                (dealerBJ ? "wins " + std::to_string(at(insurance_, s) * 2) : "loses " + std::to_string(at(insurance_, s))) +
                                ".\n";
            else if (hs.size() == 1)
                at(merged, s) = 1;
        }
        for (int s = 0; s < n; ++s) {
            if (at(out_, s)) continue;
            const int net = at(net_, s);
            if (at(merged, s)) sum << at(lines, s) << " Now " << chipsText(at(chips_, s)) << ".\n";
            else
                sum << at(lines, s) << seatName(s) << ": " << (net > 0 ? "+" : "") << net << " in all, now " << chipsText(at(chips_, s))
                    << ".\n";
            if (at(chips_, s) < kMinBet) {
                at(out_, s) = true;
                outOrder_.push_back(s);
                say(seatName(s) + " has too few chips to bet and is out.");
                sum << seatName(s) << " is out of chips.\n";
            }
        }
        holdTable(); // the box shows over this round, not the next
        phase_ = kBetting; // between rounds
        startRound();
        if (phase_ == kOver) sum << "\n" << resultText();
        pause(sum.str());
    }

    // ---- Computer players -----------------------------------------------------

    // The Hi-Lo count of every card seen since the shuffle: 2-6 +1, 10-A -1.
    int runningCount() const {
        int rc = 0;
        auto add = [&](Card c) {
            const int p = pointsOf(c);
            if (p >= 2 && p <= 6) ++rc;
            else if (p == 10 || p == 1) --rc;
        };
        for (Card c : discards_) add(c);
        for (const auto& hs : hands_)
            for (const Hand& h : hs)
                for (Card c : h.cards) add(c);
        for (size_t i = 0; i < dealer_.size(); ++i)
            if (i != 1 || holeShown_) add(dealer_[i]);
        return rc;
    }
    // Running count per pack left in the shoe (rounded towards zero).
    int trueCount() const {
        const int left = static_cast<int>(shoe_.size()) + (holeShown_ ? 0 : 1);
        const int packsLeft = std::max(1, (left + 26) / 52);
        return runningCount() / packsLeft;
    }

    int chooseBet(int seat, int level, tabletop::Rng& rng) const {
        const int c = at(chips_, seat);
        std::vector<int> can;
        for (int b : kBets)
            if (b <= c) can.push_back(b);
        auto snap = [&](int want) {
            int best = can[0];
            for (int b : can)
                if (b <= want) best = b;
            return best;
        };
        if (level <= 1) {
            // A random bet from the lower half of what it can afford.
            const int k = std::max(1, static_cast<int>(can.size() + 1) / 2);
            return can[static_cast<size_t>(rng.below(k))];
        }
        if (level == 2) return snap(c / 20);
        // Expert: a small unit, raised as the count rises.
        const int unit = std::max(kMinBet, c / 50);
        const int tc = trueCount();
        return snap(tc >= 2 ? unit * std::min(tc, 8) * 2 : unit);
    }

    Action beginnerPlay(int seat, tabletop::Rng& rng) const {
        // Plays like the dealer, hitting below 17, but now and then on a whim.
        if (rng.below(6) == 0) {
            const auto legal = legalActions(seat);
            return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
        }
        const Hand& h = *myHand(seat);
        return {totalOf(h.cards).value < 17 ? kHit : kStand, seat, {}};
    }

    // Basic strategy for a shoe game, dealer peeking; Expert also plays the
    // best-known count variations.
    int strategy(int seat, bool expert) const {
        const Hand& h = *myHand(seat);
        const Total t = totalOf(h.cards);
        const int up = upValue();
        const int tc = expert ? trueCount() : 0;
        const bool canD = mayDouble(seat), canP = maySplit(seat);
        auto dbl = [&](bool want, int otherwise) { return want && canD ? kDouble : otherwise; };
        if (canP) {
            const int r = rankOf(h.cards[0]);
            const int p = r == kAce ? 11 : std::min(r, 10);
            bool split = false;
            switch (p) {
            case 11: split = true; break;
            case 10: split = expert && ((up == 5 && tc >= 5) || (up == 6 && tc >= 4)); break;
            case 9: split = (up >= 2 && up <= 9 && up != 7); break;
            case 8: split = true; break;
            case 7: split = up <= 7; break;
            case 6: split = up <= 6; break;
            case 5: split = false; break;
            case 4: split = doubleAfterSplit() && (up == 5 || up == 6); break;
            default: split = up <= 7; break; // 2s and 3s
            }
            if (split) return kSplit;
        }
        if (t.soft) {
            const int v = t.value;
            if (v >= 20) return kStand;
            if (v == 19) return dbl(hitsSoft17() && up == 6, kStand);
            if (v == 18) {
                if (up >= 3 && up <= 6) return dbl(true, kStand);
                if (up == 2) return dbl(hitsSoft17(), kStand);
                return up <= 8 ? kStand : kHit;
            }
            if (v == 17) return dbl(up >= 3 && up <= 6, kHit);
            if (v >= 15) return dbl(up >= 4 && up <= 6, kHit);
            return dbl(up >= 5 && up <= 6, kHit);
        }
        const int v = t.value;
        if (v >= 17) return kStand;
        if (v >= 13) {
            if (expert) {
                if (v == 16 && up == 10 && tc >= 0) return kStand;
                if (v == 16 && up == 9 && tc >= 5) return kStand;
                if (v == 15 && up == 10 && tc >= 4) return kStand;
                if (v == 13 && up == 2 && tc <= -1) return kHit;
            }
            return up <= 6 ? kStand : kHit;
        }
        if (v == 12) {
            if (expert) {
                if (up == 2) return tc >= 3 ? kStand : kHit;
                if (up == 3) return tc >= 2 ? kStand : kHit;
                if (up == 4) return tc >= 0 ? kStand : kHit;
            }
            return up >= 4 && up <= 6 ? kStand : kHit;
        }
        if (v == 11) return dbl(up <= 10 || (expert && tc >= 1) || hitsSoft17(), kHit);
        if (v == 10) return dbl(up <= 9 || (expert && tc >= 4), kHit);
        if (v == 9) return dbl((up >= 3 && up <= 6) || (expert && ((up == 2 && tc >= 1) || (up == 7 && tc >= 3))), kHit);
        return kHit;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Blackjack>(s); }

} // namespace

namespace chips {
std::unique_ptr<Match> blackjackAt(const Setup& s, const BlackjackPosition& p) { return std::make_unique<Blackjack>(s, p); }
} // namespace chips

const GameInfo& blackjackInfo() {
    static const GameInfo info{
        "blackjack",
        "Blackjack",
        "Pub and casino",
        "Get closer to 21 than the dealer.",
        1,
        5,
        1,
        false,
        {
            {"decks", "Packs in the shoe", "How many packs are shuffled together.", {"Six", "One", "Two", "Four", "Eight"}, 0},
            {"soft17", "Soft 17", "What the dealer does with a soft 17 (an Ace counted 11).",
             {"Dealer stands", "Dealer hits"}, 0},
            {"insurance", "Insurance", "A side bet against a dealer blackjack when the dealer shows an Ace.",
             {"Offered", "Not offered"}, 0},
            {"rounds", "Game length", "How many rounds are played; the most chips wins.",
             {"10 rounds", "5 rounds", "20 rounds", "50 rounds"}, 0},
            {"das", "Double after splitting", "Whether a hand made by splitting may be doubled.", {"Allowed", "Not allowed"}, 0},
        },
        &create,
        295, // the first deal: 7 and 4 against the dealer's 5, a hand to double
    };
    return info;
}

} // namespace ct
