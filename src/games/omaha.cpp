// Omaha (docs/rules/omaha.md): 2-8 players, pot limit by default (no limit
// and fixed limit as options). Four hole cards each and five shared cards;
// a hand is exactly two hole cards and three shared ones. Blinds, four
// betting rounds, side pots, high hand only. The betting, side pots and
// showdown are the poker family's (src/families/poker).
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

enum Opt { kOptBlinds, kOptLength, kOptChips, kOptBetting };
enum ZoneId { kZoneBoard = 1 };

Betting bettingOf(const Setup& s) { return static_cast<Betting>(std::clamp(s.opt(kOptBetting), 0, 2)); }

// A whole-number score of four Omaha hole cards, about 0 (four odd low
// cards) to 60 (Aces and Kings, double-suited): pairs, suits that can make a
// flush (an Ace-high one counts more), cards that work together for
// straights, and high cards. Three or four of a rank count against.
int startScore(const Card* h) {
    int count[15] = {0}, suits[4] = {0}, suitAce[4] = {0};
    int s = 0;
    for (int i = 0; i < 4; ++i) {
        const int su = suitOf(h[i]);
        if (su < 0 || su > 3) continue;  // never in Omaha; keeps the array index safe
        ++count[rankOf(h[i])];
        ++suits[su];
        if (rankOf(h[i]) == kAce) suitAce[su] = 1;
        if (rankOf(h[i]) >= 10) s += 2;
    }
    for (int r = 2; r <= kAce; ++r) {
        if (count[r] == 2) s += r >= 10 ? r : r / 2;
        if (count[r] >= 3) s -= 8;
    }
    for (int u = 0; u < 4; ++u)
        if (suits[u] == 2 || suits[u] == 3) s += suits[u] == 2 ? 5 + 4 * suitAce[u] : 2 + 4 * suitAce[u];
    // Distinct ranks close together (Ace also low) help straights.
    int mask = 0;
    for (int i = 0; i < 4; ++i) mask |= 1 << rankOf(h[i]);
    if (mask & (1 << kAce)) mask |= 1 << 1;
    for (int lo = 1; lo <= 10; ++lo) {
        const int m = (mask >> lo) & 0x1F; // five ranks from lo
        int k = 0;
        for (int b = 0; b < 5; ++b) k += m >> b & 1;
        if (k >= 3) s += k == 4 ? 4 : 2;
    }
    return std::max(0, s);
}

