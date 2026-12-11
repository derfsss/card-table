// Seven-Card Stud (docs/rules/stud.md): 2-7 players, fixed limit by
// default (pot limit and no limit as options). Antes; two cards down and
// one up, a bring-in from the lowest card showing; three more up cards and a
// last one down, a betting round after each; the best five of your seven
// cards wins. From fourth street on, the best hand showing bets first. The
// betting, side pots and showdown are the poker family's (src/families/poker).
#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "families/poker/poker.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace poker;

enum Opt { kOptStakes, kOptLength, kOptChips, kOptBetting, kOptPairBig };
enum ZoneId { kZonePot = 1, kZoneShowing = 2 };

Betting bettingOf(const Setup& s) { return static_cast<Betting>(std::clamp(s.opt(kOptBetting), 0, 2)); }

// The bring-in order: lowest rank first (Aces high), then Clubs, Diamonds,
// Hearts, Spades.
int lowKey(Card c) { return rankOf(c) * 4 + suitOf(c); }

const char* const kStreetName[] = {"Third street", "Fourth street", "Fifth street", "Sixth street", "Seventh street",
                                   "Showdown"};

class Stud : public PokerMatch {
public:
    explicit Stud(const Setup& s) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) { startHand(nullptr); }
    Stud(const Setup& s, const StudPosition& p) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) {
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(seats()), startChipsFor(s.opt(kOptChips)));
        for (int i = 0; i < seats(); ++i)
            if (at(chips_, i) <= 0) at(out_, i) = 1;
        handNo_ = p.hand - 1;
        startHand(&p);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Stud>(*this); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Seven-Card Stud. Everyone starts with " + chipsText(startChipsFor(setup_.opt(kOptChips))) +
                         ". Each player gets seven cards of their own, some face down and some face up, and the best "
                         "five of your seven make your poker hand. " + lengthText() + ".",
                     kPointNothing});
        t.push_back({"These are your face-down cards: only you see them. You get two now and a last one on seventh "
                     "street.",
                     kZoneHand});
        t.push_back({"These are your face-up cards: everyone sees them. You get one now and one more on each of "
                     "fourth, fifth and sixth street.",
                     kZoneShowing});
        t.push_back({"Each other player's cards: their face-down cards and the ones they show. Watch what they show: "
                     "cards you can see are cards nobody else can get.",
                     kZoneOpponent + (v + 1) % n});
        t.push_back({"The pot - every chip bet this hand - is written here.", kZonePot});
        t.push_back({"Before the deal everyone puts in an ante of " + std::to_string(anteAmount()) +
                         ". On third street the lowest card showing must bring in " + std::to_string(bringInAmount()) +
                         " (or bet the full " + std::to_string(smallBet()) +
                         "). After that, the best hand showing bets first. Each player in turn folds, calls, checks or "
                         "raises.",
                     kPointNothing});
        t.push_back({bettingText(), kPointButtons});
        t.push_back({"The name plates show everyone's chips and their bet this round.", kPointTags});
        t.push_back({"The stakes, the hand number and the street are here. Hands rank, from high to low: straight "
                     "flush, four of a kind, full house, flush, straight, three of a kind, two pair, a pair, high card.",
                     kPointSidebar});
        t.push_back({"Every bet and every card dealt face up is written here.", kPointLog});
        t.push_back({"This line always says what to do now.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const int toCall = currentBet_ - at(committed_, seat);
        std::string s = std::string(kStreetName[std::clamp(street_, 0, 4)]) + ": your cards make " +
                        handName(bestOf(at(holes_, seat), board_)) + ".";
        const int other = bestShowingOther(seat);
        if (other >= 0) s += " The best hand showing among the others is " + seatName(other) + "'s " +
                             handName(handValue(upCards(other).data(), static_cast<int>(upCards(other).size()))) + ".";
        s += " The pot is " + std::to_string(pot()) + ". ";
        if (bringInDue_)
            return s + "You have the lowest card showing, so you must open: bring in for " + std::to_string(bringInAmount()) +
                   " (the cheapest), or complete the bet to " + std::to_string(smallBet()) + " with a good start.";
        if (toCall > 0) {
            const int c = std::min(toCall, at(chips_, seat));
            s += "To stay in you must call " + std::to_string(c) + ", or fold. ";
        } else {
            s += "Nobody has bet, so you may check, or bet. ";
        }
        if (street_ == 0)
            s += "Good starts are three of a kind, a high pair, or three cards to a flush or a straight. A pair your "
                 "opponents can see is hard to win with if their cards showing are higher.";
        else
            s += "Compare your cards with what the others show: if someone shows a better hand than you can make, "
                 "folding is cheap.";
        return s;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kBetting || seat != turn_) return {};
        Action a = level <= 1 ? beginner(seat, rng) : level == 2 ? normal(seat, rng) : expert(seat, rng);
        if (!isLegal(a)) a = callOrCheck(seat);
        return a;
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>&) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const int view = seated ? viewer : 0;
        const auto waiting = waitingOn();
        for (int s = 0; s < n; ++s) {
            SeatTag t;
            t.seat = s;
            t.line2 = tagLine(s);
            t.active = std::find(waiting.begin(), waiting.end(), s) != waiting.end();
            const auto& cs = at(holes_, s);
            const bool glow = at(winners_, s) != 0;
            if (s == view && seated) {
                // Your own cards, full size: face down (to the others) on the
                // left, showing on the right.
                Zone d, u;
                d.id = kZoneHand;
                u.id = kZoneShowing;
                d.lay = u.lay = Lay::Row;
                if (!cs.empty()) { // no labels over an empty place
                    d.label = "Face down";
                    u.label = "Showing";
                }
                for (size_t i = 0; i < cs.size(); ++i) {
                    SceneCard k;
                    k.card = cs[i];
                    k.dim = at(folded_, s) != 0;
                    k.glow = glow;
                    (at(up_, s)[i] ? u : d).cards.push_back(k);
                }
                const float wd = 3 * kCardW + 2 * 6, wu = 4 * kCardW + 3 * 6, gap = 30;
                d.x = (kScreenW - wd - gap - wu) / 2 + 60;
                u.x = d.x + wd + gap;
                d.y = u.y = 590;
                d.showEmpty = u.showEmpty = !cs.empty();
                sc.zones.push_back(d);
                sc.zones.push_back(u);
                t.x = d.x - 110;
                t.y = 640;
                sc.tags.push_back(t);
                continue;
            }
            float x, y;
            if (s == view) { // a spectator: seat 0 at the bottom
                x = kScreenW / 2;
                y = 620;
                t.x = x;
                t.y = 560;
            } else {
                const auto p = place(s, view);
                x = p.first;
                y = p.second;
                t.x = x;
                t.y = y + 52;
            }
            // Small and overlapped: face-down cards first, then the ones
            // showing. A folded player's up cards stay in view, greyed.
            Zone z;
            z.id = kZoneOpponent + s;
            z.lay = Lay::Fan;
            z.scale = 0.6f;
            const bool folded = at(folded_, s) != 0;
            for (int pass = 0; pass < 2; ++pass)
                for (size_t i = 0; i < cs.size(); ++i) {
                    const bool up = at(up_, s)[i] != 0;
                    if ((pass == 0) == up) continue;
                    if (folded && !up) continue;
                    SceneCard k;
                    if (up || at(shown_, s)) {
                        k.card = cs[i];
                        k.glow = glow;
                        k.dim = folded;
                    } else {
                        k.up = false;
                    }
                    z.cards.push_back(k);
                }
            // Centred over the name plate, as wide as the cards held.
            const int k = std::max(1, static_cast<int>(z.cards.size()));
            const float w = kCardW * 0.6f * (1 + static_cast<float>(k - 1) * 0.62f);
            z.x = x - w / 2;
            z.y = y - 30;
            z.w = w;
            sc.zones.push_back(z);
            sc.tags.push_back(t);
        }

        // The pot, and the shared card if the pack ran out.
        Zone b;
        b.id = kZonePot;
        b.lay = Lay::Row;
        for (Card c : board_) b.cards.push_back(SceneCard{c});
        b.x = kScreenW / 2 - kCardW / 2;
        b.y = 255;
        b.label = board_.empty() ? "Pot " + std::to_string(pot()) : "Pot " + std::to_string(pot()) + " - shared card";
        sc.zones.push_back(b);

        if (phase_ == kOver) sc.prompt = resultText();
        else addBetting(sc, viewer);

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + (handsLimit() ? " of " + std::to_string(handsLimit()) : ""));
        sc.sidebar.push_back("Ante " + std::to_string(anteAmount()) + ", bring-in " + std::to_string(bringInAmount()) +
                             (risingEvery() ? " (double every " + std::to_string(risingEvery()) + " hands)" : ""));
        sc.sidebar.push_back(betting_ == kFixedLimit ? "Fixed limit: bets " + std::to_string(smallBet()) + " / " +
                                                           std::to_string(bigBet())
                                                     : std::string(bettingName(betting_)) + ", smallest bet " +
                                                           std::to_string(smallBet()));
        sc.sidebar.push_back(std::string(kStreetName[std::clamp(street_, 0, 5)]) + "   pot " + std::to_string(pot()));
        addPotLines(sc);
        if (!lastResult_.empty()) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Last hand: " + lastResult_);
        }
        return sc;
    }

