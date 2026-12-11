// Knockout Whist (docs/rules/knockoutwhist.md): seven hands of 7 cards down
// to 1. Take no trick in a hand and you are knocked out; the first to fail
// gets a "dog's life": one card, played on any trick they like. The player
// who took most tricks chooses the next hand's trumps.
#include <algorithm>
#include <sstream>

#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "families/tricks/trickmatch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using tricks::Mask;
using tricks::Play;

enum Opt { kOptDog, kOptTrumps };
enum ActType { kTrump = 0, kPlay = 1, kKnock = 2 };
enum Phase { kChoosing, kPlaying, kOver };
enum ButtonId { kBtnKnock = 1, kBtnSuit = 10 };
constexpr int kZoneTrumpCard = 1;
constexpr int kHands = 7;

class KnockoutWhist : public tricks::TrickMatch {
public:
    explicit KnockoutWhist(const Setup& s) : TrickMatch(s) {
        init();
        dealer_ = rng_.below(seats());
        startHand(-1);
    }

    // Tests: a deal set by hand (trumps from r.turnUp).
    KnockoutWhist(const Setup& s, const classic::Rig& r) : TrickMatch(s) {
        init();
        for (size_t i = 0; i < r.out.size() && i < out_.size(); ++i)
            if (r.out[i]) out_[i] = true, outHand_[i] = 1;
        handNo_ = r.handNo - 1;
        dealer_ = prevIn(r.dealer);
        startHand(-1);
        hands_ = r.hands;
        beginTrick(nextIn(dealer_));
        turnUp_ = r.turnUp;
        trump_ = suitOf(turnUp_);
        phase_ = kPlaying;
        stock_.clear();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<KnockoutWhist>(*this); }
    std::vector<int> stateList() const {
        std::vector<int> v = won_;
        for (int s = 0; s < seats(); ++s) v.push_back(out_[static_cast<size_t>(s)] ? 0 : 1);
        return v;
    }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        if (phase_ == kChoosing) return {chooser_};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats() || waitingOn().empty() || waitingOn()[0] != a.seat) return false;
        switch (a.type) {
        case kTrump: return phase_ == kChoosing && a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < 4;
        case kPlay: return phase_ == kPlaying && a.args.size() == 1 && hasCard(legalPlays(a.seat), a.args[0]);
        case kKnock: return phase_ == kPlaying && a.args.empty() && mayKnock(a.seat);
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (waitingOn().empty() || waitingOn()[0] != seat) return v;
        if (phase_ == kChoosing) {
            for (int s = 0; s < 4; ++s) v.push_back({kTrump, seat, {s}});
        } else {
            for (Card c : legalPlays(seat)) v.push_back({kPlay, seat, {c}});
            if (mayKnock(seat)) v.push_back({kKnock, seat, {}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        // The winner, then those still in, then the later knocked out; ties by tricks taken.
        auto key = [&](int s) {
            const long long first = s == winner_ ? 1 : 0;
            const long long still = out_[static_cast<size_t>(s)] ? outHand_[static_cast<size_t>(s)] : 100;
            return first * 1000000 + still * 1000 + gameTricks_[static_cast<size_t>(s)];
        };
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return key(a) > key(b); });
        return order;
    }

    std::string resultText() const override {
        if (winner_ < 0) return "No winner yet.";
        return seatName(winner_) + " wins: " + (handNo_ >= kHands ? "took the last trick." : "the last player left in.");
    }

    // With the game's tricks, which break ties between those out in the same hand.
    std::string resultScore(int s) const override {
        const std::string t = ", " + countOf(gameTricks_[static_cast<size_t>(s)], "trick");
        if (s == winner_) return "winner" + t;
        if (!out_[static_cast<size_t>(s)]) return "";
        return "out in hand " + std::to_string(std::min(outHand_[static_cast<size_t>(s)], kHands)) + t;
    }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int v = std::max(0, viewer);
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Knockout Whist. There are seven hands: 7 cards each in the first, then 6, and so "
                     "on down to 1. Win at least one trick in every hand, or you are knocked out! The last player "
                     "left in, or the winner of the single trick in the last hand, wins the game.",
                     kPointNothing});
        t.push_back({"These are your cards, sorted by suit. Only you can see them.", kZoneHand});
        t.push_back({"The other players sit around the table. Those knocked out have no cards and say so on their "
                     "name plates.",
                     kZoneOpponent + (v + 1) % seats()});
        if (turnUp_ != kNoCard)
            t.push_back({"In the first hand the card after the deal is turned up: its suit, " + suitWord(trump_) +
                             ", is trumps. Any trump beats any card of another suit.",
                         kZoneTrumpCard});
        t.push_back({"A trick: the leader plays any card, then each player in turn plays one. You must play the suit "
                     "led if you can; if you can't, any card will do. The highest trump wins, or if there is none, "
                     "the highest card of the suit led. The winner leads next.",
                     kPointNothing});
        t.push_back({std::string(trumpsChosen() ? "From the second hand on, whoever took the most tricks looks at "
                                                  "their new cards and chooses trumps. "
                                                : "Each hand a new card is turned up for trumps. ") +
                         (dogOn() ? "The first player to take no tricks gets a 'dog's life' instead of going out: "
                                    "one card in the next hand, which they may play on any trick they like (or "
                                    "knock to wait)."
                                  : ""),
                     kPointNothing});
        t.push_back({"The name plates show the tricks each player has taken this hand.", kPointTags});
        t.push_back({"The hand number, trumps and who is still in are here.", kPointSidebar});
        t.push_back({"Every card played is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line says what to do now. To play a card, click it.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (waitingOn()[0] != seat) return "Waiting for " + seatName(waitingOn()[0]) + ".";
        if (phase_ == kChoosing)
            return std::string(byCut_ ? "You tied for the most tricks last hand and won the cut"
                                      : "You took the most tricks last hand") +
                   ", so you choose trumps for this one. Look at your cards: "
                   "pick the suit you hold most of, or the one with your highest cards. Trumps beat every other "
                   "suit, so a long trump suit wins tricks once the others run out.";
        const int w = won_[static_cast<size_t>(seat)];
        std::string t = w == 0 ? "You haven't won a trick yet this hand: you need one to stay in. "
                               : "You have won " + std::to_string(w) + (w == 1 ? " trick" : " tricks") +
                                     " this hand, so you are safe. More tricks let you choose trumps next hand. ";
        if (dog_[static_cast<size_t>(seat)]) {
            t += "You have a dog's life: one card, which you may play on any trick. Press Knock to wait for a "
                 "better trick, or play it now if it will win. ";
            if (!mayKnock(seat)) t += "This is the last trick, so you must play it now. ";
        }
        return t + playHelp(seat, legalPlays(seat), rules(), -1, +1);
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kChoosing) {
            if (level >= 3) {
                std::vector<Action> cands;
                for (int s = 0; s < 4; ++s) cands.push_back({kTrump, seat, {s}});
                return searchBest(seat, cands, 24, rng);
            }
            return {kTrump, seat, {chooseTrump(seat, level, rng)}};
        }
        if (phase_ != kPlaying) return {};
        const auto all = legalActions(seat);
        if (level >= 3 && all.size() > 1)
            return searchBest(seat, all, std::max(16, 240 / static_cast<int>(all.size())), rng);
        return heuristic(seat, level, rng);
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        (void)sel;
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = static_cast<int>(hands_[static_cast<size_t>(s)].size());
            std::string l;
            if (out_[static_cast<size_t>(s)]) l = "Knocked out";
            else {
                if (s == winner_) l = "Winner!  ";
                if (dog_[static_cast<size_t>(s)]) l += "Dog's life, ";
                l += countOf(won_[static_cast<size_t>(s)], "trick");
                if (s == dealer_) l += "  (dealer)";
            }
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());
        spreadTopRow(sc);
        auto centre = n >= 6 ? &tricks::addCentreRow : &addCentre;
        if (!trick_.empty()) centre(sc, viewer, n, trick_, -1);
        else if (!lastTrick_.empty()) centre(sc, viewer, n, lastTrick_, lastWinner_);
        if (turnUp_ != kNoCard) {
            Zone z;
            z.id = kZoneTrumpCard;
            z.lay = Lay::Pile;
            // Away from the trick, so it isn't read as part of it.
            z.x = 975;
            z.y = 440;
            z.label = "Trumps";
            z.cards.push_back(SceneCard{turnUp_, true});
            sc.zones.push_back(z);
        }
        const bool myTurn = seated && !waitingOn().empty() && waitingOn()[0] == viewer;
        if (seated && !out_[static_cast<size_t>(viewer)]) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            std::function<bool(Card)> playable;
            if (phase_ == kPlaying && myTurn) {
                const auto legal = legalPlays(viewer);
                playable = [legal](Card c) { return hasCard(legal, c); };
            }
            sc.zones.push_back(handZone(shown, playable, {}));
        }
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (phase_ == kChoosing) {
            if (myTurn) {
                sc.prompt = byCut_ ? "You won the cut for most tricks: choose trumps for this hand."
                                   : "You took the most tricks: choose trumps for this hand.";
                for (int s = 0; s < 4; ++s) sc.buttons.push_back({kBtnSuit + s, suitName(s)});
            } else {
                sc.prompt = seatName(chooser_) + " is choosing trumps.";
            }
        } else if (myTurn) {
            if (dog_[static_cast<size_t>(viewer)]) {
                sc.prompt = mayKnock(viewer) ? "Dog's life: play your card, or Knock to keep it for a later trick."
                                             : "Dog's life: the last trick - play your card.";
                if (mayKnock(viewer)) sc.buttons.push_back({kBtnKnock, "Knock"});
            } else {
                sc.prompt = trick_.empty() ? "Your lead." : "Your turn: follow suit if you can.";
            }
        } else if (seated && out_[static_cast<size_t>(viewer)]) {
            sc.prompt = "You are knocked out. Waiting for " + seatName(turn_) + ".";
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + " of " + std::to_string(kHands) + ": " +
                             std::to_string(cards_) + (cards_ == 1 ? " card" : " cards"));
        sc.sidebar.push_back("Trumps: " + std::string(trump_ >= 0 ? suitName(trump_) : "not chosen yet"));
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        // Who has a dog's life now, else whether it is still to come.
        std::string dogs;
        for (int s = 0; s < n; ++s)
            if (dog_[static_cast<size_t>(s)] && !out_[static_cast<size_t>(s)]) dogs += (dogs.empty() ? "" : ", ") + seatName(s);
        sc.sidebar.push_back("Dog's life: " + (!dogs.empty() ? dogs : !dogOn() ? std::string("not played")
                                                                : dogUsed_  ? std::string("used")
                                                                            : std::string("still to come")));
        sc.sidebar.push_back("");
        int in = 0;
        for (int s = 0; s < n; ++s) in += !out_[static_cast<size_t>(s)];
        sc.sidebar.push_back("Still in: " + std::to_string(in) + " of " + std::to_string(n));
        for (int s : standings()) {
            std::string l = seatName(s) + ": ";
            if (out_[static_cast<size_t>(s)]) l += "out in hand " + std::to_string(std::min(outHand_[static_cast<size_t>(s)], kHands));
            else l += countOf(won_[static_cast<size_t>(s)], "trick");
            sc.sidebar.push_back(l);
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || waitingOn().empty() || waitingOn()[0] != viewer) return r;
        Action a;
        if (phase_ == kPlaying && p.kind == Pick::CardPick && p.zone == kZoneHand) {
            const auto shown = sortedHand(hands_[static_cast<size_t>(viewer)]);
            if (p.index < 0 || p.index >= static_cast<int>(shown.size())) return r;
            a = {kPlay, viewer, {shown[static_cast<size_t>(p.index)]}};
        } else if (p.kind == Pick::ButtonPick && p.button == kBtnKnock) {
            a = {kKnock, viewer, {}};
        } else if (p.kind == Pick::ButtonPick && p.button >= kBtnSuit && p.button < kBtnSuit + 4) {
            a = {kTrump, viewer, {p.button - kBtnSuit}};
        } else {
            return r;
        }
        if (isLegal(a)) {
            r.act = true;
            r.action = a;
            sel.clear();
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        if (a.type == kTrump) {
            trump_ = a.args[0];
            phase_ = kPlaying;
            note(seatName(a.seat) + " chooses " + suitWord(trump_) + " as trumps.");
            return;
        }
        if (a.type == kKnock) {
            note(seatName(a.seat) + " knocks.");
            if (trick_.empty()) {
                // Knocking instead of leading: the next player leads, and the
                // knocker plays (or knocks) last to this trick.
                std::rotate(actors_.begin() + static_cast<long>(acted_), actors_.begin() + static_cast<long>(acted_) + 1,
                            actors_.end());
                turn_ = actors_[acted_];
                return;
            }
            advance();
            return;
        }
        const Card c = a.args[0];
        removeCards(hands_[static_cast<size_t>(a.seat)], {c});
        note(seatName(a.seat) + " plays the " + cardName(c) + ".");
        noteFollow(a.seat, c, rules());
        trick_.push_back({a.seat, c});
        advance();
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Other hands and the undealt cards are unknown (the turn-up is not).
        const int n = seats();
        std::vector<std::vector<Card*>> slots(static_cast<size_t>(n) + 1);
        for (int s = 0; s < n; ++s) {
            if (s == seat) continue;
            for (Card& c : hands_[static_cast<size_t>(s)]) slots[static_cast<size_t>(s)].push_back(&c);
        }
        for (Card& c : stock_) slots[static_cast<size_t>(n)].push_back(&c);
        shuffleHidden(slots, rules(), rng);
    }

    Action normalAction(int seat, tabletop::Rng& rng) const override {
        if (phase_ == kChoosing) return {kTrump, seat, {chooseTrump(seat, 2, rng)}};
        return heuristic(seat, 2, rng);
    }
    long long handValue(int seat) const override { return lastValue_[static_cast<size_t>(seat)]; }

