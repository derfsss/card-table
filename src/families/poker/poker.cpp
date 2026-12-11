#include "families/poker/poker.hpp"

#include <algorithm>
#include <cstdlib>

#include "cards/table.hpp"

namespace ct::poker {

// ---- Hand values ----------------------------------------------------------------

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
int rankAt(int v, int i) { return (v >> (16 - 4 * i)) & 15; }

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
    Card cs[8];
    int n = 0;
    for (Card c : hole)
        if (n < 8) cs[n++] = c;
    for (Card c : board)
        if (n < 8) cs[n++] = c;
    return handValue(cs, n);
}

namespace {
// Omaha's best of two hole cards and three board cards.
int omahaValue(const Card* hole, int nh, const Card* board, int nb) {
    int best = -1;
    Card cs[5];
    for (int a = 0; a < nh; ++a)
        for (int b = a + 1; b < nh; ++b) {
            cs[0] = hole[a];
            cs[1] = hole[b];
            if (nb < 3) {
                best = std::max(best, handValue(cs, 2));
                continue;
            }
            for (int x = 0; x < nb; ++x)
                for (int y = x + 1; y < nb; ++y)
                    for (int z = y + 1; z < nb; ++z) {
                        cs[2] = board[x];
                        cs[3] = board[y];
                        cs[4] = board[z];
                        best = std::max(best, handValue(cs, 5));
                    }
        }
    return best;
}
} // namespace

int bestOmaha(const std::vector<Card>& hole, const std::vector<Card>& board) {
    return omahaValue(hole.data(), static_cast<int>(hole.size()), board.data(), static_cast<int>(board.size()));
}

int scoringCards(const std::vector<Card>& own, const std::vector<Card>& shared, bool omaha, std::vector<Card>& lit,
                 std::vector<Card>& rest, int& ownUsed) {
    std::vector<Card> all = own;
    all.insert(all.end(), shared.begin(), shared.end());
    const int n = static_cast<int>(all.size()), nh = static_cast<int>(own.size());
    // The best five (every card when there are five or fewer).
    std::vector<int> best;
    int v = -1;
    if (n <= 5) {
        for (int i = 0; i < n; ++i) best.push_back(i);
        v = handValue(all.data(), n);
    } else {
        for (int mask = 0; mask < (1 << n); ++mask) {
            if (__builtin_popcount(static_cast<unsigned>(mask)) != 5) continue;
            if (omaha && __builtin_popcount(static_cast<unsigned>(mask & ((1 << nh) - 1))) != 2) continue;
            Card cs[5];
            std::vector<int> idx;
            for (int i = 0; i < n; ++i)
                if (mask & (1 << i)) {
                    cs[idx.size()] = all[static_cast<size_t>(i)];
                    idx.push_back(i);
                }
            const int hv = handValue(cs, 5);
            if (hv > v) {
                v = hv;
                best = idx;
            }
        }
        if (best.empty()) { // Omaha short of a board: the cards as they are
            for (int i = 0; i < n; ++i) best.push_back(i);
            v = handValue(all.data(), std::min(n, 8));
        }
    }
    // Within each group: sets of a rank first (bigger sets first), then by
    // rank; a wheel's Ace last.
    int count[15] = {0};
    for (int i : best) ++count[rankOf(all[static_cast<size_t>(i)])];
    const int cat = categoryOf(v);
    const bool wheel = (cat == kStraight || cat == kStraightFlush) && rankAt(v, 0) == 5;
    auto key = [&](Card c) { return wheel && rankOf(c) == kAce ? 1 : rankOf(c); };
    auto order = [&](std::vector<Card>& cs) {
        std::stable_sort(cs.begin(), cs.end(), [&](Card a, Card b) {
            if (count[rankOf(a)] != count[rankOf(b)]) return count[rankOf(a)] > count[rankOf(b)];
            return key(a) > key(b);
        });
    };
    std::vector<Card> mine, theirs, mineLeft, theirsLeft;
    for (int i = 0; i < n; ++i) {
        const bool used = std::find(best.begin(), best.end(), i) != best.end();
        const Card c = all[static_cast<size_t>(i)];
        (i < nh ? (used ? mine : mineLeft) : (used ? theirs : theirsLeft)).push_back(c);
    }
    order(mine);
    order(theirs);
    auto byRank = [](Card a, Card b) { return rankOf(a) > rankOf(b); };
    std::stable_sort(mineLeft.begin(), mineLeft.end(), byRank);
    std::stable_sort(theirsLeft.begin(), theirsLeft.end(), byRank);
    ownUsed = static_cast<int>(mine.size());
    lit = mine;
    lit.insert(lit.end(), theirs.begin(), theirs.end());
    rest = mineLeft;
    rest.insert(rest.end(), theirsLeft.begin(), theirsLeft.end());
    return v;
}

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