protected:
    void hideFrom(int seat, tabletop::Rng& rng) override {
        // Unknown: the other players' face-down cards (unless shown), and
        // everything still to come.
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s != seat && !at(shown_, s))
                for (size_t i = 0; i < at(holes_, s).size(); ++i)
                    if (!at(up_, s)[i]) slots.push_back(&at(holes_, s)[i]);
            for (Card& c : at(planned_, s)) slots.push_back(&c);
        }
        for (Card& c : deck_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

    void roundOver() override { endStreet(); }
    void newHand() override { startHand(nullptr); }
    int showdownValue(int s) const override { return bestOf(at(holes_, s), board_); }
    // Face down, then face up (with the shared card, if there is one).
    void showdownGroups(int s, std::vector<Card>& own, std::vector<Card>& shared) const override {
        own.clear();
        shared = upCards(s);
        for (size_t i = 0; i < at(holes_, s).size(); ++i)
            if (!at(up_, s)[i]) own.push_back(at(holes_, s)[i]);
        shared.insert(shared.end(), board_.begin(), board_.end());
    }
    std::string showdownKey() const override {
        return "Gold edge: the five cards that play, face-down ones first, then face-up; (2+3) means two down and "
               "three up.";
    }
    bool showdownCounts() const override { return true; }
    std::string nextHandNote() const override {
        if (risingEvery() && (handNo_ - 1) % risingEvery() == 0 && handNo_ > 1)
            return "\nThe stakes double: ante " + std::to_string(anteAmount()) + ", bets " + std::to_string(smallBet()) + " / " +
                   std::to_string(bigBet()) + ".";
        return "";
    }
    int handsLimit() const override { return handsLimitFor(setup_.opt(kOptLength)); }

private:
    std::vector<std::vector<int>> up_;          // per card of holes_: dealt face up
    std::vector<std::vector<Card>> planned_;    // test positions: each seat's next cards

    int risingEvery() const { return risingEveryFor(setup_.opt(kOptStakes)); }
    int level() const { return risingEvery() ? std::min(10, (std::max(handNo_, 1) - 1) / risingEvery()) : 0; }
    int anteAmount() const { return 10 << level(); }
    int bringInAmount() const { return 20 << level(); }
    int smallBet() const { return 40 << level(); }
    int bigBet() const { return 80 << level(); }
    std::string lengthText() const {
        if (!handsLimit()) return "The game goes on until one player has all the chips";
        return "The game lasts " + std::to_string(handsLimit()) + " hands, unless one player wins all the chips first";
    }
    std::string bettingText() const {
        if (betting_ == kNoLimit)
            return "These buttons are your choices. No limit: a bet is at least " + std::to_string(smallBet()) +
                   " and a raise at least the last raise, up to all your chips.";
        if (betting_ == kPotLimit)
            return "These buttons are your choices. Pot limit: a bet is at least " + std::to_string(smallBet()) +
                   " and at most the pot, counting your call.";
        return "These buttons are your choices. Fixed limit: bets and raises are " + std::to_string(smallBet()) +
               " on third and fourth street and " + std::to_string(bigBet()) +
               " from fifth street on, with at most a bet and three raises a round" +
               (setup_.opt(kOptPairBig) == 0 ? "; with a pair showing on fourth street a first bet of " +
                                                   std::to_string(bigBet()) + " is allowed."
                                             : ".");
    }

    std::vector<Card> upCards(int s) const {
        std::vector<Card> v;
        for (size_t i = 0; i < at(holes_, s).size(); ++i)
            if (at(up_, s)[i]) v.push_back(at(holes_, s)[i]);
        return v;
    }
    int showingValue(int s) const {
        const auto u = upCards(s);
        return handValue(u.data(), static_cast<int>(u.size()));
    }
    // The best hand showing among the players able to bet (ties: the first
    // from the dealer's left).
    int bestShowing() const {
        int best = -1, value = -1;
        for (int i = 1; i <= seats(); ++i) {
            const int s = (button_ + i) % seats();
            if (!canAct(s)) continue;
            const int v = showingValue(s);
            if (v > value) {
                value = v;
                best = s;
            }
        }
        return best;
    }
    int bestShowingOther(int seat) const {
        int best = -1, value = -1;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && inHand(s) && showingValue(s) > value) {
                value = showingValue(s);
                best = s;
            }
        return best;
    }

    void dealTo(int s, bool up) {
        Card c;
        if (!at(planned_, s).empty()) {
            c = at(planned_, s).front();
            at(planned_, s).erase(at(planned_, s).begin());
        } else {
            c = deck_.back();
            deck_.pop_back();
        }
        at(holes_, s).push_back(c);
        at(up_, s).push_back(up ? 1 : 0);
    }

    // ---- The hand -------------------------------------------------------------

    void startHand(const StudPosition* fixed) {
        const int n = seats();
        if (!beginHand()) {
            for (auto& u : up_) u.clear();
            return;
        }
        button_ = fixed ? fixed->dealer : nextLive(button_ < 0 ? n - 1 - 1 : button_);
        if (fixed && at(out_, button_)) button_ = nextLive(button_);
        for (auto& h : holes_) h.clear();
        up_.assign(static_cast<size_t>(n), {});
        planned_.assign(static_cast<size_t>(n), {});
        deck_ = makeDeck();
        if (fixed) {
            std::vector<Card> used;
            for (int s = 0; s < n && s < static_cast<int>(fixed->cards.size()); ++s) {
                at(planned_, s) = fixed->cards[static_cast<size_t>(s)];
                used.insert(used.end(), at(planned_, s).begin(), at(planned_, s).end());
            }
            if (!fixed->stock.empty()) {
                deck_.assign(fixed->stock.rbegin(), fixed->stock.rend()); // the front is dealt first
            } else {
                removeCards(deck_, used);
                rng_.shuffle(deck_);
            }
        } else {
            rng_.shuffle(deck_);
        }
        note("Hand " + std::to_string(handNo_) + ": " + seatName(button_) + " deals; everyone antes " +
             std::to_string(anteAmount()) + ".");
        for (int s = 0; s < n; ++s)
            if (!at(out_, s)) ante(s, std::min(anteAmount(), at(chips_, s)));
        // Two cards down and one up each, one at a time from the dealer's left.
        for (int round = 0; round < 3; ++round)
            for (int i = 1; i <= n; ++i) {
                const int s = (button_ + i) % n;
                if (!at(out_, s)) dealTo(s, round == 2);
            }
        for (int s = 0; s < n; ++s)
            if (!at(holes_, s).empty()) {
                say("You are dealt " + listCards({at(holes_, s)[0], at(holes_, s)[1]}) + " face down.", s);
            }
        sayShowing();
        resetRound(smallBet(), smallBet());
        if (ableCount() < 2) {
            endStreet();
            return;
        }
        // The lowest card showing brings in.
        int low = -1;
        for (int s = 0; s < n; ++s)
            if (canAct(s) && (low < 0 || lowKey(upCards(s)[0]) < lowKey(upCards(low)[0]))) low = s;
        bringInDue_ = true;
        bringIn_ = bringInAmount();
        turn_ = low;
        note(seatName(low) + " has the lowest card showing, " + cardName(upCards(low)[0]) + ", and must bring in.");
    }

    void sayShowing() {
        std::string l;
        for (int i = 1; i <= seats(); ++i) {
            const int s = (button_ + i) % seats();
            if (!inHand(s) || !at(up_, s).back()) continue;
            l += (l.empty() ? "" : ", ") + seatName(s) + (l.empty() ? " gets the " : " the ") + cardName(at(holes_, s).back());
        }
        if (!l.empty()) note(std::string(kStreetName[street_]) + ", face up: " + l + ".");
    }

    void endStreet() {
        const int n = seats();
        while (street_ < 4) {
            ++street_;
            resetRound(smallBet(), street_ >= 2 ? bigBet() : smallBet());
            // Deal one card to each player still in: up on fourth to sixth
            // street, down on seventh, or one shared card face up if the pack
            // can't give everyone one.
            const bool last = street_ == 4;
            int need = 0;
            for (int s = 0; s < n; ++s) need += inHand(s) && at(planned_, s).empty();
            if (last && static_cast<int>(deck_.size()) < need) {
                board_.push_back(deck_.back());
                deck_.pop_back();
                note("Seventh street: there are too few cards left, so one shared card is dealt face up for "
                     "everyone: " + cardName(board_.back()) + ".");
            } else {
                for (int i = 1; i <= n; ++i) {
                    const int s = (button_ + i) % n;
                    if (inHand(s)) dealTo(s, !last);
                }
                if (last) note("Seventh street: everyone still in gets a last card face down.");
                else sayShowing();
            }
            for (int s = 0; s < n; ++s)
                if (last && inHand(s) && board_.empty()) say("Your last card is the " + cardName(at(holes_, s).back()) + ".", s);
            // On fourth street a pair showing allows the big bet.
            if (street_ == 1 && betting_ == kFixedLimit && setup_.opt(kOptPairBig) == 0) {
                bool pair = false;
                for (int s = 0; s < n; ++s) pair = pair || (inHand(s) && categoryOf(showingValue(s)) >= kPair);
                if (pair) altLimit_ = bigBet();
            }
            if (ableCount() >= 2) {
                const int first = bestShowing();
                turn_ = first;
                next((first + n - 1) % n);
                return;
            }
        }
        street_ = 5;
        showdown();
    }

    // ---- Computer players -----------------------------------------------------

    // The best value showing among the others still in.
    int bestOtherShowing(int seat) const {
        int v = -1;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && inHand(s)) v = std::max(v, showingValue(s));
        return v;
    }
    // Four to a flush or an open-ended straight among the seat's cards.
    bool drawing(int seat) const {
        const auto& cs = at(holes_, seat);
        return street_ < 4 && hasDraw(cs, cs);
    }
    // Three cards of a suit, or three in a row, on third street.
    bool threeTo(int seat) const {
        const auto& cs = at(holes_, seat);
        if (suitOf(cs[0]) == suitOf(cs[1]) && suitOf(cs[1]) == suitOf(cs[2])) return true;
        int r[3] = {rankOf(cs[0]), rankOf(cs[1]), rankOf(cs[2])};
        std::sort(r, r + 3);
        return r[0] != r[1] && r[1] != r[2] && r[2] - r[0] <= 4;
    }
    // Strength of the hand: 0 weak .. 3 strong.
    int strength(int seat) const {
        const auto& cs = at(holes_, seat);
        const int v = bestOf(cs, board_);
        const int cat = categoryOf(v);
        if (street_ == 0) {
            if (cat == kTrips) return 3;
            if (cat == kPair) return rankAt(v, 0) >= 10 ? 3 : 2;
            if (threeTo(seat)) return 1;
            int high = 0;
            for (Card c : cs) high = std::max(high, rankOf(c));
            return high == kAce ? 1 : 0;
        }
        const int theirs = bestOtherShowing(seat);
        if (cat >= kStraight || (cat >= kTwoPair && v > theirs && categoryOf(theirs) < kTwoPair)) return 3;
        if (cat >= kPair && v > theirs) return 2;
        if (drawing(seat)) return 1;
        return cat >= kPair ? 1 : 0;
    }

    // Beginner: plays its own cards, ignoring what the others show.
    Action beginner(int seat, tabletop::Rng& rng) const {
        const int toCall = currentBet_ - at(committed_, seat);
        const int cat = categoryOf(bestOf(at(holes_, seat), board_));
        int st = street_ == 0 ? strength(seat) : cat >= kTwoPair ? 3 : cat >= kPair ? 2 : 0;
        if (st == 0 && rng.below(3) == 0) st = 1;
        if (st == 3 && (betting_ == kFixedLimit || rng.below(2) == 0)) return raiseTo(seat, currentBet_ + pot() + std::max(0, toCall)); // over-bets its good hands
        if (rng.below(12) == 0) return raiseTo(seat, currentBet_ + pot() / 2);
        if (toCall <= 0) return callOrCheck(seat);
        if (st >= 2) return callOrCheck(seat);
        if (st == 1) return toCall <= bigBet() || rng.below(2) ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    // Normal: its own hand against the best the others show, and the price.
    Action normal(int seat, tabletop::Rng& rng) const {
        const int toCall = currentBet_ - at(committed_, seat);
        const int p = pot();
        const int st = strength(seat);
        if (st == 3) return toCall > 0 && rng.below(3) == 0 ? callOrCheck(seat) : raiseTo(seat, currentBet_ + (p + toCall) * 2 / 3);
        if (st == 2) {
            if (toCall <= 0) return street_ == 0 ? raiseTo(seat, smallBet()) : raiseTo(seat, p / 2);
            return toCall * 2 <= p + bigBet() ? callOrCheck(seat) : foldOrCheck(seat);
        }
        if (st == 1) return toCall * 4 <= p + smallBet() ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    // Chance to win (thousandths): deal the face-down cards nobody sees and
    // the cards to come at random. A player who completed or raised on
    // third street holds a pair or a high card down; one who bet or raised
    // later holds at least a pair.
    int equity(int seat, int sims, tabletop::Rng& rng) const {
        const int n = seats();
        std::vector<Card> known = at(holes_, seat);
        known.insert(known.end(), board_.begin(), board_.end());
        for (int s = 0; s < n; ++s)
            if (s != seat)
                for (size_t i = 0; i < at(holes_, s).size(); ++i)
                    if (at(up_, s)[i] || at(shown_, s)) known.push_back(at(holes_, s)[i]);
        Sampler deal;
        for (Card c = 0; c < 52; ++c)
            if (!hasCard(known, c)) deal.pool.push_back(c);
        std::vector<int> opps;
        for (int s = 0; s < n; ++s)
            if (s != seat && inHand(s)) opps.push_back(s);
        const int toCome = board_.empty() ? 7 - static_cast<int>(at(holes_, seat).size()) : 0;
        int need = toCome;
        for (int s : opps) need += 7 - static_cast<int>(upCards(s).size()) - (board_.empty() ? 0 : 1);
        // Too few cards for everyone's last one: it becomes one shared card.
        const bool shared = !board_.empty() || need > deal.size();
        const int mineToCome = shared && board_.empty() ? toCome - 1 : toCome;
        long long score = 0;
        Card cs[8];
        for (int k = 0; k < sims; ++k) {
            int pos = 0;
            int nb = 0;
            Card common[1];
            if (!board_.empty()) common[nb++] = board_[0];
            else if (shared) {
                deal.take(pos, rng);
                common[nb++] = deal[pos++];
            }
            const int myStart = pos;
            for (int i = 0; i < mineToCome; ++i, ++pos) deal.take(pos, rng);
            int m = 0;
            for (Card c : at(holes_, seat)) cs[m++] = c;
            for (int i = 0; i < mineToCome; ++i) cs[m++] = deal[myStart + i];
            for (int i = 0; i < nb; ++i) cs[m++] = common[i];
            const int mine = handValue(cs, std::min(m, 8));
            int better = 0, ties = 0;
            for (int s : opps) {
                const auto up = upCards(s);
                const int hidden = 7 - static_cast<int>(up.size()) - nb;
                const int start = pos;
                for (int tries = 0; tries < 6; ++tries) {
                    for (int i = 0; i < hidden; ++i) deal.take(start + i, rng);
                    if (plausible(s, up, deal, start)) break;
                }
                pos += hidden;
                int t = 0;
                for (Card c : up) cs[t++] = c;
                for (int i = 0; i < hidden; ++i) cs[t++] = deal[start + i];
                for (int i = 0; i < nb; ++i) cs[t++] = common[i];
                const int v = handValue(cs, t);
                if (v > mine) {
                    better = 1;
                    break;
                }
                ties += v == mine;
            }
            if (!better) score += 1000 / (1 + ties);
        }
        return static_cast<int>(score / std::max(1, sims));
    }
    // Whether s's sampled face-down cards (the first two at start, start+1)
    // fit its betting.
    bool plausible(int s, const std::vector<Card>& up, const Sampler& deal, int start) const {
        const int bets = at(raisedOn_, s);
        if (!bets) return true;
        const Card a = deal[start], b = deal[start + 1];
        if (bets & ~1) {
            std::vector<Card> cs = up;
            cs.push_back(a);
            cs.push_back(b);
            return categoryOf(handValue(cs.data(), static_cast<int>(cs.size()))) >= kPair;
        }
        const Card u = up.empty() ? a : up[0];
        return rankOf(a) == rankOf(b) || rankOf(a) == rankOf(u) || rankOf(b) == rankOf(u) || rankOf(a) >= kQueen ||
               rankOf(b) >= kQueen;
    }

    // Expert: Monte Carlo equity against the price.
    Action expert(int seat, tabletop::Rng& rng) const {
        const int opp = activeOpponents(seat);
        const int eq = equity(seat, opp >= 4 ? 100 : 160, rng);
        return decideByEquity(seat, eq, street_ == 0, rng);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Stud>(s); }

} // namespace

namespace poker {
std::unique_ptr<Match> studAt(const Setup& s, const StudPosition& p) { return std::make_unique<Stud>(s, p); }
} // namespace poker

const GameInfo& studInfo() {
    static const GameInfo info{
        "stud",
        "Seven-Card Stud",
        "Pub and casino",
        "Three cards down, four up, best five wins.",
        2,
        7,
        5,
        false,
        {
            {"stakes", "Stakes", "The ante (10), bring-in (20) and bets (40 and 80); they may double as the game goes on.",
             {"Fixed", "Double every 10 hands", "Double every 5 hands"}, 0},
            poker::lengthOption(),
            poker::chipsOption(),
            poker::bettingOption(poker::kFixedLimit),
            {"pairbig", "Pair showing on fourth street",
             "Fixed limit: may the first bet on fourth street be the big bet when someone shows a pair?",
             {"Big bet allowed", "Small bet only"}, 0},
        },
        &create,
        70, // you hold two Queens face down and must bring in
    };
    return info;
}

} // namespace ct