class Omaha : public PokerMatch {
public:
    explicit Omaha(const Setup& s) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) { startHand(nullptr); }
    Omaha(const Setup& s, const chips::HoldemPosition& p) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) {
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(seats()), startChipsFor(s.opt(kOptChips)));
        for (int i = 0; i < seats(); ++i)
            if (at(chips_, i) <= 0) at(out_, i) = 1;
        handNo_ = p.hand - 1;
        startHand(&p);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Omaha>(*this); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Omaha. Everyone starts with " + chipsText(startChipsFor(setup_.opt(kOptChips))) +
                         ". As in Texas Hold'em you bet on making the best five-card poker hand, or on making the "
                         "others give up. " + lengthText() + ".",
                     kPointNothing});
        t.push_back({"These are your four hole cards. Nobody else sees them. Your hand will be exactly two of them "
                     "and exactly three of the shared cards: never more, never fewer.",
                     kZoneHand});
        t.push_back({"The other players' hole cards are face down until the showdown.", kZoneOpponent + (v + 1) % n});
        t.push_back({"Five shared cards come here: three at once (the flop), then the turn, then the river. The pot "
                     "is written above them. Careful: four Hearts on the board make you no flush unless two of "
                     "your own cards are Hearts.",
                     kZoneBoard});
        t.push_back({"The two players after the dealer put in the blinds (" + std::to_string(smallBlind()) + " and " +
                         std::to_string(bigBlind()) +
                         "). Then each player in turn folds, calls, checks or raises. There is a round of betting "
                         "before the flop, after it, after the turn and after the river.",
                     kPointNothing});
        t.push_back({bettingText(), kPointButtons});
        t.push_back({"The name plates show everyone's chips, their bet this round, and the dealer (D) and the "
                     "blinds (SB, BB).",
                     kPointTags});
        t.push_back({"The blinds, the hand number and the pots are here. With four cards each, big hands are "
                     "common: two pair rarely wins, and the best possible hand often does.",
                     kPointSidebar});
        t.push_back({"Every bet and every result is written here.", kPointLog});
        t.push_back({"This line always says what to do now.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (phase_ == kOver) return resultText();
        if (seat != turn_) return "Waiting for " + seatName(turn_) + ".";
        const int toCall = currentBet_ - at(committed_, seat);
        const auto& hole = at(holes_, seat);
        static const char* const streetName[] = {"Before the flop", "After the flop", "After the turn", "After the river"};
        std::string s = std::string(streetName[std::clamp(street_, 0, 3)]) + ": you hold " + listCards(hole);
        if (board_.size() >= 3) s += ". Two of them with three shared cards make " + handName(bestOmaha(hole, board_));
        s += ". The pot is " + std::to_string(pot()) + ". ";
        if (toCall > 0) {
            const int callAmt = std::min(toCall, at(chips_, seat));
            s += "To stay in you must call " + std::to_string(callAmt) + ", or fold. A call is worth it when your "
                 "chance of winning is better than " + std::to_string(callAmt) + " out of " +
                 std::to_string(pot() + callAmt) + ". ";
        } else {
            s += "Nobody has bet, so you may check for free, or bet. ";
        }
        if (street_ == 0) {
            const int c = startScore(hole.data());
            s += c >= 30 ? "This is a strong start: high pairs or cards of one suit and in sequence that work together."
                 : c >= 18 ? "This is a fair start."
                           : "These cards work badly together: most players fold them when they must pay.";
        } else {
            const int cat = categoryOf(bestOmaha(hole, board_));
            s += cat >= kStraight ? "That is a strong hand, but check whether a better one is possible on this board."
                 : cat >= kTwoPair ? "With four cards each, others often hold more than this."
                                   : "You have little yet; only call cheaply, hoping to improve.";
        }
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
            const auto& hole = at(holes_, s);
            const bool live = !hole.empty() && !at(folded_, s);
            if (s == view && seated) {
                t.x = kScreenW / 2;
                t.y = 560;
                Zone z = handZone(sortedHand(hole), {}, {}); // suits together: they make flushes
                for (SceneCard& c : z.cards) {
                    c.dim = at(folded_, s) != 0;
                    c.glow = at(winners_, s) != 0;
                }
                sc.zones.push_back(z);
                sc.tags.push_back(t);
                continue;
            }
            float x, y;
            if (s == view) { // a spectator: seat 0 at the bottom, face down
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
            // Four small cards, overlapped: 2 1/2 cards wide.
            Zone z;
            z.id = kZoneOpponent + s;
            z.lay = Lay::Fan;
            z.scale = 0.6f;
            if (live)
                for (Card c : hole) {
                    SceneCard k;
                    if (at(shown_, s)) {
                        k.card = c;
                        k.glow = at(winners_, s) != 0;
                    } else {
                        k.up = false;
                    }
                    z.cards.push_back(k);
                }
            const float w = kCardW * 0.6f * (1 + 3 * 0.62f);
            z.x = x - w / 2;
            z.y = y - 30;
            sc.zones.push_back(z);
            sc.tags.push_back(t);
        }

        Zone b;
        b.id = kZoneBoard;
        b.lay = Lay::Row;
        b.showEmpty = true;
        for (Card c : board_) b.cards.push_back(SceneCard{c});
        const int bn = std::max(1, static_cast<int>(board_.size())); // centred as it grows
        b.x = kScreenW / 2 - (static_cast<float>(bn) * kCardW + static_cast<float>(bn - 1) * 6) / 2;
        b.y = 255;
        b.label = "Pot " + std::to_string(pot());
        sc.zones.push_back(b);

        if (phase_ == kOver) sc.prompt = resultText();
        else addBetting(sc, viewer);

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + (handsLimit() ? " of " + std::to_string(handsLimit()) : ""));
        sc.sidebar.push_back("Blinds " + std::to_string(smallBlind()) + " / " + std::to_string(bigBlind()) +
                             (risingEvery() ? " (double every " + std::to_string(risingEvery()) + " hands)" : ""));
        sc.sidebar.push_back(betting_ == kFixedLimit ? "Fixed limit: bets " + std::to_string(bigBlind()) + " / " +
                                                           std::to_string(2 * bigBlind())
                                                     : bettingName(betting_));
        static const char* const streetName[] = {"Before the flop", "The flop", "The turn", "The river", "Showdown"};
        sc.sidebar.push_back(std::string(streetName[std::clamp(street_, 0, 4)]) + "   pot " + std::to_string(pot()));
        addPotLines(sc);
        if (!lastResult_.empty()) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Last hand: " + lastResult_);
        }
        return sc;
    }

