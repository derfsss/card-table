// Texas Hold'em (docs/rules/holdem.md): 2-8 players, no limit by default
// (pot limit and fixed limit as options). Two hole cards each and five
// shared cards; blinds, four betting rounds, side pots. The game ends when
// one player has all the chips, or after a set number of hands; the most
// chips wins. The betting, side pots and showdown are the poker family's
// (src/families/poker).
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

class Holdem : public PokerMatch {
public:
    explicit Holdem(const Setup& s) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) { startHand(nullptr); }
    Holdem(const Setup& s, const chips::HoldemPosition& p) : PokerMatch(s, bettingOf(s), startChipsFor(s.opt(kOptChips))) {
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(seats()), startChips());
        for (int i = 0; i < seats(); ++i)
            if (at(chips_, i) <= 0) at(out_, i) = 1;
        handNo_ = p.hand - 1;
        startHand(&p);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Holdem>(*this); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int n = seats();
        const int v = viewer < 0 ? 0 : viewer;
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Texas Hold'em. Everyone starts with " + chipsText(startChips()) +
                         ". Each hand you bet on making the best five-card poker hand, or on making the others give "
                         "up. " + lengthText() + ".",
                     kPointNothing});
        t.push_back({"These are your two hole cards. Nobody else sees them.", kZoneHand});
        t.push_back({"The other players' hole cards are face down. They are shown only at the showdown, when the "
                     "betting is over and more than one player is left.",
                     kZoneOpponent + (v + 1) % n});
        t.push_back({"Five shared cards come here: three at once (the flop), then one (the turn), then one more "
                     "(the river). Your hand is the best five of your two cards and these five. The pot - every "
                     "chip bet this hand - is written above them.",
                     kZoneBoard});
        t.push_back({"Before the cards, the two players after the dealer put in the blinds (" + std::to_string(smallBlind()) +
                         " and " + std::to_string(bigBlind()) +
                         "). Then each player in turn folds (gives up the hand), calls (matches the bet), checks "
                         "(when there is nothing to match) or raises. There is a round of betting before the flop, "
                         "after it, after the turn and after the river.",
                     kPointNothing});
        t.push_back({bettingText(), kPointButtons});
        t.push_back({"The name plates show everyone's chips, their bet this round, and who is the dealer (D) and "
                     "the blinds (SB, BB).",
                     kPointTags});
        t.push_back({"The blinds, the hand number and the pots are here. Hands rank, from high to low: straight "
                     "flush, four of a kind, full house, flush, straight, three of a kind, two pair, a pair, high "
                     "card.",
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
        std::string s;
        static const char* const streetName[] = {"Before the flop", "After the flop", "After the turn", "After the river"};
        s = std::string(streetName[std::clamp(street_, 0, 3)]) + ": you hold " + listCards(hole);
        if (!board_.empty()) s += ", which with the shared cards makes " + handName(bestOf(hole, board_));
        s += ". The pot is " + std::to_string(pot()) + ". ";
        if (toCall > 0) {
            const int callAmt = std::min(toCall, at(chips_, seat));
            s += "To stay in you must call " + std::to_string(callAmt) + ", or fold and lose what you have put in. ";
            s += "A call is worth it when your chance of winning is better than " + std::to_string(callAmt) + " out of " +
                 std::to_string(pot() + callAmt) + ". ";
        } else {
            s += "Nobody has bet, so you may check for free, or bet to make the others pay to see more cards. ";
        }
        if (street_ == 0) {
            const int c = chenScore(hole[0], hole[1]);
            s += c >= 18 ? "This is a strong starting hand: raising is good."
                 : c >= 12 ? "This is a fair starting hand."
                           : "This is a weak starting hand: most players fold hands like it when they must pay.";
        } else {
            const int v = bestOf(hole, board_), b = board_.size() >= 5 ? bestOf({}, board_) : -1;
            if (v == b) s += "Your best hand is all on the board, which everyone shares.";
            else if (categoryOf(v) >= kTwoPair) s += "That is a strong hand: betting or raising makes the others pay.";
            else if (categoryOf(v) == kPair) s += "A pair often wins against one or two players, less often against many.";
            else s += "You have little yet; only call cheaply, hoping to improve.";
        }
        return s;
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ != kBetting || seat != turn_) return {};
        Action a = level <= 1 ? beginner(seat, rng) : level == 2 ? normal(seat, rng) : expert(seat, rng);
        if (!isLegal(a)) a = legalActions(seat)[0].type == kFold ? Action{kCall, seat, {}} : Action{kCheck, seat, {}};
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
                Zone z = handZone(hole, {}, {});
                if (at(folded_, s))
                    for (SceneCard& c : z.cards) c.dim = true;
                for (SceneCard& c : z.cards) c.glow = at(winners_, s) != 0;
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
            Zone z;
            z.id = kZoneOpponent + s;
            z.lay = Lay::Row;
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
            const float w = 2 * kCardW * 0.6f + 6 * 0.6f;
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
        if (betting_ == kPotLimit) sc.sidebar.push_back("Pot limit");
        if (betting_ == kFixedLimit)
            sc.sidebar.push_back("Fixed limit: bets " + std::to_string(bigBlind()) + " / " + std::to_string(2 * bigBlind()));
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
        // Unknown: the other players' hole cards (unless shown), the cards
        // still to come, and the rest of the pack.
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
    int showdownValue(int s) const override { return bestOf(at(holes_, s), board_); }
    std::string showdownKey() const override {
        return "Gold edge: the five cards that play, the player's own first, then the board's; (2+3) means two own "
               "cards and three from the board.";
    }
    bool showdownCounts() const override { return true; }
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

    int startChips() const { return startChipsFor(setup_.opt(kOptChips)); }
    int risingEvery() const { return risingEveryFor(setup_.opt(kOptBlinds)); }
    std::string lengthText() const {
        if (!handsLimit()) return "The game goes on until one player has all the chips";
        return "The game lasts " + std::to_string(handsLimit()) + " hands, unless one player wins all the chips first";
    }
    std::string bettingText() const {
        if (betting_ == kPotLimit)
            return "These buttons are your choices. Pot limit: a bet is at least the big blind and a raise at least "
                   "the last raise, and neither may be more than the pot (counting your call); the buttons give a "
                   "minimum raise, half the pot and the pot.";
        if (betting_ == kFixedLimit)
            return "These buttons are your choices. Fixed limit: every bet and raise is " + std::to_string(bigBlind()) +
                   " before the flop and on the flop, and " + std::to_string(2 * bigBlind()) +
                   " on the turn and the river, with at most a bet and three raises a round.";
        return "These buttons are your choices. No-limit: you may raise by any amount from the last raise up "
               "to all your chips; the buttons give a minimum raise, half the pot, the pot, and all in.";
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
        // Shuffle and deal two cards each, one at a time from the dealer's left;
        // the five shared cards are set aside (face down) for later.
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
            rng_.shuffle(deck_);
            for (int round = 0; round < 2; ++round)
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
        bets_ = 1; // fixed limit: the big blind is the round's first bet
        turn_ = bbSeat_;
        next(bbSeat_);
    }

    void endStreet() {
        resetRound(bigBlind(), bigBlind());
        const int able = ableCount();
        // Deal the next street; with fewer than two players able to bet,
        // deal the rest at once.
        while (street_ < 3) {
            ++street_;
            // Fixed limit: the small bet before the flop and on it, the big bet after.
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

    // Beginner: plays its own cards only, calls too much and raises on a whim.
    Action beginner(int seat, tabletop::Rng& rng) const {
        const auto& hole = at(holes_, seat);
        const int toCall = currentBet_ - at(committed_, seat);
        int strength; // 0 weak .. 3 strong
        if (street_ == 0) {
            const int c = chenScore(hole[0], hole[1]);
            strength = c >= 20 ? 3 : c >= 12 ? 2 : c >= 7 ? 1 : 0;
        } else {
            const int cat = categoryOf(bestOf(hole, board_));
            strength = cat >= kTrips ? 3 : cat >= kPair ? 2 : 0;
            if (cat == kHigh && rng.below(3) == 0) strength = 1;
        }
        if (strength == 3 && rng.below(2) == 0) return raiseTo(seat, minRaiseTo());
        if (rng.below(12) == 0) return raiseTo(seat, minRaiseTo());
        if (toCall <= 0) return {kCheck, seat, {}};
        if (strength >= 2) return {kCall, seat, {}};
        if (strength == 1) return toCall <= bigBlind() * 4 || rng.below(2) ? Action{kCall, seat, {}} : Action{kFold, seat, {}};
        return toCall <= bigBlind() && rng.below(2) ? Action{kCall, seat, {}} : Action{kFold, seat, {}};
    }

    // Normal: a starting-hand chart, then the strength of the made hand and
    // its draws against the price.
    Action normal(int seat, tabletop::Rng& rng) const {
        const auto& hole = at(holes_, seat);
        const int toCall = currentBet_ - at(committed_, seat);
        const int stack = at(chips_, seat);
        if (street_ == 0) {
            const int c = chenScore(hole[0], hole[1]);
            const int raises = currentBet_ / std::max(1, bigBlind());
            if (c >= 20) return raiseTo(seat, currentBet_ * 3);
            if (c >= 16) return raises <= 3 ? raiseTo(seat, currentBet_ * 3) : (toCall <= stack / 3 ? callOrCheck(seat) : foldOrCheck(seat));
            if (c >= 12) return toCall <= bigBlind() * 3 ? callOrCheck(seat) : foldOrCheck(seat);
            if (c >= 9 && toCall <= bigBlind()) return callOrCheck(seat);
            return foldOrCheck(seat);
        }
        const int v = bestOf(hole, board_);
        const int cat = categoryOf(v);
        const int boardOnly = bestOf({}, board_);
        const bool usesHole = v > boardOnly && categoryOf(v) > categoryOf(boardOnly);
        int strength = 0; // 0 nothing, 1 draw or weak pair, 2 good pair, 3 strong
        if (usesHole && cat >= kTwoPair) strength = 3;
        else if (usesHole && cat == kPair) {
            int top = 0;
            for (Card c : board_) top = std::max(top, rankOf(c));
            strength = rankAt(v, 0) >= top ? 2 : 1;
        }
        if (strength == 0 && street_ < 3) {
            std::vector<Card> all = hole;
            all.insert(all.end(), board_.begin(), board_.end());
            if (hasDraw(hole, all)) strength = 1;
        }
        const int p = pot();
        if (strength == 3) return toCall > 0 && rng.below(3) == 0 ? callOrCheck(seat) : raiseTo(seat, currentBet_ + (p + toCall) * 2 / 3);
        if (strength == 2) {
            if (toCall == 0) return raiseTo(seat, p / 2);
            return toCall * 2 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        }
        if (strength == 1) return toCall * 4 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }

    // Chance to win (thousandths) against the hands still in, by dealing out
    // the unknown cards at random.
    int equity(int seat, int sims, tabletop::Rng& rng) const {
        // Each opponent's range: one who raised before the flop holds a good
        // start, one who called at least a fair one (Chen scores, doubled);
        // one who bet after the flop holds a card that pairs the board, or a
        // pair of its own.
        std::vector<int> floor(static_cast<size_t>(seats()), 0), connects(static_cast<size_t>(seats()), 0);
        for (int s = 0; s < seats(); ++s) {
            at(floor, s) = (at(raisedOn_, s) & 1) ? 14 : (at(calledOn_, s) & 1) ? 8 : 0;
            at(connects, s) = (at(raisedOn_, s) & ~1) != 0;
        }
        int boardRanks = 0;
        for (Card c : board_) boardRanks |= 1 << rankOf(c);
        auto plausible = [&](const Card* h, int o) {
            const Card a = h[0], b = h[1];
            if (chenScore(a, b) < at(floor, o)) return false;
            if (!at(connects, o)) return true;
            return rankOf(a) == rankOf(b) || (boardRanks >> rankOf(a) & 1) || (boardRanks >> rankOf(b) & 1);
        };
        return boardEquity(seat, sims, rng, false, plausible);
    }

    // Expert: Monte Carlo equity against the price, with sizing by strength
    // and the odd bluff.
    Action expert(int seat, tabletop::Rng& rng) const {
        const int toCall = std::min(currentBet_ - at(committed_, seat), at(chips_, seat));
        const int opp = activeOpponents(seat);
        const int eq = equity(seat, opp >= 4 ? 160 : 240, rng);
        const int p = pot();
        const int fair = 1000 / (opp + 1); // an even share
        // The share of the final pot a call costs, in thousandths.
        const int price = toCall > 0 ? toCall * 1000 / (p + toCall) : 0;
        if (street_ == 0 && toCall <= bigBlind() && eq < fair) {
            // Weak hands see a cheap flop only from the blinds.
            if (toCall == 0) return {kCheck, seat, {}};
            if (seat == sbSeat_ && eq * 10 >= fair * 8) return {kCall, seat, {}};
            return {kFold, seat, {}};
        }
        // Above an even share, by part of the way to certainty.
        const int strong = fair + (1000 - fair) * 2 / 5, good = fair + (1000 - fair) / 5;
        if (eq >= strong) {
            // Strong: build the pot; slow down now and then.
            if (rng.below(5) == 0 && toCall == 0 && street_ > 0) return {kCheck, seat, {}};
            const int size = eq >= fair + (1000 - fair) * 3 / 5 ? p + toCall : (p + toCall) * 2 / 3;
            return raiseTo(seat, currentBet_ + std::max(size, bigBlind()));
        }
        if (eq >= good && toCall == 0) return raiseTo(seat, currentBet_ + std::max(p / 2, bigBlind()));
        if (toCall == 0) {
            // A bluff now and then when few are left.
            if (opp <= 2 && street_ >= 1 && rng.below(6) == 0) return raiseTo(seat, p / 2);
            return {kCheck, seat, {}};
        }
        if (eq > price + 30) return {kCall, seat, {}};
        return {kFold, seat, {}};
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Holdem>(s); }

} // namespace

namespace chips {
std::unique_ptr<Match> holdemAt(const Setup& s, const HoldemPosition& p) { return std::make_unique<Holdem>(s, p); }
} // namespace chips

const GameInfo& holdemInfo() {
    static const GameInfo info{
        "holdem",
        "Texas Hold'em",
        "Pub and casino",
        "Two cards each, five shared, and the chips.",
        2,
        8,
        6,
        false,
        {
            {"blinds", "Blinds", "The blinds start at 10 and 20; they may double as the game goes on.",
             {"Fixed", "Double every 10 hands", "Double every 5 hands"}, 0},
            poker::lengthOption(),
            poker::chipsOption(),
            poker::bettingOption(poker::kNoLimit), // added later: keep it last
        },
        &create,
        60, // the first deal gives you a pair of Jacks
    };
    return info;
}

} // namespace ct
