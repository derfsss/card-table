// The contract rummy engine (see contract.hpp): Kalooki and Shanghai Rummy.
#include "families/contract/contract.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <sstream>

#include "cards/table.hpp"
#include "families/rummy/rummy.hpp"

namespace ct::contract {

namespace {

enum Phase { kDrawPhase, kBuyPhase, kPlayPhase, kOver };
enum ButtonId { kBtnGoDown = 1, kBtnMeld = 2, kBtnDiscard = 3, kBtnView = 4, kBtnBuy = 5, kBtnPass = 6 };
enum ZoneId { kZStock = 1, kZDiscard = 2, kZTable = 3, kZMeld = 10 };

constexpr int kViews = 2;
const char* const kViewNames[kViews] = {"suit", "rank"};

// ---- Melds --------------------------------------------------------------------

struct Meld {
    bool run = false;
    int suit = -1;  // a run's suit
    int start = 0;  // a set's rank, or a run's first place (1..14)
    std::vector<Card> cards;
    int owner = -1;
    int lo() const { return start; }
    int hi() const { return start + static_cast<int>(cards.size()) - 1; }
};

int jokersIn(const std::vector<Card>& cs) {
    int j = 0;
    for (Card c : cs) j += isJoker(c);
    return j;
}

// Whether a real card stands at place p of a run (the ace at 1 or 14).
bool fitsPlace(Card c, int p) {
    if (isJoker(c)) return true;
    return rankOf(c) == kAce ? (p == 1 || p == 14) : rankOf(c) == p;
}
// The rank of the real card for place p (1 -> the ace).
int rankAt(int p) { return p == 1 ? kAce : p; }
int minPlace(const Rules& r) { return r.aceLow ? 1 : 2; }

// Checks a meld; `fresh` when it is being laid down new. Fills in a run's suit.
bool validMeld(const Rules& r, Meld& m, bool fresh) {
    const int n = static_cast<int>(m.cards.size());
    for (Card c : m.cards)
        if (c < 0 || c > kJoker) return false;
    const int jk = jokersIn(m.cards), nat = n - jk;
    if (nat < 1 || jk > r.maxJokers) return false;
    if (!m.run) {
        if (n < r.setMin || m.start < 2 || m.start > 14 || nat < r.setNaturals) return false;
        for (Card c : m.cards)
            if (!isJoker(c) && rankOf(c) != m.start) return false;
        return true;
    }
    if (n < r.runMin || m.lo() < minPlace(r) || m.hi() > 14) return false;
    int suit = -1;
    for (int i = 0; i < n; ++i) {
        const Card c = m.cards[static_cast<size_t>(i)];
        if (isJoker(c)) {
            if (r.noAdjacentJokers && i > 0 && isJoker(m.cards[static_cast<size_t>(i - 1)])) return false;
            continue;
        }
        if (suit < 0) suit = suitOf(c);
        if (suitOf(c) != suit || !fitsPlace(c, m.start + i)) return false;
    }
    if (fresh && r.oneJokerInShortRun && n == r.runMin && jk > 1) return false;
    m.suit = suit;
    return true;
}

// One player's melds together: the rules on repeated ranks and suits.
// `fresh` are the melds being laid now (the contract, or one more meld).
bool ownOk(const Rules& r, const std::vector<const Meld*>& own, const std::vector<Meld>& fresh) {
    std::vector<const Meld*> all = own;
    for (const Meld& m : fresh) all.push_back(&m);
    for (size_t i = 0; i < all.size(); ++i)
        for (size_t j = i + 1; j < all.size(); ++j) {
            const Meld& a = *all[i];
            const Meld& b = *all[j];
            if (a.run != b.run) continue;
            if (!a.run && r.setsDistinctRanks && a.start == b.start) return false;
            if (a.run && r.runsDistinctSuits && a.suit == b.suit) return false;
        }
    if (r.noTouchingRuns)
        for (size_t i = 0; i < fresh.size(); ++i)
            for (size_t j = 0; j < fresh.size(); ++j) {
                const Meld& a = fresh[i];
                const Meld& b = fresh[j];
                if (i != j && a.run && b.run && a.suit == b.suit && a.hi() + 1 == b.lo()) return false;
            }
    return true;
}

bool parseMeld(const std::vector<int>& args, size_t& at, Meld& m) {
    if (at + 3 > args.size()) return false;
    const int kind = args[at], start = args[at + 1], n = args[at + 2];
    if (kind < 0 || kind > 1 || n < 1 || n > 40 || at + 3 + static_cast<size_t>(n) > args.size()) return false;
    m = Meld{};
    m.run = kind == 1;
    m.start = start;
    m.cards.assign(args.begin() + static_cast<long>(at) + 3, args.begin() + static_cast<long>(at) + 3 + n);
    at += 3 + static_cast<size_t>(n);
    return true;
}

// A meld in words for the log: "three Kings", "the 3 to 6 of Clubs (a joker as the 5)".
std::string meldText(const Meld& m) {
    std::vector<int> as;
    for (size_t i = 0; i < m.cards.size(); ++i) as.push_back(m.run ? m.start + static_cast<int>(i) : m.start);
    return rummy::meldWords(m.cards, m.run, as);
}

const char* const kNumWords[] = {"no", "one", "two", "three", "four", "five", "six"};
std::string numWord(int n) { return n >= 0 && n <= 6 ? kNumWords[n] : std::to_string(n); }

// ---- The contract solver ------------------------------------------------------
// Finds melds for a contract among the given cards. With `leftover`, cards
// may be left out (the most points melded wins); without, every card must be
// used. Jokers fill gaps and ends; a real card that is there is always used in
// a run rather than a joker. Bounded by `budget` steps; deterministic.

class Solver {
public:
    Solver(const Rules& r, const std::vector<Card>& cards, int sets, int runs, bool leftover,
           const std::vector<const Meld*>& own, long budget)
        : r_(r), needS_(sets), needR_(runs), left_(leftover), own_(own), budget_(budget) {
        for (Card c : cards) {
            if (isJoker(c)) ++jokers_;
            else if (c >= 0 && c < 52) ++cnt_[suitOf(c)][rankOf(c)];
        }
        if (r_.aceLow) order_.push_back(kAce);
        for (int k = 2; k <= kKing; ++k) order_.push_back(k);
        if (!r_.aceLow) order_.push_back(kAce);
    }

    std::optional<std::vector<Meld>> solve() {
        go();
        return best_;
    }

private:
    const Rules& r_;
    int cnt_[4][15] = {};
    int jokers_ = 0;
    int needS_, needR_;
    bool left_;
    std::vector<const Meld*> own_;
    long steps_ = 0, budget_;
    std::vector<int> order_;
    std::vector<Meld> cur_;
    int haveS_ = 0, haveR_ = 0, curVal_ = 0;
    std::optional<std::vector<Meld>> best_;
    int bestVal_ = -1;
    bool done_ = false;

    int val(Card c) const { return r_.value ? r_.value(c) : 1; }

    bool next(int& rank, int& suit) const {
        for (int rk : order_)
            for (int s = 0; s < 4; ++s)
                if (cnt_[s][rk] > 0) {
                    rank = rk;
                    suit = s;
                    return true;
                }
        return false;
    }

    void go() {
        if (done_ || ++steps_ > budget_) return;
        const bool full = haveS_ == needS_ && haveR_ == needR_;
        int rk = 0, su = 0;
        if (!next(rk, su)) {
            leaf();
            return;
        }
        if (full) {
            if (left_) leaf();
            return;
        }
        if (haveS_ < needS_) trySets(rk, su);
        if (haveR_ < needR_) tryRuns(rk, su);
        if (left_) {
            --cnt_[su][rk];
            go();
            ++cnt_[su][rk];
        }
    }

    void commit(Meld m, int value) {
        if (!validMeld(r_, m, true)) return;
        (m.run ? haveR_ : haveS_)++;
        curVal_ += value;
        cur_.push_back(m);
        go();
        cur_.pop_back();
        curVal_ -= value;
        (m.run ? haveR_ : haveS_)--;
    }

    void trySets(int rk, int su) {
        int avail[4];
        for (int s = 0; s < 4; ++s) avail[s] = cnt_[s][rk];
        // Every choice of how many of each suit (the suit of the card being
        // placed at least one), most cards first.
        int k[4];
        for (k[0] = avail[0]; k[0] >= 0; --k[0])
            for (k[1] = avail[1]; k[1] >= 0; --k[1])
                for (k[2] = avail[2]; k[2] >= 0; --k[2])
                    for (k[3] = avail[3]; k[3] >= 0; --k[3]) {
                        if (k[su] < 1 || done_) continue;
                        const int nat = k[0] + k[1] + k[2] + k[3];
                        if (nat < r_.setNaturals) continue;
                        const int j = std::max(0, r_.setMin - nat);
                        if (j > jokers_ || j > r_.maxJokers) continue;
                        Meld m;
                        m.start = rk;
                        int v = 0;
                        for (int s = 0; s < 4; ++s)
                            for (int i = 0; i < k[s]; ++i) m.cards.push_back(makeCard(s, rk)), v += val(makeCard(s, rk));
                        for (int i = 0; i < j; ++i) m.cards.push_back(kJoker), v += val(kJoker);
                        for (int s = 0; s < 4; ++s) cnt_[s][rk] -= k[s];
                        jokers_ -= j;
                        commit(m, v);
                        jokers_ += j;
                        for (int s = 0; s < 4; ++s) cnt_[s][rk] += k[s];
                    }
    }