bool hasDraw(const std::vector<Card>& mine, const std::vector<Card>& all) {
    for (int s = 0; s < 4; ++s) {
        int k = 0, own = 0;
        for (Card c : all) k += suitOf(c) == s;
        for (Card c : mine) own += suitOf(c) == s;
        if (k == 4 && own > 0) return true;
    }
    int mask = 0;
    for (Card c : all) mask |= 1 << rankOf(c);
    for (int lo = 2; lo <= 10; ++lo)
        if (((mask >> lo) & 0xF) == 0xF) {
            bool own = false;
            for (Card c : mine) own = own || (rankOf(c) >= lo && rankOf(c) < lo + 4);
            if (own) return true;
        }
    return false;
}

std::string shortCards(const std::vector<Card>& cs) {
    std::string s;
    for (Card c : cs) s += (s.empty() ? "" : " ") + shortName(c);
    return s;
}

// ---- Options --------------------------------------------------------------------------

OptionDef bettingOption(int def) {
    return {"betting",
            "Betting",
            "No limit: bet any amount up to all your chips. Pot limit: at most the pot. Fixed limit: set bets, "
            "at most a bet and three raises a round.",
            {"No limit", "Pot limit", "Fixed limit"},
            def};
}
OptionDef lengthOption() {
    return {"length", "Game length", "When the game ends; the most chips wins.",
            {"Until one player has all the chips", "20 hands", "50 hands", "100 hands"}, 0};
}
OptionDef chipsOption() {
    return {"chips", "Starting chips", "How many chips each player starts with.", {"1000", "2000", "500"}, 0};
}
int startChipsFor(int choice) {
    static const int v[] = {1000, 2000, 500};
    return v[std::clamp(choice, 0, 2)];
}
int handsLimitFor(int choice) {
    static const int v[] = {0, 20, 50, 100};
    return v[std::clamp(choice, 0, 3)];
}
int risingEveryFor(int choice) {
    static const int v[] = {0, 10, 5};
    return v[std::clamp(choice, 0, 2)];
}
const char* bettingName(Betting b) {
    return b == kNoLimit ? "No limit" : b == kPotLimit ? "Pot limit" : "Fixed limit";
}

// ---- The game ---------------------------------------------------------------------

PokerMatch::PokerMatch(const Setup& s, Betting b, int startChips) : Match(s), betting_(b) {
    const auto n = static_cast<size_t>(seats());
    chips_.assign(n, startChips);
    holes_.assign(n, {});
    committed_.assign(n, 0);
    total_.assign(n, 0);
    startStack_.assign(n, 0);
    folded_.assign(n, 0);
    calledOn_.assign(n, 0);
    raisedOn_.assign(n, 0);
    acted_.assign(n, 0);
    betWhenActed_.assign(n, 0);
    shown_.assign(n, 0);
    out_.assign(n, 0);
    outHand_.assign(n, 0);
    winners_.assign(n, 0);
}

std::string PokerMatch::resultText() const {
    std::string t = chips::resultByChips(*this, chips_, outOrder_);
    int alive = 0;
    for (int s = 0; s < seats(); ++s) alive += !at(out_, s);
    if (alive <= 1) t += " Everyone else is out of chips.";
    else if (handsLimit() && handNo_ >= handsLimit()) t += " All " + std::to_string(handsLimit()) + " hands are played.";
    return t;
}

std::string PokerMatch::resultScore(int s) const {
    if (at(out_, s) && at(chips_, s) == 0)
        return at(outHand_, s) > 0 ? "out in hand " + std::to_string(at(outHand_, s)) : "out";
    return chipsText(at(chips_, s));
}

std::vector<int> PokerMatch::waitingOn() const {
    if (phase_ == kOver) return {};
    return {turn_};
}

