// Sevens (docs/rules/sevens.md), also Fan Tan, Domino or Parliament: 3-8
// players build the four suits out from the sevens, one card a turn; the
// first to play all their cards wins the hand.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

enum Opt { kOptPassing, kOptChips, kOptOpening, kOptAces, kOptLength };
enum ActType { kPlay = 0, kPass = 1 };
enum Phase { kPlaying, kOver };
enum ZoneId { kZoneRow = 1 }; // + row (0..3)
enum ButtonId { kBtnPass = 1 };

// The rows top to bottom: suits alternate colour, as in the hand.
constexpr int kRowSuit[4] = {kClubs, kDiamonds, kSpades, kHearts};
constexpr float kRowScale = 0.6f;
constexpr float kRowStep = kCardW * kRowScale + 6 * kRowScale;
// Rows far enough apart for each row's suit label above it.
constexpr float kRowTop = 165, kRowGap = 84;

class Sevens : public Match {
public:
    explicit Sevens(const Setup& s) : Match(s) {
        scores_.assign(static_cast<size_t>(seats()), 0);
        lastLeft_.assign(static_cast<size_t>(seats()), 0);
        dealer_ = seats() - 1;
        startHand();
    }
    Sevens(const Setup& s, const beatlay::SevensPosition& p) : Match(s) {
        const int n = seats();
        scores_ = p.scores.empty() ? std::vector<int>(static_cast<size_t>(n), 0) : p.scores;
        lastLeft_.assign(static_cast<size_t>(n), 0);
        hands_ = p.hands;
        hands_.resize(static_cast<size_t>(n));
        void_.assign(static_cast<size_t>(n), {});
        lo_.fill(0);
        hi_.fill(0);
        for (Card c : p.layout) place(c);
        pot_ = p.pot;
        handNo_ = 1;
        dealer_ = (p.turn + n - 1) % n;
        turn_ = p.turn;
        passRun_ = 0;
        phase_ = kPlaying;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Sevens>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kPlaying) return {turn_};
        return {};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kPlaying || a.seat != turn_) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        if (a.type == kPlay) return a.args.size() == 1 && hasCard(hand, a.args[0]) && fits(a.args[0]);
        if (a.type == kPass) return a.args.empty() && mayPass(a.seat);
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kPlaying || seat != turn_) return v;
        for (Card c : sortedHand(hands_[static_cast<size_t>(seat)], aceHigh() ? kAce : 1))
            if (fits(c)) v.push_back({kPlay, seat, {c}});
        if (mayPass(seat)) v.push_back({kPass, seat, {}});
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            const int pa = scores_[static_cast<size_t>(a)], pb = scores_[static_cast<size_t>(b)];
            if (pa != pb) return chips() ? pa > pb : pa < pb;
            return lastLeft_[static_cast<size_t>(a)] < lastLeft_[static_cast<size_t>(b)];
        });
        return order;
    }

    std::string resultText() const override {
        const int w = standings()[0];
        if (chips()) {
            const int c = scores_[static_cast<size_t>(w)];
            return seatName(w) + " wins, " + (c >= 0 ? "up " : "down ") + std::to_string(std::abs(c)) +
                   (std::abs(c) == 1 ? " chip!" : " chips!");
        }
        if (handsLimit() == 1) return seatName(w) + " wins!";
        const int p = scores_[static_cast<size_t>(w)];
        return seatName(w) + " wins with the fewest penalty points (" + std::to_string(p) + ") after " + lengthText() + ".";
    }

    std::string resultScore(int s) const override {
        const int v = scores_[static_cast<size_t>(s)];
        return chips() ? scoreText(v) : countOf(v, "penalty point");
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Sevens. The aim is to be the first to play all your cards. Everyone plays one card "
                     "at a time to a shared layout in the middle of the table. " +
                         (handsLimit() == 1 ? std::string("This is a one-hand game.") : "The game lasts " + lengthText() + "."),
                     kPointNothing});
        t.push_back({"These are your cards, sorted by suit. Cards you can play now are bright; the others are greyed "
                     "out.",
                     kZoneHand});
        t.push_back({"Each suit has its own row. A row starts with its Seven. After that the row grows one card at a "
                     "time: the Six and Eight of that suit, then the Five and Nine, and so on out to the " +
                         std::string(aceHigh() ? "Two and the Ace." : "Ace and the King."),
                     kZoneRow});
        t.push_back({"The other players sit round the table. You see how many cards each one holds.",
                     kZoneOpponent + (viewer + 1) % n});
        t.push_back({std::string(mustPlay() ? "If you can play, you must. If you can't, you pass. "
                                            : "You may pass even when you could play, to hold up the others "
                                              "(but not when everyone else has just passed). ") +
                         (chips() ? "Each pass costs a chip, paid into the pot; the winner of the hand takes the "
                                    "pot and a chip for every card the others still hold."
                                  : "When someone goes out, everyone else scores a penalty point for each card "
                                    "left in their hand."),
                     kPointNothing});
        t.push_back({"The scores and the rules in play are here.", kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"Click a bright card to play it, or press Pass. This line always says what to do now.",
                     kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        std::vector<Card> can;
        for (Card c : hands_[static_cast<size_t>(seat)])
            if (fits(c)) can.push_back(c);
        if (can.empty())
            return "None of your cards fits the layout: a row needs its Seven first, then the next card out from "
                   "either end of it. Press Pass" +
                   std::string(chips() ? " (it costs you a chip)." : ".");
        if (sevenOfDiamonds() && layoutEmpty()) return "The Seven of Diamonds opens the hand: click it to play it.";
        std::string t = "You can play " + (can.size() == 1 ? "one card" : std::to_string(can.size()) + " cards") +
                        " (the bright ones). ";
        t += "A good rule: play cards that lead towards more of your own cards in that suit, and hold back the "
             "ones that only open the way for others";
        t += mustPlay() ? "." : " - you may even pass to keep them stuck.";
        return t;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kPlaying) return {};
        if (level >= 3) return searchAction(seat, rng);
        if (level <= 1) {
            const auto legal = legalActions(seat);
            std::vector<Action> plays;
            for (const Action& a : legal)
                if (a.type == kPlay) plays.push_back(a);
            if (plays.empty()) return {kPass, seat, {}};
            return plays[static_cast<size_t>(rng.below(static_cast<int>(plays.size())))];
        }
        return heuristicAction(seat);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            const size_t k = hands_[static_cast<size_t>(s)].size();
            counts[static_cast<size_t>(s)] = static_cast<int>(k);
            std::string l = countOf(static_cast<long long>(k), "card");
            l += "   " + scoreText(scores_[static_cast<size_t>(s)]);
            if (s == dealer_) l += "   (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        for (int r = 0; r < 4; ++r) {
            const int suit = kRowSuit[r];
            Zone z;
            z.id = kZoneRow + r;
            z.lay = Lay::Row;
            z.scale = kRowScale;
            z.y = kRowTop + kRowGap * static_cast<float>(r);
            z.showEmpty = true;
            z.label = suitName(suit);
            if (!started(suit)) {
                z.x = columnX(7);
            } else {
                z.x = columnX(lo_[static_cast<size_t>(suit)]);
                for (int o = lo_[static_cast<size_t>(suit)]; o <= hi_[static_cast<size_t>(suit)]; ++o) {
                    SceneCard c;
                    c.card = cardAt(suit, o);
                    c.glow = c.card == lastCard_;
                    z.cards.push_back(c);
                }
            }
            sc.zones.push_back(z);
        }

        const bool myTurn = seated && phase_ == kPlaying && viewer == turn_;
        if (seated) {
            const auto shown = shownHand(viewer);
            std::function<bool(Card)> ok;
            if (myTurn) ok = [this](Card c) { return fits(c); };
            sc.zones.push_back(handZone(shown, ok, sel));
        }

        if (phase_ == kPlaying) {
            if (myTurn) {
                bool any = false;
                for (Card c : hands_[static_cast<size_t>(viewer)]) any = any || fits(c);
                if (!any) sc.prompt = "You can't play: press Pass" + std::string(chips() ? " (one chip to the pot)." : ".");
                else if (mustPlay() || !mayPass(viewer)) sc.prompt = "Click a bright card to play it to the layout.";
                else sc.prompt = "Click a bright card to play it, or pass to hold up the others.";
                sc.buttons.push_back({kBtnPass, chips() ? "Pass (pay a chip)" : "Pass", mayPass(viewer)});
            } else {
                sc.prompt = "Waiting for " + seatName(turn_) + ".";
            }
        } else {
            sc.prompt = resultText();
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (" + lengthText() + ")");
        sc.sidebar.push_back(std::string(aceHigh() ? "Aces high" : "Aces low") + "; " +
                             (mustPlay() ? "must play if able" : "passing allowed"));
        if (chips()) sc.sidebar.push_back("Pot: " + std::to_string(pot_) + (pot_ == 1 ? " chip" : " chips"));
        else sc.sidebar.push_back("Penalty: a point a card left");
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        if (p.kind == Pick::ButtonPick) {
            if (p.button == kBtnPass) act({kPass, viewer, {}});
            return r;
        }
        const auto shown = shownHand(viewer);
        if (p.kind != Pick::CardPick || p.zone != kZoneHand || p.index < 0 || p.index >= static_cast<int>(shown.size()))
            return r;
        act({kPlay, viewer, {shown[static_cast<size_t>(p.index)]}});
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        if (a.type == kPass) {
            ++passRun_;
            // A forced pass shows the seat holds none of the playable cards.
            if (mustPlay())
                for (Card c = 0; c < 52; ++c)
                    if (fits(c) && !hasCard(void_[static_cast<size_t>(a.seat)], c)) void_[static_cast<size_t>(a.seat)].push_back(c);
            if (chips()) {
                --scores_[static_cast<size_t>(a.seat)];
                ++pot_;
                note(seatName(a.seat) + " passes and pays a chip into the pot.");
            } else {
                note(seatName(a.seat) + " passes.");
            }
            turn_ = (a.seat + 1) % n;
            return;
        }
        const Card c = a.args[0];
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        removeCards(hand, {c});
        place(c);
        lastCard_ = c;
        passRun_ = 0;
        note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        if (hand.empty()) {
            endHand(a.seat);
            return;
        }
        turn_ = (a.seat + 1) % n;
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // The other hands are dealt again at random, keeping what everyone
        // knows: a player who had to pass holds none of the cards that were
        // playable then (cards never come back into a hand).
        const int n = seats();
        std::vector<Card> pool;
        std::vector<int> room(static_cast<size_t>(n), 0);
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            auto& h = hands_[static_cast<size_t>(s)];
            room[static_cast<size_t>(s)] = static_cast<int>(h.size());
            pool.insert(pool.end(), h.begin(), h.end());
            h.clear();
        }
        rng.shuffle(pool);
        // The cards with the fewest possible owners first.
        auto owners = [&](Card c) {
            int k = 0;
            for (int s = 0; s < n; ++s) k += s != seat && !hasCard(void_[static_cast<size_t>(s)], c);
            return k;
        };
        std::stable_sort(pool.begin(), pool.end(), [&](Card a, Card b) { return owners(a) < owners(b); });
        for (Card c : pool) {
            std::vector<int> ok, any;
            for (int s = 0; s < n; ++s) {
                if (s == seat || room[static_cast<size_t>(s)] == 0) continue;
                any.push_back(s);
                if (!hasCard(void_[static_cast<size_t>(s)], c)) ok.push_back(s);
            }
            const auto& from = ok.empty() ? any : ok;
            const int to = from[static_cast<size_t>(rng.below(static_cast<int>(from.size())))];
            hands_[static_cast<size_t>(to)].push_back(c);
            --room[static_cast<size_t>(to)];
        }
    }

