// Texas Hold'em (docs/rules/holdem.md): no-limit, 2-8 players. Two hole
// cards each and five shared cards; blinds, four betting rounds, side
// pots. The game ends when one player has all the chips, or after a set
// number of hands; the most chips wins.
#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using chips::chipsText;
using chips::listCards;

enum Opt { kOptBlinds, kOptLength, kOptChips };
enum ActType { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3 };
enum Phase { kBetting, kOver };
enum ZoneId { kZoneBoard = 1 };
enum ButtonId { kBtnFold = 1, kBtnCheck, kBtnCall, kBtnMin, kBtnHalf, kBtnPot, kBtnAllIn };

template <class T> T& at(std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }
template <class T> const T& at(const std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }

// ---- Hand values ----------------------------------------------------------------

enum Category { kHigh, kPair, kTwoPair, kTrips, kStraight, kFlush, kFullHouse, kQuads, kStraightFlush };

// The value of the best five of the cards: the category, then up to five
// ranks that break ties, highest first. Bigger is better.
int handValue(const Card* cs, int n) {
    int count[15] = {0}, suitCount[4] = {0};
    int suitRanks[4] = {0, 0, 0, 0}; // bit r set: the suit holds rank r
    int ranks = 0;
    for (int i = 0; i < n; ++i) {
        const int r = rankOf(cs[i]), s = suitOf(cs[i]);
        ++count[r];
        ++suitCount[s];
        suitRanks[s] |= 1 << r;
        ranks |= 1 << r;
    }
    auto pack = [](int cat, std::initializer_list<int> rs) {
        int v = cat;
        int k = 0;
        for (int r : rs) {
            v = v * 16 + r;
            ++k;
        }
        for (; k < 5; ++k) v *= 16;
        return v;
    };
    // The top card of a straight within a rank mask (Ace also low), or 0.
    auto straightTop = [](int mask) {
        if (mask & (1 << kAce)) mask |= 1 << 1;
        for (int top = kAce; top >= 5; --top) {
            const int need = 0x1F << (top - 4);
            if ((mask & need) == need) return top;
        }
        return 0;
    };
    for (int s = 0; s < 4; ++s)
        if (suitCount[s] >= 5) {
            const int t = straightTop(suitRanks[s]);
            if (t) return pack(kStraightFlush, {t});
        }
    int quad = 0, trips[2] = {0, 0}, pairs[3] = {0, 0, 0}, nt = 0, np = 0;
    for (int r = kAce; r >= 2; --r) {
        if (count[r] == 4) quad = r;
        else if (count[r] == 3 && nt < 2) trips[nt++] = r;
        else if (count[r] == 2 && np < 3) pairs[np++] = r;
    }
    struct Kick {
        int r[5];
        int operator[](int i) const { return r[i]; }
    };
    // The highest k ranks held, other than the ones in skip (0 when short).
    auto kickers = [&](std::initializer_list<int> skip, int k) {
        Kick out{{0, 0, 0, 0, 0}};
        int got = 0;
        for (int r = kAce; r >= 2 && got < k; --r) {
            if (!count[r]) continue;
            bool skipped = false;
            for (int x : skip) skipped = skipped || x == r;
            if (!skipped) out.r[got++] = r;
        }
        return out;
    };
    if (quad) return pack(kQuads, {quad, kickers({quad}, 1)[0]});
    if (nt >= 1 && (np >= 1 || nt >= 2)) {
        const int pairRank = std::max(np ? pairs[0] : 0, nt >= 2 ? trips[1] : 0);
        return pack(kFullHouse, {trips[0], pairRank});
    }
    for (int s = 0; s < 4; ++s)
        if (suitCount[s] >= 5) {
            int top[5], got = 0;
            for (int r = kAce; r >= 2 && got < 5; --r)
                if (suitRanks[s] & (1 << r)) top[got++] = r;
            return pack(kFlush, {top[0], top[1], top[2], top[3], top[4]});
        }
    if (const int t = straightTop(ranks)) return pack(kStraight, {t});
    if (nt) {
        const auto k = kickers({trips[0]}, 2);
        return pack(kTrips, {trips[0], k[0], k[1]});
    }
    if (np >= 2) return pack(kTwoPair, {pairs[0], pairs[1], kickers({pairs[0], pairs[1]}, 1)[0]});
    if (np == 1) {
        const auto k = kickers({pairs[0]}, 3);
        return pack(kPair, {pairs[0], k[0], k[1], k[2]});
    }
    const auto k = kickers({}, 5);
    return pack(kHigh, {k[0], k[1], k[2], k[3], k[4]});
}
int categoryOf(int v) { return v >> 20; }
int rankAt(int v, int i) { return (v >> (16 - 4 * i)) & 15; } // i = 0: the first tie-breaker