bool PokerMatch::isLegal(const Action& a) const {
    if (phase_ != kBetting || a.seat != turn_ || a.seat < 0 || a.seat >= seats()) return false;
    const int s = a.seat;
    const int toCall = currentBet_ - at(committed_, s);
    switch (a.type) {
    case kFold: return a.args.empty() && toCall > 0;
    case kCheck: return a.args.empty() && toCall <= 0 && !bringInDue_;
    case kCall: return a.args.empty() && toCall > 0;
    case kBringIn: return a.args.empty() && bringInDue_;
    case kRaise: {
        if (a.args.size() != 1 || !mayRaise(s)) return false;
        const int to = a.args[0], maxTo = at(committed_, s) + at(chips_, s);
        if (to <= currentBet_ || to > maxTo) return false;
        if (betting_ == kFixedLimit) {
            if (to == std::min(minRaiseTo(), maxTo)) return true;
            return currentBet_ == 0 && altLimit_ > 0 && to == std::min(altLimit_, maxTo);
        }
        int cap = maxTo;
        if (betting_ == kPotLimit) cap = std::min(maxTo, std::max(currentBet_ + pot() + std::max(0, toCall), minRaiseTo()));
        return to <= cap && (to >= minRaiseTo() || to == maxTo);
    }
    }
    return false;
}

std::vector<Action> PokerMatch::legalActions(int seat) const {
    std::vector<Action> v;
    if (phase_ != kBetting || seat != turn_) return v;
    const int toCall = currentBet_ - at(committed_, seat);
    if (bringInDue_) {
        v.push_back({kBringIn, seat, {}});
    } else if (toCall > 0) {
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

PickResult PokerMatch::pick(int viewer, std::vector<Pick>& sel, const Pick& p) const {
    PickResult r;
    if (viewer < 0 || viewer >= seats() || p.kind != Pick::ButtonPick) return r;
    Action a{-1, viewer, {}};
    if (p.button == kBtnFold) a.type = kFold;
    else if (p.button == kBtnCheck) a.type = kCheck;
    else if (p.button == kBtnCall) a.type = kCall;
    else if (p.button == kBtnBringIn) a.type = kBringIn;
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

void PokerMatch::doApply(const Action& a) {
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
        at(calledOn_, s) |= 1 << street_;
        say(seatName(s) + " calls " + std::to_string(c) + (at(chips_, s) == 0 ? " and is all in." : "."));
        break;
    }
    case kBringIn: {
        const int c = std::min(bringIn_, at(chips_, s));
        put(s, c);
        currentBet_ = c;
        noFullBet_ = true;
        bringInDue_ = false;
        say(seatName(s) + " brings in for " + std::to_string(c) + (at(chips_, s) == 0 ? " and is all in." : "."));
        break;
    }
    case kRaise: {
        const int to = a.args[0];
        const bool bet = currentBet_ == 0 && !bringInDue_;
        const bool complete = bringInDue_ || noFullBet_;
        const int size = complete ? to : to - currentBet_;
        put(s, to - at(committed_, s));
        bool full;
        if (betting_ == kFixedLimit) {
            if ((bet || complete) && altLimit_ > 0 && to == altLimit_) roundLimit_ = altLimit_;
            full = to >= (bet || complete ? 0 : fullRaiseLevel_) + roundLimit_;
            if (full) fullRaiseLevel_ = to;
        } else {
            full = size >= lastRaise_;
            if (full) {
                lastRaise_ = size;
                fullRaiseLevel_ = to;
            }
        }
        if (full) {
            ++bets_;
            noFullBet_ = false;
        }
        bringInDue_ = false;
        currentBet_ = to;
        at(raisedOn_, s) |= 1 << street_;
        say(seatName(s) + (bet ? " bets " + std::to_string(to)
                               : complete ? " completes the bet to " + std::to_string(to) : " raises to " + std::to_string(to)) +
            (at(chips_, s) == 0 ? " and is all in." : "."));
        break;
    }
    }
    at(acted_, s) = 1;
    at(betWhenActed_, s) = currentBet_;
    next(s);
}

int PokerMatch::pot() const {
    int p = 0;
    for (int t : total_) p += t;
    return p;
}
void PokerMatch::put(int s, int amount) {
    at(chips_, s) -= amount;
    at(committed_, s) += amount;
    at(total_, s) += amount;
}
void PokerMatch::ante(int s, int amount) {
    at(chips_, s) -= amount;
    at(total_, s) += amount;
}
int PokerMatch::liveCount() const {
    int k = 0;
    for (int s = 0; s < seats(); ++s) k += inHand(s);
    return k;
}
int PokerMatch::ableCount() const {
    int k = 0;
    for (int s = 0; s < seats(); ++s) k += canAct(s);
    return k;
}
int PokerMatch::nextLive(int s) const {
    const int n = seats();
    for (int i = 1; i <= n; ++i) {
        const int t = (s + i) % n;
        if (!at(out_, t)) return t;
    }
    return s;
}

bool PokerMatch::beginHand() {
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
        return false;
    }
    ++handNo_;
    phase_ = kBetting;
    street_ = 0;
    board_.clear();
    std::fill(committed_.begin(), committed_.end(), 0);
    std::fill(total_.begin(), total_.end(), 0);
    std::fill(folded_.begin(), folded_.end(), 0);
    std::fill(calledOn_.begin(), calledOn_.end(), 0);
    std::fill(raisedOn_.begin(), raisedOn_.end(), 0);
    std::fill(shown_.begin(), shown_.end(), 0);
    std::fill(winners_.begin(), winners_.end(), 0);
    startStack_ = chips_;
    return true;
}