    bool jokerOk(const std::vector<Card>& cs, bool atFront) const {
        if (jokers_ <= 0 || jokersIn(cs) >= r_.maxJokers) return false;
        if (r_.noAdjacentJokers && !cs.empty() && isJoker(atFront ? cs.front() : cs.back())) return false;
        return true;
    }

    // Extends a run upwards from place p (its cards so far consumed).
    void up(Meld& m, int p, int value) {
        if (done_ || steps_ > budget_) return;
        if (static_cast<int>(m.cards.size()) >= r_.runMin) commit(m, value);
        if (p > 14) return;
        const int rk = rankAt(p);
        if (cnt_[m.suit][rk] > 0) {
            const Card c = makeCard(m.suit, rk);
            --cnt_[m.suit][rk];
            m.cards.push_back(c);
            up(m, p + 1, value + val(c));
            m.cards.pop_back();
            ++cnt_[m.suit][rk];
        } else if (jokerOk(m.cards, false)) {
            --jokers_;
            m.cards.push_back(kJoker);
            up(m, p + 1, value + val(kJoker));
            m.cards.pop_back();
            ++jokers_;
        }
    }

    // Extends a run downwards from place p (for a run ending in a high ace).
    void down(Meld& m, int p, int value) {
        if (done_ || steps_ > budget_) return;
        if (static_cast<int>(m.cards.size()) >= r_.runMin) commit(m, value);
        if (p < 2) return;
        if (cnt_[m.suit][p] > 0) {
            const Card c = makeCard(m.suit, p);
            --cnt_[m.suit][p];
            m.cards.insert(m.cards.begin(), c);
            --m.start;
            down(m, p - 1, value + val(c));
            ++m.start;
            m.cards.erase(m.cards.begin());
            ++cnt_[m.suit][p];
        } else if (jokerOk(m.cards, true)) {
            --jokers_;
            m.cards.insert(m.cards.begin(), kJoker);
            --m.start;
            down(m, p - 1, value + val(kJoker));
            ++m.start;
            m.cards.erase(m.cards.begin());
            ++jokers_;
        }
    }

    void tryRuns(int rk, int su) {
        const Card c = makeCard(su, rk);
        --cnt_[su][rk];
        if (rk == kAce && r_.aceLow) {
            // The ace low (A-2-3-4...), or high at the top of a run.
            Meld lo;
            lo.run = true;
            lo.suit = su;
            lo.start = 1;
            lo.cards = {c};
            up(lo, 2, val(c));
            Meld hi;
            hi.run = true;
            hi.suit = su;
            hi.start = 14;
            hi.cards = {c};
            down(hi, 13, val(c));
        } else {
            const int p = rk; // the lowest real card of its run
            for (int lj = 0; lj <= 2 && lj <= jokers_ && !done_; ++lj) {
                const int start = p - lj;
                if (start < minPlace(r_) || lj > r_.maxJokers) break;
                if (r_.noAdjacentJokers && lj >= 2) break;
                Meld m;
                m.run = true;
                m.suit = su;
                m.start = start;
                m.cards.assign(static_cast<size_t>(lj), kJoker);
                m.cards.push_back(c);
                jokers_ -= lj;
                up(m, p + 1, val(c) + lj * val(kJoker));
                jokers_ += lj;
            }
        }
        ++cnt_[su][rk];
    }

    // All slots filled: place any jokers still free, check the whole, keep the best.
    void leaf() {
        if (haveS_ != needS_ || haveR_ != needR_ || done_) return;
        std::vector<Meld> res = cur_;
        int j = jokers_, v = curVal_;
        bool moved = true;
        while (j > 0 && moved) {
            moved = false;
            for (Meld& m : res) {
                if (j == 0) break;
                if (jokersIn(m.cards) >= r_.maxJokers) continue;
                if (!m.run) {
                    m.cards.push_back(kJoker);
                } else if (m.hi() < 14 && !(r_.noAdjacentJokers && isJoker(m.cards.back()))) {
                    m.cards.push_back(kJoker);
                } else if (m.lo() > minPlace(r_) && !(r_.noAdjacentJokers && isJoker(m.cards.front()))) {
                    m.cards.insert(m.cards.begin(), kJoker);
                    --m.start;
                } else {
                    continue;
                }
                --j;
                v += val(kJoker);
                moved = true;
            }
        }
        bool ok = (j == 0 || left_);
        for (Meld& m : res) ok = ok && validMeld(r_, m, true);
        ok = ok && ownOk(r_, own_, res);
        if (!ok && left_ && j != jokers_) {
            // Without the extra jokers, then.
            res = cur_;
            v = curVal_;
            ok = ownOk(r_, own_, res);
        }
        if (!ok) return;
        if (!left_) {
            best_ = res;
            done_ = true;
            return;
        }
        if (v > bestVal_) {
            bestVal_ = v;
            best_ = res;
        }
    }
};

// ---- How far a hand is from its contract (computer players) -------------------
// The fewest cards still missing, counting jokers as fillers: 0 means the
// contract can (very probably) be laid down. Each set or run is a window of
// its minimum length; a fast estimate, not the solver.

class Distance {
public:
    Distance(const Rules& r, const std::vector<Card>& hand, int sets, int runs) : r_(r), sets_(sets), runs_(runs) {
        for (Card c : hand) {
            if (isJoker(c)) ++jokers_;
            else if (c >= 0 && c < 52) ++cnt_[suitOf(c)][rankOf(c)];
        }
        setCap_ = std::max(0, std::min(r_.maxJokers, r_.setMin - r_.setNaturals));
        runCap_ = r_.noAdjacentJokers ? (r_.runMin + 1) / 2 : r_.runMin - 1;
        if (r_.oneJokerInShortRun) runCap_ = std::min(runCap_, 1);
        runCap_ = std::min(runCap_, r_.maxJokers);
    }
    int value() {
        // Candidates, the most promising first (so a good answer is found
        // early and bounds the rest): ranks by cards held, run windows by
        // places held.
        for (int rk = 2; rk <= 14; ++rk) {
            int total = 0;
            for (int s = 0; s < 4; ++s) total += cnt_[s][rk];
            if (total > 0) setC_.push_back({std::min(total, r_.setMin), rk});
        }
        for (int su = 0; su < 4; ++su)
            for (int lo = minPlace(r_); lo <= 15 - r_.runMin; ++lo) {
                int have = 0;
                for (int p = lo; p < lo + r_.runMin; ++p) have += cnt_[su][rankAt(p)] > 0;
                if (have >= 2) runC_.push_back({have, su * 16 + lo});
            }
        auto byFirst = [](const std::pair<int, int>& x, const std::pair<int, int>& y) {
            return x.first != y.first ? x.first > y.first : x.second < y.second;
        };
        std::stable_sort(setC_.begin(), setC_.end(), byFirst);
        std::stable_sort(runC_.begin(), runC_.end(), byFirst);
        go(0, 0, 0, 0);
        return std::max(0, best_);
    }

private:
    const Rules& r_;
    int sets_, runs_;
    int cnt_[4][15] = {};
    int jokers_ = 0, setCap_ = 0, runCap_ = 0;
    int best_ = 1 << 20;
    long steps_ = 0;
    std::vector<std::pair<int, int>> setC_, runC_; // (quality, rank or suit*16+first place)
    std::vector<int> chosenRuns_;