std::string rankWord(int r) {
    static const char* const w[] = {"Two", "Three", "Four", "Five", "Six", "Seven", "Eight",
                                    "Nine", "Ten", "Jack", "Queen", "King", "Ace"};
    return r >= 2 && r <= 14 ? w[r - 2] : "?";
}
std::string rankPlural(int r) { return r == 6 ? "Sixes" : rankWord(r) + "s"; }

std::string handName(int v) {
    const int a = rankAt(v, 0), b = rankAt(v, 1);
    switch (categoryOf(v)) {
    case kStraightFlush: return a == kAce ? "a royal flush" : "a straight flush to the " + rankWord(a);
    case kQuads: return "four " + rankPlural(a);
    case kFullHouse: return "a full house, " + rankPlural(a) + " full of " + rankPlural(b);
    case kFlush: return "a flush, " + rankWord(a) + " high";
    case kStraight: return "a straight to the " + rankWord(a);
    case kTrips: return "three " + rankPlural(a);
    case kTwoPair: return "two pair, " + rankPlural(a) + " and " + rankPlural(b);
    case kPair: return "a pair of " + rankPlural(a);
    default: return rankWord(a) + " high";
    }
}

int bestOf(const std::vector<Card>& hole, const std::vector<Card>& board) {
    Card cs[7];
    int n = 0;
    for (Card c : hole) cs[n++] = c;
    for (Card c : board)
        if (n < 7) cs[n++] = c;
    return handValue(cs, n);
}

// The Chen score of two hole cards, doubled to stay whole: about 0 (7-2
// offsuit) to 40 (a pair of Aces).
int chenScore(Card a, Card b) {
    int ra = rankOf(a), rb = rankOf(b);
    if (ra < rb) std::swap(ra, rb);
    auto base = [](int r) { return r == kAce ? 20 : r == kKing ? 16 : r == kQueen ? 14 : r == kJack ? 12 : r; };
    int s = base(ra);
    if (ra == rb) return std::max(10, s * 2);
    if (suitOf(a) == suitOf(b)) s += 4;
    const int gap = ra - rb - 1;
    s -= gap == 0 ? 0 : gap == 1 ? 2 : gap == 2 ? 4 : gap == 3 ? 8 : 10;
    if (gap <= 1 && ra < kQueen) s += 2;
    return std::max(0, s);
}

// ---- The game -------------------------------------------------------------------