void PokerMatch::resetRound(int unit, int limit) {
    std::fill(committed_.begin(), committed_.end(), 0);
    std::fill(acted_.begin(), acted_.end(), 0);
    std::fill(betWhenActed_.begin(), betWhenActed_.end(), 0);
    currentBet_ = 0;
    lastRaise_ = unit;
    fullRaiseLevel_ = 0;
    unit_ = unit;
    roundLimit_ = limit;
    altLimit_ = 0;
    bets_ = 0;
    noFullBet_ = false;
    bringInDue_ = false;
}

void PokerMatch::next(int from) {
    const int n = seats();
    if (liveCount() == 1) {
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
    roundOver();
}

int PokerMatch::minRaiseTo() const {
    if (betting_ == kFixedLimit) return (currentBet_ == 0 || noFullBet_ ? 0 : fullRaiseLevel_) + roundLimit_;
    return currentBet_ == 0 || noFullBet_ ? unit_ : currentBet_ + lastRaise_;
}

bool PokerMatch::mayRaise(int s) const {
    if (!(!at(acted_, s) || at(betWhenActed_, s) < fullRaiseLevel_)) return false;
    if (at(committed_, s) + at(chips_, s) <= currentBet_) return false;
    if (betting_ == kFixedLimit && bets_ >= 4) return false;
    if (currentBet_ == 0 && !mayOpen(s)) return false;
    // Someone else must be able to answer.
    for (int t = 0; t < seats(); ++t)
        if (t != s && canAct(t)) return true;
    return false;
}

std::vector<std::pair<int, int>> PokerMatch::raiseChoices(int s) const {
    std::vector<std::pair<int, int>> v;
    if (!mayRaise(s)) return v;
    const int maxTo = at(committed_, s) + at(chips_, s);
    const int minTo = minRaiseTo();
    if (betting_ == kFixedLimit) {
        const int to = std::min(minTo, maxTo);
        v.push_back({to < minTo ? kBtnAllIn : kBtnMin, to});
        if (currentBet_ == 0 && altLimit_ > 0 && std::min(altLimit_, maxTo) > to)
            v.push_back({kBtnBig, std::min(altLimit_, maxTo)});
        return v;
    }
    const int toCall = std::max(0, currentBet_ - at(committed_, s));
    const int after = pot() + toCall;
    int cap = maxTo;
    if (betting_ == kPotLimit) cap = std::min(maxTo, std::max(currentBet_ + after, minTo));
    auto add = [&](int id, int to) {
        if (to < minTo || to >= cap) return;
        for (const auto& x : v)
            if (x.second == to) return;
        v.push_back({id, to});
    };
    add(kBtnMin, minTo);
    add(kBtnHalf, currentBet_ + after / 2);
    add(kBtnPot, currentBet_ + after);
    v.push_back({cap == maxTo ? kBtnAllIn : cap == minTo ? kBtnMin : kBtnPot, cap});
    return v;
}

std::vector<std::pair<int, std::vector<int>>> PokerMatch::sidePots() const {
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

void PokerMatch::winUncontested() {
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

void PokerMatch::showdown() {
    const int n = seats();
    std::ostringstream sum;
    std::vector<int> value(static_cast<size_t>(n), -1), order;
    // Hands are shown from the dealer's left.
    for (int i = 1; i <= n; ++i) {
        const int s = (button_ + i) % n;
        if (!inHand(s)) continue;
        order.push_back(s);
        at(shown_, s) = 1;
        at(value, s) = showdownValue(s);
        const std::vector<Card> cs = shownCards(s);
        note(seatName(s) + " shows " + listCards(cs) + ": " + handName(at(value, s)) + ".");
    }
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
    // The box shows each hand's cards: the five that play lit (own cards
    // first), then the ones not used.
    std::vector<PauseRow> rows;
    if (!quiet_)
        for (int s : order) {
            PauseRow r;
            r.name = seatName(s);
            std::vector<Card> own, shared;
            showdownGroups(s, own, shared);
            int ownUsed = 0;
            scoringCards(own, shared, omahaRule(), r.lit, r.rest, ownUsed);
            r.text = handName(at(value, s));
            if (showdownCounts() && !shared.empty())
                r.text += " (" + std::to_string(ownUsed) + "+" + std::to_string(static_cast<int>(r.lit.size()) - ownUsed) + ")";
            r.win = at(winners_, s) != 0;
            rows.push_back(std::move(r));
        }
    const std::string key = showdownKey();
    endHand(sum, "Hand " + std::to_string(handNo_) + ": the showdown" + (key.empty() ? "" : "\n" + key), std::move(rows));
}

void PokerMatch::endHand(std::ostringstream& sum, const std::string& head, std::vector<PauseRow> rows) {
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
        at(outHand_, s) = handNo_;
        outOrder_.push_back(s);
        note(seatName(s) + " has no chips left and is out.");
        sum << seatName(s) << " is out.\n";
    }
    if (quiet_) {
        phase_ = kOver; // a simulation stops at the end of the hand
        return;
    }
    holdTable(); // the box shows over this hand, not the next one
    newHand();
    if (phase_ == kOver) sum << "\n" << resultText();
    else sum << nextHandNote();
    if (rows.empty()) pause(sum.str());
    else pause(head, std::move(rows), sum.str());
}

// ---- Screen helpers -----------------------------------------------------------------

std::string PokerMatch::tagLine(int s) const {
    if (at(out_, s) && at(holes_, s).empty()) return "out";
    std::string l = chipsText(at(chips_, s));
    l += roles(s);
    if (at(holes_, s).empty()) return l;
    if (at(folded_, s)) return l + " - folded";
    if (at(committed_, s) > 0) l += " - bet " + std::to_string(at(committed_, s));
    if (at(chips_, s) == 0) l += " - all in";
    return l;
}

std::pair<float, float> PokerMatch::place(int s, int viewer) const {
    const int n = seats();
    const int rel = ((s - viewer) % n + n) % n; // 1 .. n-1
    static const float pos[7][2] = {{270, 410}, {185, 250}, {400, 95}, {640, 95}, {880, 95}, {1095, 250}, {1010, 410}};
    static const int p1[] = {3}, p2[] = {1, 5}, p3[] = {1, 3, 5}, p4[] = {1, 2, 4, 5}, p5[] = {1, 2, 3, 4, 5},
                     p6[] = {0, 1, 2, 4, 5, 6}, p7[] = {0, 1, 2, 3, 4, 5, 6};
    static const int* const picks[] = {p1, p1, p2, p3, p4, p5, p6, p7};
    const int slot = picks[std::clamp(n - 1, 1, 7)][std::clamp(rel - 1, 0, 6)];
    return {pos[slot][0], pos[slot][1]};
}

void PokerMatch::addBetting(Scene& sc, int viewer) const {
    const bool myTurn = viewer >= 0 && viewer < seats() && phase_ == kBetting && viewer == turn_;
    if (!myTurn) {
        sc.prompt = "Waiting for " + seatName(turn_) + ".";
        return;
    }
    const int toCall = currentBet_ - at(committed_, viewer);
    const bool bet = currentBet_ == 0 && !bringInDue_;
    const bool complete = bringInDue_ || noFullBet_;
    const auto raises = raiseChoices(viewer);
    // The prompt names exactly the buttons given.
    int completeTo = 0;
    for (const auto& [id, to] : raises)
        if (complete && id != kBtnAllIn && to == minRaiseTo()) completeTo = to;
    std::string raiseWord;
    if (!raises.empty()) {
        if (completeTo) raiseWord = "complete to a full bet of " + std::to_string(completeTo) + (raises.size() > 1 ? " or more" : "");
        else raiseWord = bet ? "bet" : "raise";
    }
    if (bringInDue_) {
        const int c = std::min(bringIn_, at(chips_, viewer));
        sc.prompt = "You have the lowest card showing: bring in for " + std::to_string(c) +
                    (raiseWord.empty() ? "." : ", or " + raiseWord + "?");
        sc.buttons.push_back({kBtnBringIn, "Bring in " + std::to_string(c)});
    } else if (toCall > 0) {
        const int c = std::min(toCall, at(chips_, viewer));
        sc.prompt = std::string(c < toCall ? "All in to call: " : "") + std::to_string(c) + " to call" +
                    (noFullBet_ ? " (the bring-in)" : "") + ". " +
                    (raiseWord.empty() ? "Fold or call?" : "Fold, call or " + raiseWord + "?");
        sc.buttons.push_back({kBtnFold, "Fold"});
        sc.buttons.push_back({kBtnCall, c == at(chips_, viewer) ? "Call " + std::to_string(c) + " (all in)" : "Call " + std::to_string(c)});
    } else {
        sc.prompt = raiseWord.empty() ? "Nothing to call: check." : "Nothing to call. Check or " + raiseWord + "?";
        sc.buttons.push_back({kBtnCheck, "Check"});
    }
    for (const auto& [id, to] : raises) {
        std::string label;
        const std::string amt = std::to_string(to);
        if (to == completeTo && id != kBtnAllIn) label = "Complete to " + amt;
        else if (id == kBtnMin) label = bet ? "Bet " + amt : betting_ == kFixedLimit ? "Raise to " + amt : "Min raise to " + amt;
        else if (id == kBtnBig) label = "Big bet " + amt;
        else if (id == kBtnHalf) label = "Half pot " + amt;
        else if (id == kBtnPot) label = "Pot " + amt;
        else label = "All in " + amt;
        sc.buttons.push_back({id, label});
    }
}

void PokerMatch::addPotLines(Scene& sc) const {
    // Side pots only mean something once a player still in is all in
    // (before that, unequal bets in a round are just calls to come).
    bool someoneAllIn = false;
    for (int s = 0; s < seats(); ++s) someoneAllIn = someoneAllIn || (inHand(s) && at(chips_, s) == 0);
    const auto pots = sidePots();
    if (pots.size() > 1 && someoneAllIn)
        for (size_t i = 0; i < pots.size(); ++i)
            sc.sidebar.push_back((i == 0 ? std::string("Main pot ") : "Side pot " + std::to_string(i) + " ") +
                                 std::to_string(pots[i].first));
}

// ---- Computer players' helpers ------------------------------------------------------

int PokerMatch::activeOpponents(int seat) const {
    int k = 0;
    for (int s = 0; s < seats(); ++s) k += s != seat && inHand(s);
    return k;
}

Action PokerMatch::raiseTo(int seat, int want) const {
    const auto ch = raiseChoices(seat);
    if (ch.empty()) return callOrCheck(seat);
    int best = ch[0].second;
    for (const auto& [id, to] : ch) {
        (void)id;
        if (std::abs(to - want) < std::abs(best - want)) best = to;
    }
    return {kRaise, seat, {best}};
}
Action PokerMatch::callOrCheck(int seat) const {
    if (bringInDue_) return {kBringIn, seat, {}};
    return currentBet_ > at(committed_, seat) ? Action{kCall, seat, {}} : Action{kCheck, seat, {}};
}
Action PokerMatch::foldOrCheck(int seat) const {
    if (bringInDue_) return {kBringIn, seat, {}};
    return currentBet_ > at(committed_, seat) ? Action{kFold, seat, {}} : Action{kCheck, seat, {}};
}

Action PokerMatch::decideByEquity(int seat, int eq, bool firstRound, tabletop::Rng& rng) const {
    const int toCall = std::min(currentBet_ - at(committed_, seat), at(chips_, seat));
    const int opp = activeOpponents(seat);
    const int p = pot();
    const int fair = 1000 / (opp + 1); // an even share
    // The share of the final pot a call costs, in thousandths.
    const int price = toCall > 0 ? toCall * 1000 / (p + toCall) : 0;
    const int unit = betting_ == kFixedLimit ? roundLimit_ : unit_;
    if (firstRound && toCall <= unit && eq < fair) {
        // Weak hands see the next card only when it is cheap.
        if (toCall <= 0) return foldOrCheck(seat);
        if (eq * 10 >= fair * 8 && toCall * 2 <= unit) return callOrCheck(seat);
        return foldOrCheck(seat);
    }
    // Above an even share, by part of the way to certainty.
    const int strong = fair + (1000 - fair) * 2 / 5, good = fair + (1000 - fair) / 5;
    if (eq >= strong) {
        // Strong: build the pot; slow down now and then.
        if (rng.below(5) == 0 && toCall <= 0 && !firstRound) return callOrCheck(seat);
        const int size = eq >= fair + (1000 - fair) * 3 / 5 ? p + toCall : (p + toCall) * 2 / 3;
        return raiseTo(seat, currentBet_ + std::max(size, unit));
    }
    if (eq >= good && toCall <= 0) return raiseTo(seat, currentBet_ + std::max(p / 2, unit));
    if (toCall <= 0) {
        // A bluff now and then when few are left.
        if (opp <= 2 && !firstRound && rng.below(6) == 0) return raiseTo(seat, p / 2);
        return callOrCheck(seat);
    }
    if (eq > price + 30) return callOrCheck(seat);
    return foldOrCheck(seat);
}

int PokerMatch::boardEquity(int seat, int sims, tabletop::Rng& rng, bool omaha,
                            const std::function<bool(const Card*, int)>& plausible) const {
    const auto& hole = at(holes_, seat);
    const int h = static_cast<int>(hole.size());
    Sampler deal;
    std::vector<Card> known = hole;
    known.insert(known.end(), board_.begin(), board_.end());
    for (int s = 0; s < seats(); ++s)
        if (s != seat && at(shown_, s)) known.insert(known.end(), at(holes_, s).begin(), at(holes_, s).end());
    for (Card c = 0; c < 52; ++c)
        if (!hasCard(known, c)) deal.pool.push_back(c);
    std::vector<int> opps;
    for (int s = 0; s < seats(); ++s)
        if (s != seat && inHand(s)) opps.push_back(s);
    const int opp = static_cast<int>(opps.size());
    const int needBoard = 5 - static_cast<int>(board_.size());
    long long score = 0;
    Card cs[7], theirs[4];
    for (int k = 0; k < sims; ++k) {
        // A partial shuffle: just the cards needed; an opponent's hole
        // cards are drawn again (a few times) while outside its range.
        for (int i = 0; i < needBoard; ++i) deal.take(i, rng);
        for (int o = 0; o < opp; ++o) {
            const int i = needBoard + h * o;
            for (int tries = 0; tries < 6; ++tries) {
                for (int j = 0; j < h; ++j) deal.take(i + j, rng);
                for (int j = 0; j < h; ++j) theirs[j] = deal[i + j];
                if (plausible(theirs, at(opps, o))) break;
            }
        }
        int b = 0;
        for (Card c : board_) cs[b++] = c;
        for (int i = 0; i < needBoard; ++i) cs[b++] = deal[i];
        int mine;
        if (omaha) {
            mine = omahaValue(hole.data(), h, cs, 5);
        } else {
            cs[5] = hole[0];
            cs[6] = hole[1];
            mine = handValue(cs, 7);
        }
        int better = 0, ties = 0;
        for (int o = 0; o < opp; ++o) {
            int v;
            if (omaha) {
                for (int j = 0; j < h; ++j) theirs[j] = deal[needBoard + h * o + j];
                v = omahaValue(theirs, h, cs, 5);
            } else {
                cs[5] = deal[needBoard + 2 * o];
                cs[6] = deal[needBoard + 2 * o + 1];
                v = handValue(cs, 7);
            }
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

} // namespace ct::poker