    void go(int slot, size_t idx, int missing, int fill) {
        if (++steps_ > 20000) return;
        if (best_ <= 0) return;
        // A lower bound for the slots still open: candidates come best first,
        // so each later slot misses at least what the next candidate does.
        int lb = missing;
        for (int k = slot; k < sets_ + runs_; ++k) {
            if (k < sets_) {
                const size_t at = idx + static_cast<size_t>(k - slot);
                lb += r_.setMin - (at < setC_.size() ? setC_[at].first : 0);
            } else {
                const size_t at = (slot < sets_ ? 0 : idx) + static_cast<size_t>(k - std::max(slot, sets_));
                lb += r_.runMin - (at < runC_.size() ? runC_[at].first : 1);
            }
        }
        if (lb - jokers_ >= best_) return;
        if (slot == sets_ + runs_) {
            best_ = std::min(best_, missing - std::min(jokers_, fill));
            return;
        }
        if (slot < sets_) {
            const bool lastSet = slot + 1 == sets_;
            for (size_t i = idx; i < setC_.size(); ++i) {
                const int rk = setC_[i].second;
                // Take up to setMin cards, one per suit first.
                int took[4] = {};
                int t = 0;
                for (int pass = 0; pass < 3 && t < r_.setMin; ++pass)
                    for (int s = 0; s < 4 && t < r_.setMin; ++s)
                        if (cnt_[s][rk] > 0) --cnt_[s][rk], ++took[s], ++t;
                const int miss = r_.setMin - t;
                go(slot + 1, lastSet ? 0 : i + 1, missing + miss, fill + std::min(setCap_, miss));
                for (int s = 0; s < 4; ++s) cnt_[s][rk] += took[s];
            }
            // None of this hand's ranks: all missing.
            go(slot + 1, lastSet ? 0 : setC_.size(), missing + r_.setMin, fill + setCap_);
            return;
        }
        for (size_t i = idx; i < runC_.size(); ++i) {
            const int su = runC_[i].second / 16, lo = runC_[i].second % 16;
            bool ok = true;
            for (int k : chosenRuns_) {
                if (k / 16 != su) continue;
                if (r_.runsDistinctSuits) ok = false;
                const int gap = r_.runMin + (r_.noTouchingRuns ? 1 : 0);
                if (std::abs(k % 16 - lo) < gap) ok = false;
            }
            if (!ok) continue;
            int have = 0;
            bool took[15] = {};
            for (int p = lo; p < lo + r_.runMin; ++p) {
                const int rk = rankAt(p);
                if (cnt_[su][rk] > 0 && !took[rk]) --cnt_[su][rk], took[rk] = true, ++have;
            }
            const int miss = r_.runMin - have;
            chosenRuns_.push_back(runC_[i].second);
            go(slot + 1, i + 1, missing + miss, fill + std::min(runCap_, miss));
            chosenRuns_.pop_back();
            for (int rk = 0; rk < 15; ++rk)
                if (took[rk]) ++cnt_[su][rk];
        }
        // A run built from (at most) one card.
        go(slot + 1, runC_.size(), missing + r_.runMin - 1, fill + runCap_);
    }
};

// ---- The match ----------------------------------------------------------------

class ContractMatch : public Match {
public:
    ContractMatch(const Setup& s, const Rules& r, const TestDeal* test) : Match(s), r_(r) {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        view_.assign(static_cast<size_t>(n), 0);
        dealer_ = rng_.below(n);
        if (test) {
            if (static_cast<int>(test->scores.size()) == n) scores_ = test->scores;
            dealer_ = test->dealer % n;
            dealNo_ = std::clamp(test->deal, 0, static_cast<int>(r_.deals.size()) - 1);
        }
        startDeal(test, false);
    }

    // A copy of the game state. The action list and all but the newest lines
    // of the log are left out: a game of nine deals has thousands of lines,
    // and copying them for every computer move (hiddenCopy) was most of the
    // time spent. The newest lines are kept for the table shown behind the
    // end-of-deal box (a copy), whose log panel shows them; nothing else
    // reads a copy's past (TableScreen::describe reads only the lines it adds).
    std::unique_ptr<Match> clone() const override { return std::make_unique<ContractMatch>(*this, 0); }
    ContractMatch(const ContractMatch& o, int) : Match(o.setup_) { copyFrom(o); }

    std::string resultScore(int s) const override { return countOf(score(s), "point"); }

    int score(int s) const { return scores_[static_cast<size_t>(s)]; }
    bool isDown(int s) const { return down_[static_cast<size_t>(s)]; }
    int dealIndex() const { return dealNo_; }
    int handSize(int s) const { return static_cast<int>(hands_[static_cast<size_t>(s)].size()); }
    std::vector<Card> meldCards(int m) const {
        return m >= 0 && m < static_cast<int>(table_.size()) ? table_[static_cast<size_t>(m)].cards : std::vector<Card>{};
    }

    // ---- Rules ----------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        if (phase_ == kOver) return {};
        if (phase_ == kBuyPhase) return {buyer_};
        return {turn_};
    }

    bool isLegal(const Action& a) const override {
        if (phase_ == kOver || a.seat < 0 || a.seat >= seats()) return false;
        const int me = phase_ == kBuyPhase ? buyer_ : turn_;
        if (a.seat != me) return false;
        const auto& hand = hands_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: return a.args.size() == 1 && a.args[0] >= 0 && a.args[0] < kViews;
        case kDraw: return phase_ == kDrawPhase && a.args.empty();
        case kTake: return phase_ == kDrawPhase && a.args.empty() && mayTake(a.seat);
        case kBuy:
        case kPass: return phase_ == kBuyPhase && a.args.empty();
        case kGoDown: {
            if (phase_ != kPlayPhase || isDown(a.seat) || a.args.empty()) return false;
            std::vector<Meld> ms;
            if (!parseDown(a.args, ms)) return false;
            return goDownOk(a.seat, ms);
        }
        case kMeld: {
            if (phase_ != kPlayPhase || !isDown(a.seat) || !r_.extraMelds) return false;
            size_t at = 0;
            Meld m;
            if (!parseMeld(a.args, at, m) || at != a.args.size() || !validMeld(r_, m, true)) return false;
            if (!hasAll(hand, m.cards)) return false;
            return ownOk(r_, ownMelds(a.seat), {m});
        }
        case kLayoff: {
            if (phase_ != kPlayPhase || !isDown(a.seat) || a.args.size() != 3) return false;
            return layoffOk(a.seat, a.args[0], a.args[1], a.args[2]);
        }
        case kSwap: {
            if (phase_ != kPlayPhase || !isDown(a.seat) || !r_.jokerSwap || a.args.size() != 2) return false;
            return swapOk(a.seat, a.args[0], a.args[1]);
        }
        case kDiscard: {
            if (phase_ != kPlayPhase || a.args.size() != 1 || !hasCard(hand, a.args[0])) return false;
            if (isJoker(a.args[0]) && !r_.discardJokers) return jokersIn(hand) == static_cast<int>(hand.size());
            return true;
        }
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        if (phase_ == kOver) return v;
        auto w = waitingOn();
        if (w.empty() || w[0] != seat) return v;
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        add({kView, seat, {(view_[static_cast<size_t>(seat)] + 1) % kViews}});
        if (phase_ == kBuyPhase) {
            add({kBuy, seat, {}});
            add({kPass, seat, {}});
            return v;
        }
        if (phase_ == kDrawPhase) {
            add({kDraw, seat, {}});
            add({kTake, seat, {}});
            return v;
        }
        if (auto a = autoGoDown(seat)) add(*a);
        for (const Action& a : shedActions(seat)) add(a);
        std::vector<Card> tried;
        for (Card c : hands_[static_cast<size_t>(seat)]) {
            if (hasCard(tried, c)) continue;
            tried.push_back(c);
            add({kDiscard, seat, {c}});
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> order(static_cast<size_t>(seats()));
        for (int s = 0; s < seats(); ++s) order[static_cast<size_t>(s)] = s;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return score(a) < score(b); });
        return order;
    }

    std::string resultText() const override {
        const auto st = standings();
        return seatName(st[0]) + " wins with the fewest penalty points (" + std::to_string(score(st[0])) + ").";
    }