private:
    std::vector<std::vector<Card>> hands_;
    std::vector<std::vector<Card>> void_; // per seat: cards it is known not to hold
    std::vector<int> scores_, lastLeft_;
    std::array<int, 4> lo_{}, hi_{}; // per suit: the ends of the row (0: not started)
    Phase phase_ = kPlaying;
    int handNo_ = 0, dealer_ = 0, turn_ = 0, passRun_ = 0, pot_ = 0;
    Card lastCard_ = kNoCard;
    bool quiet_ = false;

    bool mustPlay() const { return setup_.opt(kOptPassing) == 0; }
    bool chips() const { return setup_.opt(kOptChips) == 1; }
    bool sevenOfDiamonds() const { return setup_.opt(kOptOpening) == 1; }
    bool aceHigh() const { return setup_.opt(kOptAces) == 0; }
    int handsLimit() const {
        const int o = std::clamp(setup_.opt(kOptLength), 0, 3);
        return o == 0 ? 1 : o == 1 ? 3 : o == 2 ? 5 : seats();
    }
    std::string lengthText() const {
        const int h = handsLimit();
        return h == 1 ? "a one-hand game" : std::to_string(h) + " hands";
    }
    std::string scoreText(int v) const {
        if (chips()) return (v > 0 ? "+" : "") + std::to_string(v) + (std::abs(v) == 1 ? " chip" : " chips");
        return countOf(v, "pt");
    }

    void note(const std::string& t, int seat = -1) {
        if (!quiet_) say(t, seat);
    }

    // The card's place along its row: 2..14 with Aces high, 1..13 low.
    int ord(Card c) const { return aceHigh() ? rankOf(c) : lowRank(c); }
    Card cardAt(int suit, int o) const { return makeCard(suit, o == 1 ? kAce : o); }
    int minOrd() const { return aceHigh() ? 2 : 1; }
    // The Sevens' column in the middle of the table.
    float columnX(int o) const { return kScreenW / 2 - kCardW * kRowScale / 2 + static_cast<float>(o - 7) * kRowStep; }
    bool started(int suit) const { return lo_[static_cast<size_t>(suit)] != 0; }
    bool layoutEmpty() const {
        for (int s = 0; s < 4; ++s)
            if (started(s)) return false;
        return true;
    }
    void place(Card c) {
        const int s = suitOf(c), o = ord(c);
        if (!started(s)) lo_[static_cast<size_t>(s)] = hi_[static_cast<size_t>(s)] = o;
        lo_[static_cast<size_t>(s)] = std::min(lo_[static_cast<size_t>(s)], o);
        hi_[static_cast<size_t>(s)] = std::max(hi_[static_cast<size_t>(s)], o);
    }
    // May this card go on the layout now?
    bool fits(Card c) const {
        if (c < 0 || c >= 52) return false;
        if (sevenOfDiamonds() && layoutEmpty()) return c == makeCard(kDiamonds, 7);
        const int s = suitOf(c), o = ord(c);
        if (!started(s)) return o == 7;
        return o == lo_[static_cast<size_t>(s)] - 1 || o == hi_[static_cast<size_t>(s)] + 1;
    }
    bool canPlay(int seat) const {
        for (Card c : hands_[static_cast<size_t>(seat)])
            if (fits(c)) return true;
        return false;
    }
    // A pass is forced when you can't play. With passing allowed you may
    // also pass by choice, except when everyone else has just passed (so a
    // hand can't stall).
    bool mayPass(int seat) const {
        if (!canPlay(seat)) return true;
        return !mustPlay() && passRun_ < seats() - 1;
    }
    std::vector<Card> shownHand(int seat) const { return sortedHand(hands_[static_cast<size_t>(seat)], aceHigh() ? kAce : 1); }

    void startHand() {
        const int n = seats();
        ++handNo_;
        lo_.fill(0);
        hi_.fill(0);
        lastCard_ = kNoCard;
        passRun_ = 0;
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        void_.assign(static_cast<size_t>(n), {});
        for (size_t i = 0; i < deck.size(); ++i) hands_[static_cast<size_t>((dealer_ + 1 + static_cast<int>(i)) % n)].push_back(deck[i]);
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals.");
        if (chips()) {
            for (int s = 0; s < n; ++s) --scores_[static_cast<size_t>(s)];
            pot_ += n;
            note("Everyone puts a chip in the pot.");
        }
        turn_ = (dealer_ + 1) % n;
        if (sevenOfDiamonds())
            for (int s = 0; s < n; ++s)
                if (hasCard(hands_[static_cast<size_t>(s)], makeCard(kDiamonds, 7))) turn_ = s;
        phase_ = kPlaying;
    }

    void endHand(int winner) {
        const int n = seats();
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << "\n\n" << seatName(winner) << " is out first!\n";
        note(seatName(winner) + " has played every card and wins the hand!");
        int take = 0;
        for (int s = 0; s < n; ++s) {
            const int left = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            lastLeft_[static_cast<size_t>(s)] = left;
            if (s == winner) continue;
            if (chips()) {
                scores_[static_cast<size_t>(s)] -= left;
                take += left;
            } else {
                scores_[static_cast<size_t>(s)] += left;
            }
        }
        if (chips()) {
            scores_[static_cast<size_t>(winner)] += pot_ + take;
            sum << seatName(winner) << " takes the pot of " << pot_ << " and " << take << " for cards left.\n\n";
            note(seatName(winner) + " takes the pot (" + countOf(pot_, "chip") + ") and " + countOf(take, "chip") +
                 " for the cards left.");
            pot_ = 0;
        } else {
            sum << "\n";
        }
        for (int s = 0; s < n; ++s) {
            const int left = lastLeft_[static_cast<size_t>(s)];
            sum << seatName(s) << ": " << countOf(left, "card") << " left";
            if (!chips()) sum << "  +" << (s == winner ? 0 : left);
            sum << "   total " << scoreText(scores_[static_cast<size_t>(s)]) << "\n";
        }
        if (handNo_ >= handsLimit()) {
            phase_ = kOver;
            sum << "\n" << resultText();
            note(resultText());
            if (!quiet_) pause(sum.str());
            return;
        }
        if (!quiet_) pause(sum.str());
        dealer_ = (dealer_ + 1) % n;
        startHand();
    }

    // ---- Computer players -----------------------------------------------------

    // How good it is to play c now: cards that lead on to more of your own
    // cards in that suit are good; ones that only open the way for the
    // others are kept back.
    int playValue(int seat, Card c) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        const int s = suitOf(c), o = ord(c);
        int mine = 0, far = 0;
        for (Card h : hand) {
            if (suitOf(h) != s || h == c) continue;
            const int ho = ord(h);
            bool beyond;
            if (o == 7) beyond = true;
            else if (o > 7) beyond = ho > o;
            else beyond = ho < o;
            if (beyond) {
                ++mine;
                far = std::max(far, std::abs(ho - o));
            }
        }
        int v = mine * 10 + far * 3;
        if (mine == 0) v -= 25;                 // only helps the others
        if (o != 7 && hasCard(hand, cardAt(s, o > 7 ? o + 1 : o - 1))) v += 8; // the next one is mine
        if (o == 7) v -= 4;                     // a Seven opens two ways
        return v;
    }

    Action heuristicAction(int seat) const {
        Action best{kPass, seat, {}};
        int bestV = -(1 << 30);
        for (Card c : shownHand(seat)) {
            if (!fits(c)) continue;
            const int v = playValue(seat, c);
            if (v > bestV) bestV = v, best = {kPlay, seat, {c}};
        }
        // With passing allowed, hold up the others when every card would only
        // help them and the hand is still long.
        if (best.type == kPlay && !mustPlay() && mayPass(seat) && bestV < -15 &&
            hands_[static_cast<size_t>(seat)].size() > 3)
            return {kPass, seat, {}};
        return best;
    }

    void step(const Action& a) {
        if (isLegal(a)) doApply(a);
    }

    // The Expert: each legal move tried against the same guesses at the hidden
    // hands, the rest of the hand played out by Normal players.
    Action searchAction(int seat, tabletop::Rng& rng) const {
        const auto cands = legalActions(seat);
        if (cands.size() == 1) return cands[0];
        Sevens base(*this);
        base.log_.clear();
        base.history_.clear();
        base.quiet_ = true;
        const int sims = std::max(24, 320 / static_cast<int>(cands.size()));
        std::vector<Sevens> deals;
        for (int k = 0; k < sims; ++k) {
            deals.push_back(base);
            deals.back().hideFrom(seat, rng);
        }
        Action best = cands[0];
        long long bestValue = -(1LL << 60);
        for (const Action& a : cands) {
            long long total = 0;
            for (const Sevens& deal : deals) {
                Sevens sim(deal);
                const int hand = sim.handNo_;
                const int before = sim.scores_[static_cast<size_t>(seat)];
                sim.step(a);
                int guard = 0;
                while (sim.phase_ == kPlaying && sim.handNo_ == hand && ++guard < 600) sim.step(sim.heuristicAction(sim.turn_));
                const int left = sim.lastLeft_[static_cast<size_t>(seat)];
                if (sim.chips()) total += (sim.scores_[static_cast<size_t>(seat)] - before) * 10;
                else total += left == 0 ? 100 : -left * 3;
            }
            if (total > bestValue) best = a, bestValue = total;
        }
        return best;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Sevens>(s); }

} // namespace

namespace beatlay {
std::unique_ptr<Match> sevensAt(const Setup& s, const SevensPosition& p) { return std::make_unique<Sevens>(s, p); }
} // namespace beatlay

const GameInfo& sevensInfo() {
    static const GameInfo info{
        "sevens",
        "Sevens",
        "Shedding",
        "Build out from the sevens, suit by suit.",
        3,
        8,
        4,
        false,
        {
            {"passing", "Passing", "Whether you may pass when you could play.",
             {"Only when you can't play", "Allowed at any time"}, 0},
            {"chips", "Chips", "Play for a pot of chips instead of penalty points.",
             {"No: a penalty point a card left", "Chips: a chip a pass, winner takes all"}, 0},
            {"opening", "First card", "Who starts each hand.",
             {"The player left of the dealer", "The Seven of Diamonds opens"}, 0},
            {"aces", "Aces", "Where the Aces go in each row.", {"High (beyond the King)", "Low (beyond the Two)"}, 0},
            {"length", "Game length", "How many hands; the best total wins.",
             {"1 hand", "3 hands", "5 hands", "One deal each"}, 0},
        },
        &create,
        1,
    };
    return info;
}

} // namespace ct