class Holdem : public Match {
public:
    explicit Holdem(const Setup& s) : Match(s) {
        init();
        startHand(nullptr);
    }
    Holdem(const Setup& s, const chips::HoldemPosition& p) : Match(s) {
        init();
        if (!p.chips.empty()) chips_ = p.chips;
        chips_.resize(static_cast<size_t>(seats()), startChips());
        for (int i = 0; i < seats(); ++i)
            if (at(chips_, i) <= 0) at(out_, i) = 1;
        handNo_ = p.hand - 1;
        startHand(&p);
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Holdem>(*this); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ != kBetting) return {};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ != kBetting || a.seat != turn_ || a.seat < 0 || a.seat >= seats()) return false;
        const int s = a.seat;
        const int toCall = currentBet_ - at(committed_, s);
        switch (a.type) {
        case kFold: return a.args.empty() && toCall > 0;
        case kCheck: return a.args.empty() && toCall <= 0;
        case kCall: return a.args.empty() && toCall > 0;
        case kRaise: {
            if (a.args.size() != 1 || !mayRaise(s)) return false;
            const int to = a.args[0], maxTo = at(committed_, s) + at(chips_, s);
            return to > currentBet_ && to <= maxTo && (to >= minRaiseTo() || to == maxTo);
        }
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ != kBetting || seat != turn_) return v;
        const int toCall = currentBet_ - at(committed_, seat);
        if (toCall > 0) {
            v.push_back({kFold, seat, {}});
            v.push_back({kCall, seat, {}});
        } else {
            v.push_back({kCheck, seat, {}});
        }
        for (const auto& [id, to] : raiseChoices(seat)) {
            (void)id;
            v.push_back({kRaise, seat, {to}});
        }
        return v;
    }

    std::vector<int> standings() const override { return chips::standingsByChips(chips_, outOrder_); }
    std::string resultText() const override { return chips::resultByChips(*this, chips_, outOrder_); }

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
        t.push_back({"These buttons are your choices. No-limit: you may raise by any amount from the last raise up "
                     "to all your chips; the buttons give a minimum raise, half the pot, the pot, and all in.",
                     kPointButtons});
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
            const bool inHand = !hole.empty() && !at(folded_, s);
            if (s == view && seated) {
                t.x = kScreenW / 2;
                t.y = 560;
                std::vector<Card> shown = inHand || !hole.empty() ? hole : std::vector<Card>{};
                Zone z = handZone(shown, {}, {});
                if (at(folded_, s))
                    for (SceneCard& c : z.cards) c.dim = true;
                for (SceneCard& c : z.cards) c.glow = isWinnerCard(s);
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
            if (inHand)
                for (Card c : hole) {
                    SceneCard k;
                    if (at(shown_, s)) {
                        k.card = c;
                        k.glow = isWinnerCard(s);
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
        b.x = kScreenW / 2 - (5 * kCardW + 4 * 6) / 2;
        b.y = 255;
        b.label = "Pot " + std::to_string(pot());
        sc.zones.push_back(b);

        const bool myTurn = seated && phase_ == kBetting && viewer == turn_;
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (myTurn) {
            const int toCall = currentBet_ - at(committed_, viewer);
            if (toCall > 0) {
                const int c = std::min(toCall, at(chips_, viewer));
                sc.prompt = std::string(c < toCall ? "All in to call: " : "") + std::to_string(c) + " to call. Fold, call or raise?";
                sc.buttons.push_back({kBtnFold, "Fold"});
                sc.buttons.push_back({kBtnCall, c == at(chips_, viewer) ? "Call " + std::to_string(c) + " (all in)" : "Call " + std::to_string(c)});
            } else {
                sc.prompt = "Nothing to call. Check or bet?";
                sc.buttons.push_back({kBtnCheck, "Check"});
            }
            const bool bet = currentBet_ == 0;
            for (const auto& [id, to] : raiseChoices(viewer)) {
                std::string label;
                const std::string amt = std::to_string(to);
                if (id == kBtnMin) label = bet ? "Bet " + amt : "Min raise to " + amt;
                else if (id == kBtnHalf) label = "Half pot: " + amt;
                else if (id == kBtnPot) label = "Pot: " + amt;
                else label = "All in: " + amt;
                sc.buttons.push_back({id, label});
            }
        } else {
            sc.prompt = "Waiting for " + seatName(turn_) + ".";
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + (handsLimit() ? " of " + std::to_string(handsLimit()) : ""));
        sc.sidebar.push_back("Blinds " + std::to_string(smallBlind()) + " / " + std::to_string(bigBlind()) +
                             (risingEvery() ? " (double every " + std::to_string(risingEvery()) + " hands)" : ""));
        static const char* const streetName[] = {"Before the flop", "The flop", "The turn", "The river", "Showdown"};
        sc.sidebar.push_back(std::string(streetName[std::clamp(street_, 0, 4)]) + "   pot " + std::to_string(pot()));
        // Side pots only mean something once a player still in is all in
        // (before that, unequal bets in a round are just calls to come).
        bool someoneAllIn = false;
        for (int s = 0; s < seats(); ++s) someoneAllIn = someoneAllIn || (inHand(s) && at(chips_, s) == 0);
        const auto pots = sidePots();
        if (pots.size() > 1 && someoneAllIn)
            for (size_t i = 0; i < pots.size(); ++i)
                sc.sidebar.push_back((i == 0 ? std::string("Main pot ") : "Side pot " + std::to_string(i) + " ") +
                                     std::to_string(pots[i].first));
        if (!lastResult_.empty()) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Last hand: " + lastResult_);
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats() || p.kind != Pick::ButtonPick) return r;
        Action a{-1, viewer, {}};
        if (p.button == kBtnFold) a.type = kFold;
        else if (p.button == kBtnCheck) a.type = kCheck;
        else if (p.button == kBtnCall) a.type = kCall;
        else
            for (const auto& [id, to] : raiseChoices(viewer))
                if (id == p.button) a = {kRaise, viewer, {to}};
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
        const int toCall = currentBet_ - at(committed_, s);
        switch (a.type) {
        case kFold:
            at(folded_, s) = 1;
            say(seatName(s) + " folds.");
            break;
        case kCheck: say(seatName(s) + " checks."); break;
        case kCall: {
            const int c = std::min(toCall, at(chips_, s));
            put(s, c);
            if (street_ == 0) at(called_, s) = 1;
            say(seatName(s) + " calls " + std::to_string(c) + (at(chips_, s) == 0 ? " and is all in." : "."));
            break;
        }
        case kRaise: {
            const int to = a.args[0];
            const bool bet = currentBet_ == 0;
            const int size = to - currentBet_;
            put(s, to - at(committed_, s));
            if (size >= lastRaise_) {
                lastRaise_ = size;
                fullRaiseLevel_ = to;
            }
            currentBet_ = to;
            at(raised_, s) |= street_ == 0 ? 1 : 2;
            say(seatName(s) + (bet ? " bets " + std::to_string(to) : " raises to " + std::to_string(to)) +
                (at(chips_, s) == 0 ? " and is all in." : "."));
            break;
        }
        }
        at(acted_, s) = 1;
        at(betWhenActed_, s) = currentBet_;
        next(s);
    }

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

private:
    std::vector<std::vector<Card>> holes_;
    std::vector<Card> board_, runout_, deck_;
    std::vector<int> chips_, committed_, total_, startStack_, outOrder_;
    std::vector<int> folded_, acted_, betWhenActed_, shown_, out_, winners_; // flags
    std::vector<int> called_, raised_; // called before the flop; raised before (1) or after (2) it, this hand
    Phase phase_ = kBetting;
    int handNo_ = 0, button_ = -1, sbSeat_ = -1, bbSeat_ = -1, turn_ = 0, street_ = 0;
    int currentBet_ = 0, lastRaise_ = 0, fullRaiseLevel_ = 0;
    std::string lastResult_;
    bool quiet_ = false;

    int startChips() const {
        static const int v[] = {1000, 2000, 500};
        return v[std::clamp(setup_.opt(kOptChips), 0, 2)];
    }
    int risingEvery() const {
        static const int v[] = {0, 10, 5};
        return v[std::clamp(setup_.opt(kOptBlinds), 0, 2)];
    }
    int handsLimit() const {
        static const int v[] = {0, 20, 50, 100};
        return v[std::clamp(setup_.opt(kOptLength), 0, 3)];
    }
    std::string lengthText() const {
        if (!handsLimit()) return "The game goes on until one player has all the chips";
        return "The game lasts " + std::to_string(handsLimit()) + " hands, unless one player wins all the chips first";
    }
    int level() const { return risingEvery() ? std::min(10, (std::max(handNo_, 1) - 1) / risingEvery()) : 0; }
    int smallBlind() const { return 10 << level(); }
    int bigBlind() const { return 20 << level(); }

    void note(const std::string& t) {
        if (!quiet_) say(t);
    }

    void init() {
        const auto n = static_cast<size_t>(seats());
        chips_.assign(n, startChips());
        holes_.assign(n, {});
        committed_.assign(n, 0);
        total_.assign(n, 0);
        startStack_.assign(n, 0);
        folded_.assign(n, 0);
        called_.assign(n, 0);
        raised_.assign(n, 0);
        acted_.assign(n, 0);
        betWhenActed_.assign(n, 0);
        shown_.assign(n, 0);
        out_.assign(n, 0);
        winners_.assign(n, 0);
    }

    int pot() const {
        int p = 0;
        for (int t : total_) p += t;
        return p;
    }
    void put(int s, int amount) {
        at(chips_, s) -= amount;
        at(committed_, s) += amount;
        at(total_, s) += amount;
    }
    bool inHand(int s) const { return !at(holes_, s).empty() && !at(folded_, s); }
    bool canAct(int s) const { return inHand(s) && at(chips_, s) > 0; }
    bool isWinnerCard(int s) const { return at(winners_, s) != 0; }

    int nextLive(int s) const { // the next seat still with chips (or in this hand)
        const int n = seats();
        for (int i = 1; i <= n; ++i) {
            const int t = (s + i) % n;
            if (!at(out_, t)) return t;
        }
        return s;
    }
    int minRaiseTo() const { return currentBet_ == 0 ? bigBlind() : currentBet_ + lastRaise_; }
    bool mayRaise(int s) const {
        if (!(!at(acted_, s) || at(betWhenActed_, s) < fullRaiseLevel_)) return false;
        if (at(committed_, s) + at(chips_, s) <= currentBet_) return false;
        // Someone else must be able to answer.
        for (int t = 0; t < seats(); ++t)
            if (t != s && canAct(t)) return true;
        return false;
    }
    // The raise buttons: (button id, raise-to amount), lowest first.
    std::vector<std::pair<int, int>> raiseChoices(int s) const {
        std::vector<std::pair<int, int>> v;
        if (!mayRaise(s)) return v;
        const int maxTo = at(committed_, s) + at(chips_, s);
        const int toCall = std::max(0, currentBet_ - at(committed_, s));
        const int after = pot() + toCall;
        const int minTo = minRaiseTo();
        auto add = [&](int id, int to) {
            if (to < minTo || to >= maxTo) return;
            for (const auto& x : v)
                if (x.second == to) return;
            v.push_back({id, to});
        };
        add(kBtnMin, minTo);
        add(kBtnHalf, currentBet_ + after / 2);
        add(kBtnPot, currentBet_ + after);
        v.push_back({kBtnAllIn, maxTo});
        return v;
    }

    std::string tagLine(int s) const {
        if (at(out_, s) && at(holes_, s).empty()) return "out";
        std::string l = chipsText(at(chips_, s));
        if (s == button_) l += " - D";
        if (s == sbSeat_) l += " SB";
        if (s == bbSeat_) l += " BB";
        if (at(holes_, s).empty()) return l;
        if (at(folded_, s)) return l + " - folded";
        if (at(committed_, s) > 0) l += " - bet " + std::to_string(at(committed_, s));
        if (at(chips_, s) == 0) l += " - all in";
        return l;
    }

    // Others round the table, clockwise from the viewer's left.
    std::pair<float, float> place(int s, int viewer) const {
        const int n = seats();
        const int rel = ((s - viewer) % n + n) % n; // 1 .. n-1
        static const float pos[7][2] = {{270, 410}, {185, 250}, {400, 95}, {640, 95}, {880, 95}, {1095, 250}, {1010, 410}};
        static const int p1[] = {3}, p2[] = {1, 5}, p3[] = {1, 3, 5}, p4[] = {1, 2, 4, 5}, p5[] = {1, 2, 3, 4, 5},
                         p6[] = {0, 1, 2, 4, 5, 6}, p7[] = {0, 1, 2, 3, 4, 5, 6};
        static const int* const picks[] = {p1, p1, p2, p3, p4, p5, p6, p7};
        const int slot = picks[std::clamp(n - 1, 1, 7)][std::clamp(rel - 1, 0, 6)];
        return {pos[slot][0], pos[slot][1]};
    }

    // Pots from what everyone put in: (amount, seats who may win it), main first.
    std::vector<std::pair<int, std::vector<int>>> sidePots() const {
        const int n = seats();
        std::vector<int> rem = total_;
        std::vector<std::pair<int, std::vector<int>>> pots;
        while (true) {
            int level = 0;
            for (int s = 0; s < n; ++s)
                if (inHand(s) && at(rem, s) > 0 && (level == 0 || at(rem, s) < level)) level = at(rem, s);
            if (level == 0) break;
            int amount = 0;
            std::vector<int> elig;
            for (int s = 0; s < n; ++s) {
                const int take = std::min(level, at(rem, s));
                amount += take;
                at(rem, s) -= take;
                if (inHand(s) && take == level) elig.push_back(s);
            }
            pots.push_back({amount, elig});
        }
        // Chips of folded players beyond every live player's stake join the last pot.
        int left = 0;
        for (int r : rem) left += r;
        if (left > 0) {
            if (pots.empty()) {
                std::vector<int> elig;
                for (int s = 0; s < n; ++s)
                    if (inHand(s)) elig.push_back(s);
                pots.push_back({0, elig});
            }
            pots.back().first += left;
        }
        return pots;
    }

    // ---- The hand -------------------------------------------------------------

    void startHand(const chips::HoldemPosition* fixed) {
        const int n = seats();
        int alive = 0;
        for (int s = 0; s < n; ++s) alive += !at(out_, s);
        if (alive <= 1 || (handsLimit() && handNo_ >= handsLimit())) {
            phase_ = kOver;
            for (auto& h : holes_) h.clear();
            board_.clear();
            std::fill(total_.begin(), total_.end(), 0);
            std::fill(committed_.begin(), committed_.end(), 0);
            note(resultText());
            return;
        }
        ++handNo_;
        phase_ = kBetting;
        street_ = 0;
        board_.clear();
        std::fill(committed_.begin(), committed_.end(), 0);
        std::fill(total_.begin(), total_.end(), 0);
        std::fill(folded_.begin(), folded_.end(), 0);
        std::fill(called_.begin(), called_.end(), 0);
        std::fill(raised_.begin(), raised_.end(), 0);
        std::fill(shown_.begin(), shown_.end(), 0);
        std::fill(winners_.begin(), winners_.end(), 0);
        startStack_ = chips_;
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
        const int sb = std::min(smallBlind(), at(chips_, sbSeat_)), bb = std::min(bigBlind(), at(chips_, bbSeat_));
        put(sbSeat_, sb);
        put(bbSeat_, bb);
        note(seatName(sbSeat_) + " posts the small blind, " + std::to_string(sb) + "; " + seatName(bbSeat_) +
             " posts the big blind, " + std::to_string(bb) + ".");
        currentBet_ = bigBlind();
        lastRaise_ = bigBlind();
        fullRaiseLevel_ = bigBlind();
        std::fill(acted_.begin(), acted_.end(), 0);
        std::fill(betWhenActed_.begin(), betWhenActed_.end(), 0);
        turn_ = bbSeat_;
        next(bbSeat_);
    }

    // After `from` acts (or posts): the next to act, or the end of the round.
    void next(int from) {
        const int n = seats();
        int live = 0;
        for (int s = 0; s < n; ++s) live += inHand(s);
        if (live == 1) {
            winUncontested();
            return;
        }
        for (int i = 1; i <= n; ++i) {
            const int s = (from + i) % n;
            if (!canAct(s)) continue;
            if (!at(acted_, s) || at(committed_, s) < currentBet_) {
                // Alone with chips and nothing to answer: nothing to decide.
                int others = 0;
                for (int t = 0; t < n; ++t) others += t != s && canAct(t);
                if (others == 0 && at(committed_, s) >= currentBet_) break;
                turn_ = s;
                return;
            }
        }
        endStreet();
    }

    void endStreet() {
        const int n = seats();
        std::fill(committed_.begin(), committed_.end(), 0);
        std::fill(acted_.begin(), acted_.end(), 0);
        std::fill(betWhenActed_.begin(), betWhenActed_.end(), 0);
        currentBet_ = 0;
        lastRaise_ = bigBlind();
        fullRaiseLevel_ = 0;
        int able = 0;
        for (int s = 0; s < n; ++s) able += canAct(s);
        // Deal the next street; with fewer than two players able to bet,
        // deal the rest at once.
        while (street_ < 3) {
            ++street_;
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
        showdown();
    }

    void winUncontested() {
        int w = -1;
        for (int s = 0; s < seats(); ++s)
            if (inHand(s)) w = s;
        const int p = pot();
        at(chips_, w) += p;
        at(winners_, w) = 1;
        note(seatName(w) + " wins " + std::to_string(p) + " (everyone else folded).");
        lastResult_ = seatName(w) + " won " + std::to_string(p);
        std::ostringstream sum;
        sum << "Hand " << handNo_ << "\n\n" << seatName(w) << " wins the pot of " << p << ": everyone else folded.\n";
        endHand(sum);
    }

    void showdown() {
        const int n = seats();
        street_ = 4;
        std::ostringstream sum;
        sum << "Hand " << handNo_ << ": the showdown\n\nBoard: " << listCards(board_) << "\n\n";
        std::vector<int> value(static_cast<size_t>(n), -1);
        // Hands are shown from the dealer's left.
        for (int i = 1; i <= n; ++i) {
            const int s = (button_ + i) % n;
            if (!inHand(s)) continue;
            at(shown_, s) = 1;
            at(value, s) = bestOf(at(holes_, s), board_);
            note(seatName(s) + " shows " + listCards(at(holes_, s)) + ": " + handName(at(value, s)) + ".");
            sum << seatName(s) << ": " << listCards(at(holes_, s)) << " - " << handName(at(value, s)) << "\n";
        }
        sum << "\n";
        const auto pots = sidePots();
        std::string result;
        for (size_t pi = 0; pi < pots.size(); ++pi) {
            const auto& [amount, elig] = pots[pi];
            int best = -1;
            for (int s : elig) best = std::max(best, at(value, s));
            std::vector<int> win;
            // Odd chips go to the first winners from the dealer's left.
            for (int i = 1; i <= n; ++i) {
                const int s = (button_ + i) % n;
                if (std::find(elig.begin(), elig.end(), s) != elig.end() && at(value, s) == best) win.push_back(s);
            }
            const std::string potName = pots.size() == 1 ? "the pot" : pi == 0 ? "the main pot" : "side pot " + std::to_string(pi);
            if (elig.size() == 1) {
                at(chips_, win[0]) += amount;
                note(seatName(win[0]) + " takes back " + std::to_string(amount) + " that nobody else could match.");
                sum << seatName(win[0]) << " takes back " << amount << " that nobody else could match.\n";
                continue;
            }
            const int share = amount / static_cast<int>(win.size());
            int odd = amount - share * static_cast<int>(win.size());
            std::string names;
            for (size_t i = 0; i < win.size(); ++i) {
                at(chips_, win[i]) += share + (odd > 0 ? 1 : 0);
                if (odd > 0) --odd;
                at(winners_, win[i]) = 1;
                names += (i ? (i + 1 == win.size() ? " and " : ", ") : "") + seatName(win[i]);
            }
            const std::string line = win.size() == 1
                                         ? names + " wins " + potName + " (" + std::to_string(amount) + ") with " + handName(best)
                                         : names + " split " + potName + " (" + std::to_string(amount) + ") with " + handName(best);
            note(line + ".");
            sum << line << ".\n";
            if (result.empty()) result = names + (win.size() == 1 ? " won " : " split ") + std::to_string(amount);
        }
        lastResult_ = result;
        endHand(sum);
    }

    void endHand(std::ostringstream& sum) {
        const int n = seats();
        sum << "\n";
        for (int s = 0; s < n; ++s) {
            if (at(out_, s)) continue;
            const int d = at(chips_, s) - at(startStack_, s);
            sum << seatName(s) << ": " << at(chips_, s) << (d ? (d > 0 ? "  (+" : "  (") + std::to_string(d) + ")" : "") << "\n";
        }
        // Players with no chips left are out; the one who began the hand
        // with fewer is out first.
        std::vector<int> bust;
        for (int s = 0; s < n; ++s)
            if (!at(out_, s) && at(chips_, s) == 0) bust.push_back(s);
        std::stable_sort(bust.begin(), bust.end(), [&](int a, int b) { return at(startStack_, a) < at(startStack_, b); });
        for (int s : bust) {
            at(out_, s) = 1;
            outOrder_.push_back(s);
            note(seatName(s) + " has no chips left and is out.");
            sum << seatName(s) << " is out.\n";
        }
        if (quiet_) {
            phase_ = kOver; // a simulation stops at the end of the hand
            return;
        }
        startHand(nullptr);
        if (phase_ == kOver) sum << "\n" << resultText();
        else if (risingEvery() && (handNo_ - 1) % risingEvery() == 0 && handNo_ > 1)
            sum << "\nThe blinds go up to " << smallBlind() << " / " << bigBlind() << ".";
        pause(sum.str());
    }

    // ---- Computer players -----------------------------------------------------

    int activeOpponents(int seat) const {
        int k = 0;
        for (int s = 0; s < seats(); ++s) k += s != seat && inHand(s);
        return k;
    }
    // A raise to about `want`, snapped to a legal amount (or a call/check).
    Action raiseTo(int seat, int want) const {
        const auto ch = raiseChoices(seat);
        if (ch.empty()) return callOrCheck(seat);
        int best = ch[0].second;
        for (const auto& [id, to] : ch) {
            (void)id;
            if (std::abs(to - want) < std::abs(best - want)) best = to;
        }
        return {kRaise, seat, {best}};
    }
    Action callOrCheck(int seat) const {
        return currentBet_ > at(committed_, seat) ? Action{kCall, seat, {}} : Action{kCheck, seat, {}};
    }
    Action foldOrCheck(int seat) const {
        return currentBet_ > at(committed_, seat) ? Action{kFold, seat, {}} : Action{kCheck, seat, {}};
    }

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
        if (strength == 0 && street_ < 3 && hasDraw(hole)) strength = 1;
        const int p = pot();
        if (strength == 3) return toCall > 0 && rng.below(3) == 0 ? callOrCheck(seat) : raiseTo(seat, currentBet_ + (p + toCall) * 2 / 3);
        if (strength == 2) {
            if (toCall == 0) return raiseTo(seat, p / 2);
            return toCall * 2 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        }
        if (strength == 1) return toCall * 4 <= p ? callOrCheck(seat) : foldOrCheck(seat);
        return foldOrCheck(seat);
    }
    // Four to a flush or an open-ended straight, using a hole card.
    bool hasDraw(const std::vector<Card>& hole) const {
        std::vector<Card> all = hole;
        all.insert(all.end(), board_.begin(), board_.end());
        for (int s = 0; s < 4; ++s) {
            int k = 0, mine = 0;
            for (Card c : all) k += suitOf(c) == s;
            for (Card c : hole) mine += suitOf(c) == s;
            if (k == 4 && mine > 0) return true;
        }
        int mask = 0;
        for (Card c : all) mask |= 1 << rankOf(c);
        for (int lo = 2; lo <= 10; ++lo)
            if (((mask >> lo) & 0xF) == 0xF) {
                bool mine = false;
                for (Card c : hole) mine = mine || (rankOf(c) >= lo && rankOf(c) < lo + 4);
                if (mine) return true;
            }
        return false;
    }

    // Chance to win (thousandths) against the hands still in, by dealing out
    // the unknown cards at random.
    int equity(int seat, int sims, tabletop::Rng& rng) const {
        const auto& hole = at(holes_, seat);
        std::vector<Card> unknown;
        std::vector<Card> known = hole;
        known.insert(known.end(), board_.begin(), board_.end());
        for (int s = 0; s < seats(); ++s)
            if (s != seat && at(shown_, s)) known.insert(known.end(), at(holes_, s).begin(), at(holes_, s).end());
        for (Card c = 0; c < 52; ++c)
            if (!hasCard(known, c)) unknown.push_back(c);
        // Each opponent's range: one who raised before the flop holds a good
        // start, one who called at least a fair one (Chen scores, doubled);
        // one who bet after the flop holds a card that pairs the board, or a
        // pair of its own.
        std::vector<int> floor, connects;
        for (int s = 0; s < seats(); ++s)
            if (s != seat && inHand(s)) {
                floor.push_back((at(raised_, s) & 1) ? 14 : at(called_, s) ? 8 : 0);
                connects.push_back((at(raised_, s) & 2) != 0);
            }
        int boardRanks = 0;
        for (Card c : board_) boardRanks |= 1 << rankOf(c);
        auto plausible = [&](Card a, Card b, int o) {
            if (chenScore(a, b) < floor[static_cast<size_t>(o)]) return false;
            if (!connects[static_cast<size_t>(o)]) return true;
            return rankOf(a) == rankOf(b) || (boardRanks >> rankOf(a) & 1) || (boardRanks >> rankOf(b) & 1);
        };
        const int opp = static_cast<int>(floor.size());
        const int needBoard = 5 - static_cast<int>(board_.size());
        const int pool = static_cast<int>(unknown.size());
        auto take = [&](int i) { // a random card of the pool to position i
            const int j = i + rng.below(pool - i);
            std::swap(unknown[static_cast<size_t>(i)], unknown[static_cast<size_t>(j)]);
        };
        long long score = 0;
        Card cs[7];
        for (int k = 0; k < sims; ++k) {
            // A partial shuffle: just the cards needed; an opponent's hole
            // cards are drawn again (a few times) while below its range.
            for (int i = 0; i < needBoard; ++i) take(i);
            for (int o = 0; o < opp; ++o) {
                const int i = needBoard + 2 * o;
                for (int tries = 0; tries < 6; ++tries) {
                    take(i);
                    take(i + 1);
                    if (plausible(unknown[static_cast<size_t>(i)], unknown[static_cast<size_t>(i + 1)], o)) break;
                }
            }
            int b = 0;
            for (Card c : board_) cs[b++] = c;
            for (int i = 0; i < needBoard; ++i) cs[b++] = unknown[static_cast<size_t>(i)];
            cs[5] = hole[0];
            cs[6] = hole[1];
            const int mine = handValue(cs, 7);
            int better = 0, ties = 0;
            for (int o = 0; o < opp; ++o) {
                cs[5] = unknown[static_cast<size_t>(needBoard + 2 * o)];
                cs[6] = unknown[static_cast<size_t>(needBoard + 2 * o + 1)];
                const int v = handValue(cs, 7);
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
            {"length", "Game length", "When the game ends; the most chips wins.",
             {"Until one player has all the chips", "20 hands", "50 hands", "100 hands"}, 0},
            {"chips", "Starting chips", "How many chips each player starts with.", {"1000", "2000", "500"}, 0},
        },
        &create,
        60, // the first deal gives you a pair of Jacks
    };
    return info;
}

} // namespace ct