    // ---- Tutorial ---------------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        std::vector<TutorialNote> t;
        const int deals = static_cast<int>(r_.deals.size());
        t.push_back({"Welcome to " + r_.name + ". There are " + std::to_string(deals) +
                         " deals, and each has a contract: so many " + r_.sets + " (" + setDef() + ") and " + r_.runs +
                         " (" + runDef() + ") that you must lay down together before you can do anything else. Then "
                         "get rid of the rest of your cards. Cards left in your hand when someone goes out are penalty "
                         "points: the lowest total after the last deal wins.",
                     kPointNothing});
        t.push_back({"These are your cards. Only you can see them. The Sort button puts them by suit or by rank.",
                     kZoneHand});
        t.push_back({"The other players. Their cards are face down.", kZoneOpponent + (viewer + 1) % seats()});
        t.push_back({"The stock: draw the top card, unseen.", kZStock});
        t.push_back({"The discard pile: on your turn you may take the top card instead" +
                         std::string(r_.takeAfterDown ? "." : " (until you have gone down).") +
                         " When the player whose turn it is draws from the stock instead, the others may " + r_.buy +
                         " that card out of turn - but they also take " + numWord(r_.buyExtra) +
                         (r_.buyExtra == 1 ? " card" : " cards") + " from the stock, and each player may " + r_.buy +
                         " only " + numWord(r_.buyLimit) + " times a deal.",
                     kZDiscard});
        t.push_back({"Melds go here. Once you have gone down you may add cards to anybody's melds" +
                         std::string(r_.extraMelds ? " and lay down more melds of your own." : "."),
                     kZTable});
        t.push_back({"A turn: draw (stock or discard), go down if you can (select the cards and press Go down, or just "
                     "press Go down to let the table choose), add cards to melds (select one and click the meld), "
                     "then discard one card. Jokers are wild.",
                     kPointButtons});
        t.push_back({"This deal's contract and everyone's penalty points are here. " + r_.valuesText, kPointSidebar});
        t.push_back({"Every move is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    // The discard pile's top card. A deal can end in the middle of a buy (the
    // stock runs out on the extra cards), with the pile empty: the table
    // frozen behind the end-of-deal box still shows the buy.
    std::string topDiscardName() const { return discard_.empty() ? "discard" : cardName(discard_.back()); }

    std::string tutorialHelp(int seat) const override {
        const std::string con = contractText(dealNo_);
        if (phase_ == kBuyPhase) {
            return seatName(turn_) + " is drawing from the stock, so you may " + r_.buy + " the " +
                   topDiscardName() + " out of turn. You would also take " + numWord(r_.buyExtra) +
                   (r_.buyExtra == 1 ? " card" : " cards") + " from the stock, and you can't lay down or discard until "
                   "your own turn. You have " + std::to_string(buysLeft(seat)) + " " + r_.buys +
                   " left this deal. It is worth it when the card helps you make the contract (" + con +
                   "); every extra card costs penalty points if someone goes out.";
        }
        if (phase_ == kDrawPhase) {
            std::string t = "Your turn: first take a card. Click the stock for an unknown card";
            if (mayTake(seat)) t += ", or the discard pile for the " + topDiscardName();
            t += ". ";
            if (isDown(seat)) {
                t += "You have gone down, so now you just want to get rid of cards: draw, add what you can to the "
                     "melds, and discard.";
                if (!r_.takeAfterDown) t += " Once down you may only draw from the stock.";
            } else {
                t += "This deal's contract is " + con + ". Take the discard if it helps you towards that; otherwise "
                     "draw from the stock (the other players may then " + r_.buy + " the discard).";
            }
            return t;
        }
        std::string t;
        if (!isDown(seat)) {
            if (autoGoDown(seat))
                t = "You can make the contract (" + con + ") now: press Go down with nothing selected and the table "
                    "lays it down for you, or select exactly the cards you want to use and press Go down. ";
            else
                t = "You can't make the contract (" + con + ") yet. Keep the cards that are building " + r_.sets +
                    " and " + r_.runs + ". ";
            if (lastDeal() && r_.lastAllOut)
                t += "In this last deal you must lay down every card at once, with no discard. ";
        } else {
            const auto shed = shedActions(seat);
            if (!shed.empty())
                t = "You can add cards to the melds on the table: select one card and click the meld. Every card you "
                    "get rid of is fewer penalty points. ";
            else
                t = "Nothing of yours fits the melds on the table right now. ";
            if (r_.extraMelds) t += "You may also lay down new " + r_.sets + " and " + r_.runs + " (select, press Meld). ";
        }
        t += "End your turn by discarding one card (select it, press Discard). Throw high cards when someone looks "
             "close to going out.";
        if (!r_.discardJokers) t += " Jokers may not be discarded.";
        return t;
    }

    // ---- Computer players -------------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        if (phase_ == kBuyPhase) return {aiBuys(seat, level, rng) ? kBuy : kPass, seat, {}};
        if (phase_ == kDrawPhase) return {aiTakes(seat, level, rng) ? kTake : kDraw, seat, {}};
        if (!isDown(seat)) {
            if (auto a = autoGoDown(seat)) return *a;
        } else if (level >= 2 || rng.below(10) < 7) {
            const auto shed = shedActions(seat);
            if (!shed.empty()) return shed.front();
        }
        return {kDiscard, seat, {aiDiscard(seat, level, rng)}};
    }

    // ---- Screen -------------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = handSize(s);
            std::string l = std::to_string(score(s)) + " pts";
            if (isDown(s)) l += "  melded";
            // Used of the limit, as the sidebar says ("calls used: 1 of 3").
            if (buysUsed_[static_cast<size_t>(s)] > 0)
                l += "  " + r_.buys + " " + std::to_string(buysUsed_[static_cast<size_t>(s)]) + "/" +
                     std::to_string(r_.buyLimit);
            if (s == dealer_) l += "  (dealer)";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, waitingOn());

        Zone st;
        st.id = kZStock;
        st.lay = Lay::Pile;
        st.x = 548;
        st.y = 172;
        st.scale = 0.8f;
        st.label = "Stock";
        st.showEmpty = true;
        st.target = true;
        if (!stock_.empty()) st.cards.push_back(SceneCard{kNoCard, false});
        st.count = static_cast<int>(stock_.size());
        sc.zones.push_back(st);

        Zone dz;
        dz.id = kZDiscard;
        dz.lay = Lay::Pile;
        dz.x = 660;
        dz.y = 172;
        dz.scale = 0.8f;
        dz.label = "Discards";
        dz.showEmpty = true;
        dz.target = true;
        if (!discard_.empty()) {
            SceneCard c{discard_.back(), true};
            c.glow = phase_ == kBuyPhase;
            dz.cards.push_back(c);
        }
        dz.count = static_cast<int>(discard_.size());
        sc.zones.push_back(dz);

        // Melds, grouped by owner.
        if (table_.empty()) {
            Zone tz;
            tz.id = kZTable;
            tz.lay = Lay::Row;
            tz.x = 600;
            tz.y = 360;
            tz.label = "Melds go here";
            sc.zones.push_back(tz);
        } else {
            std::vector<int> order;
            for (int s = 0; s < n; ++s)
                for (size_t i = 0; i < table_.size(); ++i)
                    if (table_[i].owner == s) order.push_back(static_cast<int>(i));
            std::vector<int> cnt;
            rummy::PackStyle style;
            for (size_t k = 0; k < order.size(); ++k) {
                cnt.push_back(static_cast<int>(table_[static_cast<size_t>(order[k])].cards.size()));
                // A wider gap where the next player's melds begin.
                style.group.push_back(k > 0 && table_[static_cast<size_t>(order[k])].owner !=
                                                   table_[static_cast<size_t>(order[k - 1])].owner);
            }
            std::vector<rummy::Placed> at;
            const float scale = rummy::packMelds(cnt, {}, 264, 268, 1035 - 264, 500 - 268, at, 0.6f, 0.3f, 14, style);
            int lastOwner = -1;
            for (size_t k = 0; k < order.size(); ++k) {
                const Meld& m = table_[static_cast<size_t>(order[k])];
                Zone z = rummy::meldZone(kZMeld + order[k], m.cards, at[k], scale);
                z.target = true;
                // Each player's first meld is labelled, and so is the first
                // meld of a row that continues the same player's melds.
                if (m.owner != lastOwner || (k > 0 && at[k].y != at[k - 1].y)) z.label = seatName(m.owner);
                lastOwner = m.owner;
                // The meld changed last (not while a discard may be bought:
                // then only the discard is lit).
                if (order[k] == lastMeld_ && phase_ != kBuyPhase)
                    for (SceneCard& c : z.cards) c.fresh = true;
                sc.zones.push_back(z);
            }
        }