protected:
    void hideFrom(int seat, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && !at(shown_, s))
                for (Card& c : at(holes_, s)) slots.push_back(&c);
        for (size_t i = board_.size(); i < runout_.size(); ++i) slots.push_back(&runout_[i]);
        for (Card& c : deck_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

    void roundOver() override { endStreet(); }
    void newHand() override { startHand(nullptr); }
    int showdownValue(int s) const override { return bestOmaha(at(holes_, s), board_); }
    bool omahaRule() const override { return true; }
    std::string showdownKey() const override {
        return "Gold edge: the five cards that play, always two of the player's own first, then three from the board.";
    }
    std::string nextHandNote() const override {
        if (risingEvery() && (handNo_ - 1) % risingEvery() == 0 && handNo_ > 1)
            return "\nThe blinds go up to " + std::to_string(smallBlind()) + " / " + std::to_string(bigBlind()) + ".";
        return "";
    }
    std::string roles(int s) const override {
        std::string l;
        if (s == button_) l += " - D";
        if (s == sbSeat_) l += " SB";
        if (s == bbSeat_) l += " BB";
        return l;
    }
    int handsLimit() const override { return handsLimitFor(setup_.opt(kOptLength)); }

private:
    int sbSeat_ = -1, bbSeat_ = -1;

    int risingEvery() const { return risingEveryFor(setup_.opt(kOptBlinds)); }
    std::string lengthText() const {
        if (!handsLimit()) return "The game goes on until one player has all the chips";
        return "The game lasts " + std::to_string(handsLimit()) + " hands, unless one player wins all the chips first";
    }
    std::string bettingText() const {
        if (betting_ == kNoLimit)
            return "These buttons are your choices. No limit: you may raise by any amount from the last raise up to "
                   "all your chips; the buttons give a minimum raise, half the pot, the pot, and all in.";
        if (betting_ == kFixedLimit)
            return "These buttons are your choices. Fixed limit: every bet and raise is " + std::to_string(bigBlind()) +
                   " before the flop and on the flop, and " + std::to_string(2 * bigBlind()) +
                   " on the turn and the river, with at most a bet and three raises a round.";
        return "These buttons are your choices. Pot limit: a bet is at least the big blind and a raise at least the "
               "last raise, and neither may be more than the pot (counting your call); the buttons give a "
               "minimum raise, half the pot and the pot.";
    }
    int level() const { return risingEvery() ? std::min(10, (std::max(handNo_, 1) - 1) / risingEvery()) : 0; }
    int smallBlind() const { return 10 << level(); }
    int bigBlind() const { return 20 << level(); }

    // ---- The hand -------------------------------------------------------------

    void startHand(const chips::HoldemPosition* fixed) {
        const int n = seats();
        int alive = 0;
        for (int s = 0; s < n; ++s) alive += !at(out_, s);
        if (!beginHand()) return;
        button_ = fixed ? fixed->dealer : nextLive(button_ < 0 ? n - 1 - 1 : button_);
        if (fixed && at(out_, button_)) button_ = nextLive(button_);
        if (alive == 2) {
            sbSeat_ = button_;
            bbSeat_ = nextLive(button_);
        } else {
            sbSeat_ = nextLive(button_);
            bbSeat_ = nextLive(sbSeat_);
        }
        deck_ = makeDeck();
        for (auto& h : holes_) h.clear();
        if (fixed) {
            for (int s = 0; s < n; ++s)
                if (!at(out_, s) && s < static_cast<int>(fixed->holes.size())) at(holes_, s) = fixed->holes[static_cast<size_t>(s)];
            runout_ = fixed->board;
            std::vector<Card> used = runout_;
            for (const auto& h : holes_) used.insert(used.end(), h.begin(), h.end());
            removeCards(deck_, used);
            rng_.shuffle(deck_);
            while (runout_.size() < 5) {
                runout_.push_back(deck_.back());
                deck_.pop_back();
            }
        } else {
            // Four cards each, one at a time from the dealer's left; the five
            // shared cards are set aside for later.
            rng_.shuffle(deck_);
            for (int round = 0; round < 4; ++round)
                for (int i = 1; i <= n; ++i) {
                    const int s = (button_ + i) % n;
                    if (at(out_, s)) continue;
                    at(holes_, s).push_back(deck_.back());
                    deck_.pop_back();
                }
            runout_.clear();
            for (int i = 0; i < 5; ++i) {
                runout_.push_back(deck_.back());
                deck_.pop_back();
            }
        }
        note("Hand " + std::to_string(handNo_) + ": " + seatName(button_) + " deals.");
        for (int s = 0; s < n; ++s)
            if (!at(holes_, s).empty() && !quiet_) say("You are dealt " + listCards(at(holes_, s)) + ".", s);
        resetRound(bigBlind(), bigBlind());
        const int sb = std::min(smallBlind(), at(chips_, sbSeat_)), bb = std::min(bigBlind(), at(chips_, bbSeat_));
        put(sbSeat_, sb);
        put(bbSeat_, bb);
        note(seatName(sbSeat_) + " posts the small blind, " + std::to_string(sb) + "; " + seatName(bbSeat_) +
             " posts the big blind, " + std::to_string(bb) + ".");
        currentBet_ = bigBlind();
        lastRaise_ = bigBlind();
        fullRaiseLevel_ = bigBlind();
        bets_ = 1;
        turn_ = bbSeat_;
        next(bbSeat_);
    }

    void endStreet() {
        resetRound(bigBlind(), bigBlind());
        const int able = ableCount();
        while (street_ < 3) {
            ++street_;
            roundLimit_ = street_ >= 2 ? 2 * bigBlind() : bigBlind();
            const int k = street_ == 1 ? 3 : 1;
            std::vector<Card> now;
            for (int i = 0; i < k; ++i) {
                now.push_back(runout_[board_.size()]);
                board_.push_back(now.back());
            }
            static const char* const what[] = {"", "The flop", "The turn", "The river"};
            note(std::string(what[street_]) + ": " + listCards(now) + ".");
            if (able >= 2) {
                turn_ = button_;
                next(button_);
                return;
            }
        }
        street_ = 4;
        showdown();
    }

    // ---- Computer players -----------------------------------------------------

    // The strength of the made hand after the flop: 0 nothing, 1 a draw or a
    // middling hand, 2 good, 3 strong. With four cards each, more is needed
    // than in Hold'em.
    int madeStrength(int seat) const {
        const auto& hole = at(holes_, seat);
        const int v = bestOmaha(hole, board_);
        const int cat = categoryOf(v);
        bool pairedBoard = false, flushBoard = false;
        int suits[4] = {0}, ranks[15] = {0};
        for (Card c : board_) {
            const int su = suitOf(c);
            if (su < 0 || su > 3) continue;
            ++suits[su];
            pairedBoard = pairedBoard || ++ranks[rankOf(c)] >= 2;
        }
        for (int u : suits) flushBoard = flushBoard || u >= 3;
        if (cat >= kFullHouse) return 3;
        if (cat == kFlush) return rankAt(v, 0) == kAce || !pairedBoard ? 3 : 2;
        if (cat == kStraight) return flushBoard || pairedBoard ? 2 : 3;
        if (cat == kTrips) return flushBoard ? 1 : 2;
        if (cat == kTwoPair) return activeOpponents(seat) <= 1 ? 2 : 1;
        // A draw: two hole cards of a suit with two or more of it on the board.
        if (street_ < 3) {
            for (int u = 0; u < 4; ++u) {
                int mine = 0;
                for (Card c : hole) mine += suitOf(c) == u;
                if (mine >= 2 && suits[u] == 2) return 1;
            }
            for (int a = 0; a < 4; ++a)
                for (int b = a + 1; b < 4; ++b) {
                    std::vector<Card> two = {hole[static_cast<size_t>(a)], hole[static_cast<size_t>(b)]};
                    std::vector<Card> all = two;
                    all.insert(all.end(), board_.begin(), board_.end());
                    if (hasDraw(two, all)) return 1;
                }
        }
        return cat == kPair && activeOpponents(seat) <= 1 ? 1 : 0;
    }

    // Beginner: likes any four cards, any pair on the board, raises on a whim.
    Action beginner(int seat, tabletop::Rng& rng) const {
        const auto& hole = at(holes_, seat);
        const int toCall = currentBet_ - at(committed_, seat);
        int strength;
        if (street_ == 0) {
            const int c = startScore(hole.data());
            strength = c >= 30 ? 3 : c >= 14 ? 2 : c >= 6 ? 1 : 0;
        } else {
            const int cat = categoryOf(bestOmaha(hole, board_));
            strength = cat >= kStraight ? 3 : cat >= kPair ? 2 : 0;
            if (cat == kHigh && rng.below(3) == 0) strength = 1;
        }
        if (strength == 3 && rng.below(2) == 0) return raiseTo(seat, currentBet_ + pot() + std::max(0, toCall)); // over-bets its good hands
        if (rng.below(12) == 0) return raiseTo(seat, currentBet_ + pot() / 2);
        if (toCall <= 0) return callOrCheck(seat);
        if (strength >= 2) return callOrCheck(seat);
        if (strength == 1) return toCall <= bigBlind() * 4 || rng.below(2) ? callOrCheck(seat) : foldOrCheck(seat);
        return toCall <= bigBlind() && rng.below(2) ? callOrCheck(seat) : foldOrCheck(seat);
    }

    // Normal: a starting-hand score, then the made hand against the board and the price.
    Action normal(int seat, tabletop::Rng& rng) const {
        const int toCall = currentBet_ - at(committed_, seat);
        const int p = pot();
        if (street_ == 0) {
            const int c = startScore(at(holes_, seat).data());
            const int raises = currentBet_ / std::max(1, bigBlind());
            if (c >= 34) return raises <= 4 ? raiseTo(seat, currentBet_ + p + toCall) : callOrCheck(seat);
            if (c >= 24) return toCall <= bigBlind() * 4 ? callOrCheck(seat) : foldOrCheck(seat);
            if (c >= 16 && toCall <= bigBlind()) return callOrCheck(seat);
            return foldOrCheck(seat);
        }
        const int strength = madeStrength(seat);
        if (strength == 3) return toCall > 0 && rng.below(3) == 0 ? callOrCheck(seat) : raiseTo(seat, currentBet_ + p + toCall);
        if (strength == 2) {
            if (toCall == 0) return raiseTo(seat, p / 2);
            return toCall * 2 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        }
        if (strength == 1) return toCall * 3 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    // Expert: Monte Carlo equity, with opponents' cards drawn from the
    // ranges their betting suggests, against the price.
    Action expert(int seat, tabletop::Rng& rng) const {
        const int opp = activeOpponents(seat);
        // A raiser before the flop holds a good start, a caller a fair one;
        // one who bet after the flop holds cards that pair the board (or a pair).
        std::vector<int> floor(static_cast<size_t>(seats()), 0), connects(static_cast<size_t>(seats()), 0);
        for (int s = 0; s < seats(); ++s) {
            at(floor, s) = (at(raisedOn_, s) & 1) ? 26 : (at(calledOn_, s) & 1) ? 14 : 0;
            at(connects, s) = (at(raisedOn_, s) & ~1) != 0;
        }
        int boardRanks = 0;
        for (Card c : board_) boardRanks |= 1 << rankOf(c);
        auto plausible = [&](const Card* h, int o) {
            if (startScore(h) < at(floor, o)) return false;
            if (!at(connects, o)) return true;
            int seen = 0;
            for (int i = 0; i < 4; ++i) {
                if ((boardRanks >> rankOf(h[i]) & 1) || (seen >> rankOf(h[i]) & 1)) return true;
                seen |= 1 << rankOf(h[i]);
            }
            return false;
        };
        const int eq = boardEquity(seat, opp >= 4 ? 50 : opp >= 2 ? 80 : 120, rng, true, plausible);
        return decideByEquity(seat, eq, street_ == 0, rng);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Omaha>(s); }

} // namespace

namespace poker {
std::unique_ptr<Match> omahaAt(const Setup& s, const chips::HoldemPosition& p) { return std::make_unique<Omaha>(s, p); }
} // namespace poker

const GameInfo& omahaInfo() {
    static const GameInfo info{
        "omaha",
        "Omaha",
        "Pub and casino",
        "Four hole cards; use exactly two of them.",
        2,
        8,
        6,
        false,
        {
            {"blinds", "Blinds", "The blinds start at 10 and 20; they may double as the game goes on.",
             {"Fixed", "Double every 10 hands", "Double every 5 hands"}, 0},
            poker::lengthOption(),
            poker::chipsOption(),
            poker::bettingOption(poker::kPotLimit),
        },
        &create,
        4, // the first deal gives you a pair of Aces, one with a suited card
    };
    return info;
}

} // namespace ct