private:
    std::vector<int> won_, outHand_, actors_;
    std::vector<long long> lastValue_;
    std::vector<bool> out_, dog_;

public:
    bool seatOut(int s) const override { return out_[static_cast<size_t>(s)]; }

private:
    std::vector<Card> stock_;
    Card turnUp_ = kNoCard;
    Phase phase_ = kPlaying;
    int dealer_ = 0, handNo_ = 0, cards_ = 7, trump_ = -1, chooser_ = -1, winner_ = -1, tricksPlayed_ = 0;
    size_t acted_ = 0; // how many of actors_ have played or knocked to this trick
    bool dogUsed_ = false;
    bool byCut_ = false; // the trumps chooser won a cut for most tricks (for the prompt)

    bool dogOn() const { return setup_.opt(kOptDog) == 0; }
    bool trumpsChosen() const { return setup_.opt(kOptTrumps) == 0; }
    tricks::TrickRules rules() const { return tricks::TrickRules{trump_}; }

    void init() {
        const auto n = static_cast<size_t>(seats());
        won_.assign(n, 0);
        outHand_.assign(n, 0);
        lastValue_.assign(n, 0);
        out_.assign(n, false);
        dog_.assign(n, false);
    }

    int nextIn(int s) const {
        for (int k = 1; k <= seats(); ++k) {
            const int t = (s + k) % seats();
            if (!out_[static_cast<size_t>(t)]) return t;
        }
        return s;
    }
    int prevIn(int s) const {
        for (int k = 1; k <= seats(); ++k) {
            const int t = (s - k + seats() * 2) % seats();
            if (!out_[static_cast<size_t>(t)]) return t;
        }
        return s;
    }

    // chooser: the seat that chooses trumps (-1: turn a card up).
    void startHand(int chooser) {
        const int n = seats();
        ++handNo_;
        cards_ = kHands + 1 - handNo_;
        dealer_ = nextIn(dealer_);
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        hands_.assign(static_cast<size_t>(n), {});
        size_t k = 0;
        for (int i = 0; i < cards_; ++i)
            for (int j = 1; j <= n; ++j) {
                const int s = (dealer_ + j) % n;
                if (out_[static_cast<size_t>(s)] || (dog_[static_cast<size_t>(s)] && i > 0)) continue;
                hands_[static_cast<size_t>(s)].push_back(deck[k++]);
            }
        turnUp_ = kNoCard;
        trump_ = -1;
        chooser_ = chooser;
        if (chooser < 0) {
            turnUp_ = deck[k++];
            trump_ = suitOf(turnUp_);
            phase_ = kPlaying;
        } else {
            phase_ = kChoosing;
        }
        stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        std::fill(won_.begin(), won_.end(), 0);
        trick_.clear();
        lastTrick_.clear();
        lastWinner_ = -1;
        played_ = 0;
        voids_.assign(static_cast<size_t>(n), 0);
        tricksPlayed_ = 0;
        beginTrick(nextIn(dealer_));
        note("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals " + std::to_string(cards_) +
             (cards_ == 1 ? " card" : " cards") + " each." +
             (turnUp_ != kNoCard ? " The " + cardName(turnUp_) + " is turned up: " + suitWord(trump_) + " are trumps."
                                 : ""));
        for (int s = 0; s < n; ++s)
            if (dog_[static_cast<size_t>(s)]) note(seatName(s) + " has a dog's life: one card, to play on any trick.");
    }

    // The seats that take part in a trick: still in and holding cards, from the leader.
    void beginTrick(int leader) {
        actors_.clear();
        const int n = seats();
        for (int k = 0; k < n; ++k) {
            const int s = (leader + k) % n;
            if (!out_[static_cast<size_t>(s)] && !hands_[static_cast<size_t>(s)].empty()) actors_.push_back(s);
        }
        acted_ = 0;
        turn_ = actors_.empty() ? leader : actors_[0];
    }

    bool lastTrick() const { return tricksPlayed_ + 1 >= cards_; }
    bool mayKnock(int seat) const { return dog_[static_cast<size_t>(seat)] && !lastTrick() && !hands_[static_cast<size_t>(seat)].empty(); }

    std::vector<Card> legalPlays(int seat) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (trick_.empty()) return hand;
        return tricks::mayFollow(hand, suitOf(trick_[0].second), rules());
    }

    void advance() {
        ++acted_;
        if (acted_ < actors_.size()) {
            turn_ = actors_[acted_];
            return;
        }
        const int w = tricks::winner(trick_, rules());
        ++won_[static_cast<size_t>(w)];
        ++gameTricks_[static_cast<size_t>(w)];
        note(seatName(w) + " wins the trick.");
        for (const Play& p : trick_) played_ |= tricks::bit(p.second);
        lastTrick_ = trick_;
        lastWinner_ = w;
        trick_.clear();
        ++tricksPlayed_;
        if (tricksPlayed_ >= cards_) {
            endHand();
            return;
        }
        // A dog's-life winner has no card left: the next player on the left leads.
        beginTrick(hands_[static_cast<size_t>(w)].empty() ? nextHolder(w) : w);
    }

    int nextHolder(int s) const {
        for (int k = 1; k <= seats(); ++k) {
            const int t = (s + k) % seats();
            if (!out_[static_cast<size_t>(t)] && !hands_[static_cast<size_t>(t)].empty()) return t;
        }
        return s;
    }

    void endHand() {
        ++handsDone_;
        const int n = seats();
        std::ostringstream sum;
        sum << "End of hand " << handNo_ << " (" << cards_ << (cards_ == 1 ? " card" : " cards") << ")\n\n";
        std::vector<int> zero;
        for (int s = 0; s < n; ++s)
            if (!out_[static_cast<size_t>(s)]) {
                sum << seatName(s) << ": " << won_[static_cast<size_t>(s)] << (won_[static_cast<size_t>(s)] == 1 ? " trick" : " tricks");
                if (dog_[static_cast<size_t>(s)]) sum << " (dog's life)";
                sum << "\n";
                if (won_[static_cast<size_t>(s)] == 0) zero.push_back(s);
            }
        sum << "\n";
        std::vector<bool> wasOut = out_;
        const bool newDogs = dogOn() && !dogUsed_;
        for (int s = 0; s < n; ++s) {
            if (out_[static_cast<size_t>(s)]) continue;
            const bool hadDog = dog_[static_cast<size_t>(s)];
            dog_[static_cast<size_t>(s)] = false;
            if (won_[static_cast<size_t>(s)] > 0) {
                if (hadDog) sum << seatName(s) << " survived the dog's life and is back in.\n";
                continue;
            }
            if (!hadDog && newDogs) {
                dog_[static_cast<size_t>(s)] = true;
                sum << seatName(s) << " took no tricks and gets a dog's life.\n";
                note(seatName(s) + " took no tricks and gets a dog's life.");
            } else {
                out_[static_cast<size_t>(s)] = true;
                outHand_[static_cast<size_t>(s)] = handNo_;
                sum << seatName(s) << " is knocked out.\n";
                note(seatName(s) + " is knocked out.");
            }
        }
        if (newDogs && !zero.empty()) dogUsed_ = true;
        std::vector<int> in;
        for (int s = 0; s < n; ++s)
            if (!out_[static_cast<size_t>(s)]) in.push_back(s);
        if (in.size() == 1 || handNo_ >= kHands) {
            winner_ = in.size() == 1 ? in[0] : lastWinner_;
            for (int s = 0; s < n; ++s)
                if (s != winner_ && !out_[static_cast<size_t>(s)]) out_[static_cast<size_t>(s)] = true, outHand_[static_cast<size_t>(s)] = handNo_ + 1;
        }
        // For the Expert's search: staying in matters most, then knocking others out, then tricks.
        int knocked = 0;
        for (int s = 0; s < n; ++s) knocked += out_[static_cast<size_t>(s)] && !wasOut[static_cast<size_t>(s)];
        for (int s = 0; s < n; ++s) {
            long long v = won_[static_cast<size_t>(s)] * 10;
            if (s == winner_) v += 100000;
            else if (out_[static_cast<size_t>(s)] && !wasOut[static_cast<size_t>(s)]) v -= 10000;
            else if (dog_[static_cast<size_t>(s)]) v -= 3000;
            else v += knocked * 500;
            lastValue_[static_cast<size_t>(s)] = v;
        }
        if (winner_ >= 0) {
            phase_ = kOver;
            sum << resultText();
            note(resultText());
            notePause(sum.str());
            return;
        }
        // The next chooser: most tricks; a tie is settled by a cut.
        int chooser = -1;
        if (trumpsChosen()) {
            const int most = *std::max_element(won_.begin(), won_.end());
            std::vector<int> tied;
            for (int s = 0; s < n; ++s)
                if (won_[static_cast<size_t>(s)] == most && !out_[static_cast<size_t>(s)]) tied.push_back(s);
            chooser = tied[static_cast<size_t>(rng_.below(static_cast<int>(tied.size())))];
            byCut_ = tied.size() > 1;
            if (tied.size() > 1) {
                sum << "Most tricks are tied: " << seatName(chooser) << " wins the cut and chooses trumps.";
                note("Most tricks are tied: " + seatName(chooser) + " wins the cut.");
            } else {
                sum << seatName(chooser) << " took the most tricks and chooses trumps.";
            }
        }
        notePause(sum.str());
        startHand(chooser);
    }

    // With six or seven players the top row starts at the sidebar's edge:
    // spread its seats over the free width instead.
    void spreadTopRow(Scene& sc) const {
        if (seats() < 6) return;
        std::vector<SeatTag*> top;
        for (SeatTag& t : sc.tags)
            if (t.y < 150) top.push_back(&t);
        const int k = static_cast<int>(top.size());
        for (int i = 0; i < k; ++i) {
            const float x = k == 1 ? kScreenW / 2 : 400 + (980 - 400) * static_cast<float>(i) / static_cast<float>(k - 1);
            const float dx = x - top[static_cast<size_t>(i)]->x;
            top[static_cast<size_t>(i)]->x = x;
            for (Zone& z : sc.zones)
                if (z.id == kZoneOpponent + top[static_cast<size_t>(i)]->seat) z.x += dx;
        }
    }

    // ---- Computer players -----------------------------------------------------

    int players() const {
        int k = 0;
        for (int s = 0; s < seats(); ++s) k += !out_[static_cast<size_t>(s)];
        return k;
    }

    int chooseTrump(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        int best = 0, bestV = -1;
        for (int s = 0; s < 4; ++s) {
            int v;
            if (level <= 1) {
                v = 0;
                for (Card c : hand) v += suitOf(c) == s;
                v = v * 10 + rng.below(8);
            } else {
                v = tricks::estimateTricks10(hand, s, players());
            }
            if (v > bestV) best = s, bestV = v;
        }
        return best;
    }

    Action heuristic(int seat, int level, tabletop::Rng& rng) const {
        const auto legal = legalPlays(seat);
        if (dog_[static_cast<size_t>(seat)] && mayKnock(seat)) {
            const Card c = legal.empty() ? kNoCard : legal[0];
            bool play = false;
            if (c != kNoCard) {
                if (level <= 1) play = rng.below(3) == 0;
                else {
                    const bool lastToPlay = acted_ + 1 == actors_.size();
                    const Mask unseen = unseenBy(seat, ~Mask(0), turnUp_ != kNoCard ? tricks::bit(turnUp_) : 0);
                    // Play it when it is winning and nobody to come can beat it.
                    play = !trick_.empty() && tricks::wouldWin(trick_, seat, c, rules()) &&
                           (lastToPlay || tricks::isMaster(c, unseen, rules()));
                    if (trick_.empty() && tricks::isMaster(c, unseen, rules()) &&
                        (trump_ < 0 || suitOf(c) == trump_ || !hasTrumpsOut(seat)))
                        play = true;
                }
            }
            if (!play) return {kKnock, seat, {}};
            return {kPlay, seat, {c}};
        }
        tricks::PlayView v;
        v.hand = &hands_[static_cast<size_t>(seat)];
        v.legal = legal;
        v.trick = &trick_;
        v.rules = rules();
        v.seat = seat;
        v.partner = -1;
        v.inTrick = static_cast<int>(actors_.size());
        v.unseen = unseenBy(seat, ~Mask(0), turnUp_ != kNoCard ? tricks::bit(turnUp_) : 0);
        return {kPlay, seat, {tricks::choosePlay(v, +1, level, rng)}};
    }

    bool hasTrumpsOut(int seat) const {
        if (trump_ < 0) return false;
        const Mask unseen = unseenBy(seat, ~Mask(0));
        for (int r = 2; r <= kAce; ++r)
            if (tricks::inMask(unseen, makeCard(trump_, r))) return true;
        return false;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<KnockoutWhist>(s); }

} // namespace

namespace classic {
std::unique_ptr<Match> rigKnockoutWhist(const Setup& s, const Rig& r) { return std::make_unique<KnockoutWhist>(s, r); }
std::vector<int> knockoutWhistState(const Match& m) { return static_cast<const KnockoutWhist&>(m).stateList(); }
} // namespace classic

const GameInfo& knockoutWhistInfo() {
    static const GameInfo info{
        "knockoutwhist",
        "Knockout Whist",
        "Trick-taking",
        "Win a trick each hand or you are knocked out.",
        2,
        7,
        4,
        false,
        {
            {"dog", "Dog's life", "The first player to take no tricks gets one card next hand instead of going out.",
             {"On", "Off"}, 0},
            {"trumps", "Trumps", "How trumps are set from the second hand on.",
             {"Most tricks chooses", "Turn up a card"}, 0},
        },
        &create,
        17, // tutorialSeed: you lead with three Aces, so you will likely choose trumps next hand
    };
    return info;
}

} // namespace ct