        const auto shown = seated ? shownHand(viewer) : std::vector<Card>{};
        const auto w = waitingOn();
        const bool mine = seated && !w.empty() && w[0] == viewer;
        // Cards are picked only to play them: greyed while drawing or buying.
        const bool picking = mine && phase_ == kPlayPhase;
        if (seated) sc.zones.push_back(handZone(shown, [picking](Card) { return picking; }, sel));
        const auto chosen = seated ? selectedCards(sel, kZoneHand, shown) : std::vector<Card>{};
        if (phase_ == kOver) {
            sc.prompt = resultText();
        } else if (!mine) {
            if (phase_ == kBuyPhase)
                sc.prompt = "Waiting for " + seatName(buyer_) + " to decide whether to " + r_.buy + " the " +
                            topDiscardName() + ".";
            else
                sc.prompt = "Waiting for " + seatName(turn_) + (phase_ == kDrawPhase ? " to draw." : " to play.");
        } else if (phase_ == kBuyPhase) {
            sc.prompt = seatName(turn_) + " draws from the stock. " + capital(r_.buy) + " the " +
                        topDiscardName() + "? (You also take " + numWord(r_.buyExtra) + " from the stock.)";
            sc.buttons.push_back({kBtnBuy, capital(r_.buy) + " it", true});
            sc.buttons.push_back({kBtnPass, "No thanks", true});
        } else if (phase_ == kDrawPhase) {
            sc.prompt = mayTake(viewer) ? "Draw: click the stock, or the discard pile to take its top card."
                                        : "Draw: click the stock.";
        } else {
            if (!isDown(viewer)) {
                const bool ok = chosen.empty() ? autoGoDown(viewer).has_value() : goDownFrom(viewer, chosen).has_value();
                // Why the buttons are greyed, and what to select.
                if (ok && chosen.empty())
                    sc.prompt = "You can go down: press Go down (or select the cards first), then discard.";
                else if (ok)
                    sc.prompt = "Press Go down to lay down the selected cards, then discard.";
                else if (chosen.empty())
                    sc.prompt = "You can't make the contract (" + contractText(dealNo_) +
                                ") yet: select one card, then Discard.";
                else if (chosen.size() == 1)
                    sc.prompt = "Press Discard, or select all the cards for the contract, then Go down.";
                else
                    sc.prompt = "Select the cards for the contract, then Go down (or one card to Discard).";
                sc.buttons.push_back({kBtnGoDown, "Go down", ok});
            } else {
                sc.prompt = "Add cards to melds (select one, click a meld)" +
                            std::string(r_.extraMelds ? ", meld more" : "") + ", then discard.";
                if (r_.extraMelds)
                    sc.buttons.push_back({kBtnMeld, "Meld", !chosen.empty() && meldFrom(viewer, chosen).has_value()});
            }
            sc.buttons.push_back({kBtnDiscard, "Discard", chosen.size() == 1 && isLegal({kDiscard, viewer, {chosen[0]}})});
        }
        if (mine) sc.buttons.push_back({kBtnView, std::string("Sort: ") + kViewNames[view_[static_cast<size_t>(viewer)]]});

        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        sc.sidebar.push_back("Deal " + std::to_string(dealNo_ + 1) + " of " + std::to_string(r_.deals.size()) + ": " +
                             std::to_string(c.deal) + " cards");
        sc.sidebar.push_back("Contract: " + contractText(dealNo_));
        // What a meld is (the first note, or the meld note for this
        // contract's kinds): all of them made the sidebar cover the
        // left-hand player. The rest are on the rules page.
        if (r_.meldNotes.size() == 3)
            sc.sidebar.push_back(r_.meldNotes[c.runs == 0 ? 0 : c.sets == 0 ? 1 : 2]);
        else if (!r_.notes.empty())
            sc.sidebar.push_back(r_.notes.front());
        if (seated)
            sc.sidebar.push_back("Your " + r_.buys + " used: " + std::to_string(buysUsed_[static_cast<size_t>(viewer)]) +
                                 " of " + std::to_string(r_.buyLimit));
        // The scores, best first; with more than six players the name plates
        // carry them, and the list would run into the left-hand seats.
        if (seats() <= 6) {
            sc.sidebar.push_back("");
            sc.sidebar.push_back("Penalty points (lowest wins):");
            for (int s : standings()) sc.sidebar.push_back(seatName(s) + ": " + std::to_string(score(s)));
        }
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult res;
        const auto w = waitingOn();
        if (w.empty() || w[0] != viewer) return res;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                res.act = true;
                res.action = a;
                sel.clear();
                return true;
            }
            return false;
        };
        const auto shown = shownHand(viewer);
        const auto chosen = selectedCards(sel, kZoneHand, shown);
        if (p.kind == Pick::ButtonPick) {
            switch (p.button) {
            case kBtnView:
                act({kView, viewer, {(view_[static_cast<size_t>(viewer)] + 1) % kViews}});
                sel.clear();
                break;
            case kBtnBuy: act({kBuy, viewer, {}}); break;
            case kBtnPass: act({kPass, viewer, {}}); break;
            case kBtnGoDown: {
                const auto a = chosen.empty() ? autoGoDown(viewer) : goDownFrom(viewer, chosen);
                if (a) act(*a);
                break;
            }
            case kBtnMeld:
                if (auto a = meldFrom(viewer, chosen)) act(*a);
                break;
            case kBtnDiscard:
                if (chosen.size() == 1) act({kDiscard, viewer, {chosen[0]}});
                break;
            default: break;
            }
            return res;
        }
        if (p.zone == kZoneHand && p.kind == Pick::CardPick && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kPlayPhase) toggle(sel, p, shown.size());
            return res;
        }
        if (p.zone == kZStock) {
            if (phase_ == kDrawPhase) act({kDraw, viewer, {}});
            return res;
        }
        if (p.zone == kZDiscard) {
            if (phase_ == kDrawPhase) act({kTake, viewer, {}});
            else if (phase_ == kBuyPhase) act({kBuy, viewer, {}});
            else if (chosen.size() == 1) act({kDiscard, viewer, {chosen[0]}});
            return res;
        }
        if (p.zone >= kZMeld && p.zone < kZMeld + static_cast<int>(table_.size()) && phase_ == kPlayPhase &&
            chosen.size() == 1) {
            const int m = p.zone - kZMeld;
            const Card c = chosen[0];
            if (act({kSwap, viewer, {m, c}})) return res;
            for (int place : placesFor(m, c))
                if (act({kLayoff, viewer, {m, c, place}})) return res;
        }
        return res;
    }

protected:
    void doApply(const Action& a) override {
        auto& hand = hands_[static_cast<size_t>(a.seat)];
        auto& known = known_[static_cast<size_t>(a.seat)];
        switch (a.type) {
        case kView: view_[static_cast<size_t>(a.seat)] = a.args[0]; return;
        case kTake: {
            const Card c = discard_.back();
            discard_.pop_back();
            hand.push_back(c);
            known.push_back(c);
            say(seatName(a.seat) + " takes the " + cardName(c) + ".");
            phase_ = kPlayPhase;
            return;
        }
        case kDraw: {
            const int first = nextBuyer(turn_);
            if (first >= 0) {
                phase_ = kBuyPhase;
                buyer_ = first;
                return;
            }
            turnDraws();
            return;
        }
        case kPass: {
            const int nb = nextBuyer(buyer_);
            if (nb >= 0) {
                buyer_ = nb;
                return;
            }
            turnDraws();
            return;
        }
        case kBuy: {
            const Card c = discard_.back();
            discard_.pop_back();
            hand.push_back(c);
            known.push_back(c);
            ++buysUsed_[static_cast<size_t>(a.seat)];
            say(seatName(a.seat) + " " + (r_.buy == "buy" ? "buys" : r_.buy + "s") + " the " + cardName(c) +
                " and takes " + numWord(r_.buyExtra) + (r_.buyExtra == 1 ? " card" : " cards") + " from the stock.");
            const int deal = dealSerial_;
            for (int i = 0; i < r_.buyExtra; ++i) {
                if (!drawOne(a.seat, true)) return;
                if (deal != dealSerial_) return;
            }
            turnDraws();
            return;
        }
        case kGoDown: {
            std::vector<Meld> ms;
            parseDown(a.args, ms);
            std::string what;
            for (Meld& m : ms) {
                validMeld(r_, m, true);
                m.owner = a.seat;
                removeCards(hand, m.cards);
                for (Card c : m.cards) removeCards(known, {c});
                table_.push_back(m);
                what += (what.empty() ? "" : "; ") + meldText(m);
            }
            down_[static_cast<size_t>(a.seat)] = true;
            downThisTurn_ = true;
            lastMeld_ = static_cast<int>(table_.size()) - 1;
            say(seatName(a.seat) + " goes down: " + what + ".");
            if (hand.empty()) goesOut(a.seat);
            return;
        }
        case kMeld: {
            size_t at = 0;
            Meld m;
            parseMeld(a.args, at, m);
            validMeld(r_, m, true);
            m.owner = a.seat;
            removeCards(hand, m.cards);
            for (Card c : m.cards) removeCards(known, {c});
            table_.push_back(m);
            lastMeld_ = static_cast<int>(table_.size()) - 1;
            say(seatName(a.seat) + " melds " + meldText(m) + ".");
            if (hand.empty()) goesOut(a.seat);
            return;
        }
        case kLayoff: {
            const int mi = a.args[0];
            const Card c = a.args[1];
            Meld& m = table_[static_cast<size_t>(mi)];
            removeCards(hand, {c});
            removeCards(known, {c});
            if (!m.run || a.args[2] > m.hi()) {
                m.cards.push_back(c);
            } else {
                m.cards.insert(m.cards.begin(), c);
                --m.start;
            }
            lastMeld_ = mi;
            say(seatName(a.seat) + " adds " +
                (isJoker(c) ? (m.run ? "a joker (as the " + rummy::placeName(a.args[2]) + ")" : std::string("a joker"))
                            : "the " + cardName(c)) +
                " to " + whose(a.seat, m.owner) + " " + (m.run ? r_.run : r_.set) + ".");
            if (hand.empty()) goesOut(a.seat);
            return;
        }
        case kSwap: {
            const int mi = a.args[0];
            const Card c = a.args[1];
            Meld& m = table_[static_cast<size_t>(mi)];
            const int i = jokerAt(m, c);
            removeCards(hand, {c});
            removeCards(known, {c});
            m.cards[static_cast<size_t>(i)] = c;
            if (m.hi() < 14) {
                m.cards.push_back(kJoker);
            } else {
                m.cards.insert(m.cards.begin(), kJoker);
                --m.start;
            }
            lastMeld_ = mi;
            say(seatName(a.seat) + " puts the " + cardName(c) + " in place of a joker, which moves to the end of " +
                whose(a.seat, m.owner) + " " + r_.run + ".");
            if (hand.empty()) goesOut(a.seat);
            return;
        }
        case kDiscard: {
            const Card c = a.args[0];
            removeCards(hand, {c});
            removeCards(known, {c});
            discard_.push_back(c);
            topBy_ = a.seat;
            say(seatName(a.seat) + " discards the " + cardName(c) + ".");
            if (hand.empty()) {
                goesOut(a.seat);
                return;
            }
            turn_ = (turn_ + 1) % seats();
            phase_ = kDrawPhase;
            downThisTurn_ = false;
            return;
        }
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (int s = 0; s < seats(); ++s) {
            if (s == seat) continue;
            std::vector<Card> known = known_[static_cast<size_t>(s)];
            for (Card& c : hands_[static_cast<size_t>(s)]) {
                auto it = std::find(known.begin(), known.end(), c);
                if (it != known.end()) known.erase(it);
                else slots.push_back(&c);
            }
        }
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    void copyFrom(const ContractMatch& o) {
        constexpr size_t kLogTail = 60; // more than the log panel shows
        log_.assign(o.log_.size() > kLogTail ? o.log_.end() - kLogTail : o.log_.begin(), o.log_.end());
        rng_ = o.rng_;
        pauseId_ = o.pauseId_;
        pauseText_ = o.pauseText_;
        r_ = o.r_;
        hands_ = o.hands_;
        known_ = o.known_;
        stock_ = o.stock_;
        discard_ = o.discard_;
        table_ = o.table_;
        scores_ = o.scores_;
        view_ = o.view_;
        buysUsed_ = o.buysUsed_;
        down_ = o.down_;
        phase_ = o.phase_;
        dealNo_ = o.dealNo_;
        dealer_ = o.dealer_;
        turn_ = o.turn_;
        buyer_ = o.buyer_;
        topBy_ = o.topBy_;
        refillsUsed_ = o.refillsUsed_;
        lastMeld_ = o.lastMeld_;
        dealSerial_ = o.dealSerial_;
        voided_ = o.voided_;
        downThisTurn_ = o.downThisTurn_;
        autoCache_ = o.autoCache_;
        selCache_ = o.selCache_;
        meldCache_ = o.meldCache_;
    }

    // ---- State (every member is copied in copyFrom) ----------------------------
    Rules r_;
    std::vector<std::vector<Card>> hands_, known_;
    std::vector<Card> stock_, discard_;
    std::vector<Meld> table_;
    std::vector<int> scores_, view_, buysUsed_;
    std::vector<bool> down_;
    Phase phase_ = kDrawPhase;
    int dealNo_ = 0, dealer_ = 0, turn_ = 0, buyer_ = -1, topBy_ = -1;
    int refillsUsed_ = 0, lastMeld_ = -1, dealSerial_ = 0;
    bool voided_ = false, downThisTurn_ = false;

    // Caches for the solver (pure results; keyed by what they depend on).
    struct DownCache {
        int seat = -1, serial = -1;
        std::vector<Card> hand, chosen;
        std::optional<Action> result;
    };
    mutable DownCache autoCache_, selCache_, meldCache_;

    // ---- Helpers ------------------------------------------------------------------

    // "Esme's", or "their own" when the player adds to their own meld.
    std::string whose(int actor, int owner) const { return actor == owner ? "their own" : seatName(owner) + "'s"; }

    static std::string capital(std::string s) {
        if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
        return s;
    }
    std::string setDef() const {
        return std::to_string(r_.setMin) + " or more of a rank";
    }
    std::string runDef() const {
        return std::to_string(r_.runMin) + " or more in a row in one suit";
    }
    std::string contractText(int d) const {
        const Contract& c = r_.deals[static_cast<size_t>(d)];
        std::string s;
        auto part = [&](int k, const std::string& one, const std::string& many) {
            if (k <= 0) return;
            if (!s.empty()) s += " and ";
            s += numWord(k) + " " + (k == 1 ? one : many);
        };
        // The order the source gives: the more numerous kind first.
        if (c.runs > c.sets) {
            part(c.runs, r_.run, r_.runs);
            part(c.sets, r_.set, r_.sets);
        } else {
            part(c.sets, r_.set, r_.sets);
            part(c.runs, r_.run, r_.runs);
        }
        return s;
    }
    bool lastDeal() const { return dealNo_ + 1 == static_cast<int>(r_.deals.size()); }
    int buysLeft(int s) const { return r_.buyLimit - buysUsed_[static_cast<size_t>(s)]; }

    bool mayTake(int s) const { return !discard_.empty() && (r_.takeAfterDown || !isDown(s)); }

    bool mayBuy(int s) const {
        return s != turn_ && s != topBy_ && buysLeft(s) > 0 && (r_.buyAfterDown || !isDown(s));
    }
    // The next seat after `from` (in turn order from the player drawing) that may buy, or -1.
    int nextBuyer(int from) const {
        if (discard_.empty()) return -1;
        const int n = seats();
        for (int s = (from + 1) % n; s != turn_; s = (s + 1) % n)
            if (mayBuy(s)) return s;
        return -1;
    }

    std::vector<const Meld*> ownMelds(int s) const {
        std::vector<const Meld*> v;
        for (const Meld& m : table_)
            if (m.owner == s) v.push_back(&m);
        return v;
    }

    bool parseDown(const std::vector<int>& args, std::vector<Meld>& ms) const {
        if (args.empty()) return false;
        const int k = args[0];
        if (k < 1 || k > 8) return false;
        size_t at = 1;
        for (int i = 0; i < k; ++i) {
            Meld m;
            if (!parseMeld(args, at, m)) return false;
            ms.push_back(m);
        }
        return at == args.size();
    }

    bool goDownOk(int seat, std::vector<Meld>& ms) const {
        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        int sets = 0, runs = 0;
        std::vector<Card> all;
        for (Meld& m : ms) {
            if (!validMeld(r_, m, true)) return false;
            (m.run ? runs : sets)++;
            all.insert(all.end(), m.cards.begin(), m.cards.end());
        }
        if (sets != c.sets || runs != c.runs) return false;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (!hasAll(hand, all)) return false;
        if (lastDeal() && r_.lastAllOut && all.size() != hand.size()) return false;
        return ownOk(r_, {}, ms);
    }

    // The places a card could go on a meld (a set: its rank; a run: a new end).
    std::vector<int> placesFor(int mi, Card c) const {
        std::vector<int> v;
        if (mi < 0 || mi >= static_cast<int>(table_.size())) return v;
        const Meld& m = table_[static_cast<size_t>(mi)];
        if (!m.run) {
            v.push_back(m.start);
            return v;
        }
        if (r_.highEndFirst) {
            v.push_back(m.hi() < 14 ? m.hi() + 1 : m.lo() - 1);
        } else {
            v.push_back(m.hi() + 1);
            v.push_back(m.lo() - 1);
        }
        (void)c;
        return v;
    }

    bool layoffOk(int seat, int mi, Card c, int place) const {
        if (mi < 0 || mi >= static_cast<int>(table_.size())) return false;
        if (!hasCard(hands_[static_cast<size_t>(seat)], c)) return false;
        const Meld& m = table_[static_cast<size_t>(mi)];
        const auto ok = placesFor(mi, c);
        if (std::find(ok.begin(), ok.end(), place) == ok.end()) return false;
        Meld t = m;
        if (!m.run) {
            t.cards.push_back(c);
        } else if (place == m.hi() + 1) {
            t.cards.push_back(c);
        } else if (place == m.lo() - 1) {
            t.cards.insert(t.cards.begin(), c);
            --t.start;
        } else {
            return false;
        }
        return validMeld(r_, t, false);
    }

    // The index of the joker in run m standing for card c, or -1.
    int jokerAt(const Meld& m, Card c) const {
        if (!m.run || isJoker(c) || c < 0 || c >= 52 || suitOf(c) != m.suit) return -1;
        for (size_t i = 0; i < m.cards.size(); ++i)
            if (isJoker(m.cards[i]) && fitsPlace(c, m.start + static_cast<int>(i))) return static_cast<int>(i);
        return -1;
    }

    bool swapOk(int seat, int mi, Card c) const {
        if (mi < 0 || mi >= static_cast<int>(table_.size())) return false;
        if (!hasCard(hands_[static_cast<size_t>(seat)], c)) return false;
        const Meld& m = table_[static_cast<size_t>(mi)];
        const int i = jokerAt(m, c);
        if (i < 0) return false;
        Meld t = m;
        t.cards[static_cast<size_t>(i)] = c;
        if (t.hi() < 14) {
            if (isJoker(t.cards.back())) return false;
            t.cards.push_back(kJoker);
        } else {
            if (t.lo() <= minPlace(r_) || isJoker(t.cards.front())) return false;
            t.cards.insert(t.cards.begin(), kJoker);
            --t.start;
        }
        return validMeld(r_, t, false);
    }

    static Action downAction(int seat, const std::vector<Meld>& ms) {
        Action a{kGoDown, seat, {static_cast<int>(ms.size())}};
        for (const Meld& m : ms) addMeld(a.args, m.run, m.start, m.cards);
        return a;
    }

    // Going down with the best melds the hand allows (cached).
    std::optional<Action> autoGoDown(int seat) const {
        if (phase_ != kPlayPhase || isDown(seat)) return std::nullopt;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (autoCache_.seat == seat && autoCache_.serial == dealSerial_ && autoCache_.hand == hand)
            return autoCache_.result;
        autoCache_.seat = seat;
        autoCache_.serial = dealSerial_;
        autoCache_.hand = hand;
        autoCache_.result.reset();
        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        const bool all = lastDeal() && r_.lastAllOut;
        // Cheap check first: far from the contract, no search.
        if (Distance(r_, hand, c.sets, c.runs).value() <= 0 || all) {
            Solver sv(r_, hand, c.sets, c.runs, !all, {}, 40000);
            if (auto ms = sv.solve()) {
                Action a = downAction(seat, *ms);
                if (isLegal(a)) autoCache_.result = a;
            }
        }
        return autoCache_.result;
    }

    // Going down with exactly the chosen cards (cached).
    std::optional<Action> goDownFrom(int seat, const std::vector<Card>& chosen) const {
        if (phase_ != kPlayPhase || isDown(seat)) return std::nullopt;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (selCache_.seat == seat && selCache_.serial == dealSerial_ && selCache_.hand == hand &&
            selCache_.chosen == chosen)
            return selCache_.result;
        selCache_.seat = seat;
        selCache_.serial = dealSerial_;
        selCache_.hand = hand;
        selCache_.chosen = chosen;
        selCache_.result.reset();
        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        const int need = c.sets * r_.setMin + c.runs * r_.runMin;
        if (static_cast<int>(chosen.size()) >= need && Distance(r_, chosen, c.sets, c.runs).value() == 0) {
            Solver sv(r_, chosen, c.sets, c.runs, false, {}, 40000);
            if (auto ms = sv.solve()) {
                Action a = downAction(seat, *ms);
                if (isLegal(a)) selCache_.result = a;
            }
        }
        return selCache_.result;
    }

    // One more meld from exactly the chosen cards (once down).
    std::optional<Action> meldFrom(int seat, const std::vector<Card>& chosen) const {
        if (phase_ != kPlayPhase || !isDown(seat) || !r_.extraMelds || static_cast<int>(chosen.size()) < r_.setMin)
            return std::nullopt;
        const auto& hand = hands_[static_cast<size_t>(seat)];
        if (meldCache_.seat == seat && meldCache_.serial == dealSerial_ && meldCache_.hand == hand &&
            meldCache_.chosen == chosen)
            return meldCache_.result;
        meldCache_.seat = seat;
        meldCache_.serial = dealSerial_;
        meldCache_.hand = hand;
        meldCache_.chosen = chosen;
        meldCache_.result.reset();
        const auto own = ownMelds(seat);
        for (int kind = 0; kind < 2 && !meldCache_.result; ++kind) {
            if (Distance(r_, chosen, kind == 0 ? 1 : 0, kind == 1 ? 1 : 0).value() > 0) continue;
            Solver sv(r_, chosen, kind == 0 ? 1 : 0, kind == 1 ? 1 : 0, false, own, 4000);
            if (auto ms = sv.solve()) {
                Action a{kMeld, seat, {}};
                addMeld(a.args, (*ms)[0].run, (*ms)[0].start, (*ms)[0].cards);
                if (isLegal(a)) meldCache_.result = a;
            }
        }
        return meldCache_.result;
    }

    // Ways to get rid of cards once down: swaps, then lay-offs (the costliest
    // cards first), then new melds.
    std::vector<Action> shedActions(int seat) const {
        std::vector<Action> v;
        if (phase_ != kPlayPhase || !isDown(seat)) return v;
        std::vector<Card> hand = hands_[static_cast<size_t>(seat)];
        std::stable_sort(hand.begin(), hand.end(), [&](Card a, Card b) { return value(a) > value(b); });
        std::vector<Card> tried;
        if (r_.jokerSwap)
            for (Card c : hand) {
                if (hasCard(tried, c)) continue;
                tried.push_back(c);
                for (int m = 0; m < static_cast<int>(table_.size()); ++m)
                    if (swapOk(seat, m, c)) v.push_back({kSwap, seat, {m, c}});
            }
        tried.clear();
        for (Card c : hand) {
            if (hasCard(tried, c)) continue;
            tried.push_back(c);
            for (int m = 0; m < static_cast<int>(table_.size()); ++m)
                for (int place : placesFor(m, c))
                    if (layoffOk(seat, m, c, place)) v.push_back({kLayoff, seat, {m, c, place}});
        }
        if (r_.extraMelds && static_cast<int>(hand.size()) >= r_.setMin) {
            const auto own = ownMelds(seat);
            for (int kind = 0; kind < 2; ++kind) {
                Solver sv(r_, hand, kind == 0 ? 1 : 0, kind == 1 ? 1 : 0, true, own, 6000);
                if (auto ms = sv.solve()) {
                    Action a{kMeld, seat, {}};
                    addMeld(a.args, (*ms)[0].run, (*ms)[0].start, (*ms)[0].cards);
                    if (isLegal(a)) v.push_back(a);
                }
            }
        }
        return v;
    }

    int value(Card c) const { return r_.value ? r_.value(c) : 0; }

    std::vector<Card> shownHand(int s) const {
        const auto& h = hands_[static_cast<size_t>(s)];
        if (view_[static_cast<size_t>(s)] == 1) return rummy::sortedByRank(h, true);
        return sortedHand(h, kAce);
    }

    // ---- Dealing and the stock ----------------------------------------------------

    void startDeal(const TestDeal* test, bool redeal) {
        const int n = seats();
        ++dealSerial_;
        hands_.assign(static_cast<size_t>(n), {});
        known_.assign(static_cast<size_t>(n), {});
        buysUsed_.assign(static_cast<size_t>(n), 0);
        down_.assign(static_cast<size_t>(n), false);
        table_.clear();
        lastMeld_ = -1;
        refillsUsed_ = 0;
        topBy_ = -1;
        downThisTurn_ = false;
        if (!redeal) voided_ = false;
        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        if (test) {
            for (size_t s = 0; s < test->hands.size() && s < hands_.size(); ++s) hands_[s] = test->hands[s];
            discard_ = test->discard;
            stock_ = test->stock;
        } else {
            std::vector<Card> deck = makeDeck(r_.packs, r_.jokers);
            rng_.shuffle(deck);
            size_t k = 0;
            for (int i = 0; i < c.deal; ++i)
                for (int j = 1; j <= n; ++j) hands_[static_cast<size_t>((dealer_ + j) % n)].push_back(deck[k++]);
            discard_ = {deck[k++]};
            stock_.assign(deck.begin() + static_cast<long>(k), deck.end());
        }
        phase_ = kDrawPhase;
        turn_ = (dealer_ + 1) % n;
        say("Deal " + std::to_string(dealNo_ + 1) + ": " + seatName(dealer_) + " deals " + std::to_string(c.deal) +
            " cards each. The contract is " + contractText(dealNo_) + ".");
    }

    // One card from the stock to a seat (rebuilding the stock from the
    // discards if it is empty). False if the stock has run out for good: the
    // deal has then ended (or been voided).
    bool drawOne(int seat, bool quiet) {
        if (stock_.empty()) {
            if (refillsUsed_ < r_.refills && discard_.size() >= 2) {
                stock_.assign(discard_.begin(), discard_.end() - 1);
                discard_.erase(discard_.begin(), discard_.end() - 1);
                rng_.shuffle(stock_);
                ++refillsUsed_;
                say("The stock is empty: the discards are shuffled to make a new one.");
            } else {
                stockOut();
                return false;
            }
        }
        const Card c = stock_.back();
        stock_.pop_back();
        hands_[static_cast<size_t>(seat)].push_back(c);
        // Only the player sees which card (after "Esme draws from the stock.").
        say((quiet ? "Also taken: the " : "Drawn: the ") + cardName(c) + ".", seat);
        return true;
    }

    // The player whose turn it is draws from the stock (after any buying).
    void turnDraws() {
        const int deal = dealSerial_;
        say(seatName(turn_) + " draws from the stock.");
        if (!drawOne(turn_, false)) return;
        if (deal != dealSerial_) return;
        phase_ = kPlayPhase;
        buyer_ = -1;
    }

    void stockOut() {
        if (r_.voidRedeal && !voided_) {
            voided_ = true;
            say("The stock has run out again: this deal is void and is dealt again.");
            pause("The stock ran out: deal " + std::to_string(dealNo_ + 1) + " is void and is dealt again by " +
                  seatName(dealer_) + ".");
            startDeal(nullptr, true);
            return;
        }
        say("The stock has run out: the deal ends.");
        endDeal(-1);
    }

    void goesOut(int seat) {
        say(seatName(seat) + " goes out!");
        endDeal(seat);
    }

    void endDeal(int out) {
        const int n = seats();
        const bool bent = r_.bendDouble && out >= 0 && downThisTurn_;
        std::ostringstream sum;
        sum << "End of deal " << dealNo_ + 1 << " (" << contractText(dealNo_) << "): "
            << (out >= 0 ? seatName(out) + " went out." : std::string("the stock ran out.")) << "\n";
        if (bent) sum << seatName(out) << " went down and out in one turn: penalties are doubled.\n";
        sum << "Cards left in hand are penalty points.\n\n";
        for (int s = 0; s < n; ++s) {
            const auto& hand = hands_[static_cast<size_t>(s)];
            int pts = 0;
            for (Card c : hand) pts += value(c);
            if (bent) pts *= 2;
            scores_[static_cast<size_t>(s)] += pts;
            sum << seatName(s) << ": "
                << (s == out ? std::string("went out") : countOf(static_cast<long long>(hand.size()), "card") + " left")
                << ", +" << pts << "  (total " << score(s) << ")\n";
        }
        say("Deal " + std::to_string(dealNo_ + 1) + " is over.");
        if (dealNo_ + 1 >= static_cast<int>(r_.deals.size())) {
            phase_ = kOver;
            sum << "\n" << resultText();
            say(resultText());
            pause(sum.str());
            return;
        }
        pause(sum.str());
        ++dealNo_;
        dealer_ = (dealer_ + 1) % n;
        startDeal(nullptr, false);
    }

    // ---- Computer players -----------------------------------------------------------

    int dist(const std::vector<Card>& hand) const {
        const Contract& c = r_.deals[static_cast<size_t>(dealNo_)];
        return Distance(r_, hand, c.sets, c.runs).value();
    }

    // Someone has gone down and is close to going out.
    bool danger(int seat) const {
        for (int s = 0; s < seats(); ++s)
            if (s != seat && isDown(s) && handSize(s) <= 4) return true;
        return false;
    }

    bool fitsTable(Card c) const {
        for (int m = 0; m < static_cast<int>(table_.size()); ++m)
            for (int place : placesFor(m, c)) {
                const Meld& t = table_[static_cast<size_t>(m)];
                Meld x = t;
                if (!t.run || place > t.hi()) x.cards.push_back(c);
                else x.cards.insert(x.cards.begin(), c), --x.start;
                if (validMeld(r_, x, false)) return true;
            }
        return false;
    }

    bool aiTakes(int seat, int level, tabletop::Rng& rng) const {
        if (!mayTake(seat)) return false;
        const Card d = discard_.back();
        auto hand = hands_[static_cast<size_t>(seat)];
        if (isDown(seat)) return fitsTable(d);
        if (isJoker(d)) return true;
        const int before = dist(hand);
        hand.push_back(d);
        const int after = dist(hand);
        if (after >= before) return false;
        return level >= 2 || rng.below(2) == 0;
    }

    bool aiBuys(int seat, int level, tabletop::Rng& rng) const {
        const Card d = discard_.back();
        if (isDown(seat)) return false;
        auto hand = hands_[static_cast<size_t>(seat)];
        const int before = dist(hand);
        hand.push_back(d);
        const int after = dist(hand);
        if (after >= before && !isJoker(d)) return false;
        if (level <= 1) return rng.below(3) == 0;
        if (level == 2) return buysLeft(seat) > 1 || after == 0;
        // Expert: every card that brings the contract closer is worth its
        // penalty card (tried against holding back: holding back loses).
        return true;
    }

    // How many of the hand's other cards this card works with.
    static int connections(const std::vector<Card>& hand, Card c) {
        if (isJoker(c)) return 5;
        int k = 0;
        bool self = false;
        for (Card o : hand) {
            if (isJoker(o)) continue;
            if (o == c && !self) {
                self = true;
                continue;
            }
            if (rankOf(o) == rankOf(c)) k += 2;
            else if (suitOf(o) == suitOf(c) && std::abs(rankOf(o) - rankOf(c)) <= 2) k += 1;
        }
        return k;
    }

    // Copies of each card not yet seen by `seat` (its hand, the table, the
    // discards and the cards others are known to hold).
    std::vector<int> unseen(int seat) const {
        std::vector<int> u(52, r_.packs);
        auto see = [&](Card c) {
            if (c >= 0 && c < 52 && u[static_cast<size_t>(c)] > 0) --u[static_cast<size_t>(c)];
        };
        for (Card c : hands_[static_cast<size_t>(seat)]) see(c);
        for (const Meld& m : table_)
            for (Card c : m.cards) see(c);
        for (Card c : discard_) see(c);
        for (int s = 0; s < seats(); ++s)
            if (s != seat)
                for (Card c : known_[static_cast<size_t>(s)]) see(c);
        return u;
    }

    // Look-ahead: how many unseen cards would bring `rest` closer to the contract.
    int outs(const std::vector<Card>& rest, int base, const std::vector<int>& u) const {
        std::vector<bool> tryIt(52, false);
        for (Card x : rest) {
            if (isJoker(x) || x < 0 || x >= 52) continue;
            for (int s = 0; s < 4; ++s) tryIt[static_cast<size_t>(makeCard(s, rankOf(x)))] = true;
            for (int d = -3; d <= 3; ++d) {
                const int rk = rankOf(x) + d;
                if (rk >= 2 && rk <= 14) tryIt[static_cast<size_t>(makeCard(suitOf(x), rk))] = true;
            }
            if (rankOf(x) <= 4) tryIt[static_cast<size_t>(makeCard(suitOf(x), kAce))] = true;
        }
        int k = 0;
        std::vector<Card> h = rest;
        h.push_back(kNoCard);
        for (Card c = 0; c < 52; ++c) {
            if (!tryIt[static_cast<size_t>(c)] || u[static_cast<size_t>(c)] == 0) continue;
            h.back() = c;
            if (dist(h) < base) k += u[static_cast<size_t>(c)];
        }
        return k;
    }

    Card aiDiscard(int seat, int level, tabletop::Rng& rng) const {
        const auto& hand = hands_[static_cast<size_t>(seat)];
        std::vector<Card> cands;
        for (Card c : hand)
            if (isLegal({kDiscard, seat, {c}}) && !hasCard(cands, c)) cands.push_back(c);
        if (cands.empty()) return hand.front();
        std::vector<Card> nonJokers;
        for (Card c : cands)
            if (!isJoker(c)) nonJokers.push_back(c);
        if (!nonJokers.empty()) cands = nonJokers;
        if (level <= 1 && rng.below(3) == 0) return cands[static_cast<size_t>(rng.below(static_cast<int>(cands.size())))];
        const bool down = isDown(seat);
        const bool fear = level >= 3 && danger(seat);
        const int next = (seat + 1) % seats();
        std::vector<int> d(cands.size(), 0);
        int minD = 1 << 20;
        if (!down)
            for (size_t i = 0; i < cands.size(); ++i) {
                std::vector<Card> rest = hand;
                removeCards(rest, {cands[i]});
                d[i] = dist(rest);
                minD = std::min(minD, d[i]);
            }
        const std::vector<int> u = level >= 3 && !down ? unseen(seat) : std::vector<int>{};
        Card best = cands[0];
        long long bestScore = 1LL << 40;
        for (size_t i = 0; i < cands.size(); ++i) {
            const Card c = cands[i];
            // Expert, far from the contract while someone is about to go out:
            // cutting the penalty matters more than the contract now.
            long long sc = (fear && minD >= 2 ? 12LL : 1000LL) * d[i];
            // Throw costly cards, more so when someone may go out soon.
            sc -= value(c) * (fear ? 6 : 2);
            if (level >= 3) {
                if (!down && d[i] == minD && minD > 0) {
                    std::vector<Card> rest = hand;
                    removeCards(rest, {c});
                    sc -= 6LL * outs(rest, d[i], u);
                } else if (r_.extraMelds) {
                    sc += 12L * connections(hand, c);
                }
                // Don't feed the next player what they collect, nor a card for the table.
                for (Card k : known_[static_cast<size_t>(next)])
                    if (!isJoker(k) && !isJoker(c) &&
                        (rankOf(k) == rankOf(c) || (suitOf(k) == suitOf(c) && std::abs(rankOf(k) - rankOf(c)) <= 1)))
                        sc += 25;
                if (r_.takeAfterDown && fitsTable(c)) sc += 30;
            } else if (level == 2 && !down) {
                sc += 4L * connections(hand, c);
            }
            if (sc < bestScore) bestScore = sc, best = c;
        }
        return best;
    }
};

} // namespace

void addMeld(std::vector<int>& args, bool run, int start, const std::vector<Card>& cards) {
    args.push_back(run ? 1 : 0);
    args.push_back(start);
    args.push_back(static_cast<int>(cards.size()));
    args.insert(args.end(), cards.begin(), cards.end());
}

std::unique_ptr<Match> makeMatch(const Setup& s, const Rules& r, const TestDeal* test) {
    return std::make_unique<ContractMatch>(s, r, test);
}

int testScore(const Match& m, int seat) {
    const auto* g = dynamic_cast<const ContractMatch*>(&m);
    return g ? g->score(seat) : 0;
}
bool testDown(const Match& m, int seat) {
    const auto* g = dynamic_cast<const ContractMatch*>(&m);
    return g && g->isDown(seat);
}
int testDeal(const Match& m) {
    const auto* g = dynamic_cast<const ContractMatch*>(&m);
    return g ? g->dealIndex() : 0;
}
int testHandSize(const Match& m, int seat) {
    const auto* g = dynamic_cast<const ContractMatch*>(&m);
    return g ? g->handSize(seat) : 0;
}
std::vector<Card> testMeld(const Match& m, int meld) {
    const auto* g = dynamic_cast<const ContractMatch*>(&m);
    return g ? g->meldCards(meld) : std::vector<Card>{};
}

} // namespace ct::contract
