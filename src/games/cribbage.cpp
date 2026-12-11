// Cribbage (docs/rules/cribbage.md): the six-card game for two, or the
// five-card-deal game for three. Discard to the crib, cut the starter, peg
// in the play, count in the show; first round the board to 121 wins.
#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>
#include <sstream>

#include "cards/table.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

// ---- Scoring (shared by the play, the show and the computer players) --------

int cardValue(Card c) { return std::min(lowRank(c), 10); }

struct Item {
    int points;
    std::string text;
};

// A rank alone, for the cards of a fifteen ("A+6+8"): the suit doesn't matter.
std::string rankShort(Card c) {
    const int r = rankOf(c);
    return r == kAce ? "A" : r == kJack ? "J" : r == kQueen ? "Q" : r == kKing ? "K" : std::to_string(r);
}

std::string cardList(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) {
        if (i) s += i + 1 == cs.size() ? " and " : ", ";
        s += "the " + cardName(cs[i]);
    }
    return s;
}

// Points for the card just played (the last of seq), with the count after it.
int pegPoints(const Card* seq, int n, int count, std::vector<Item>* out) {
    int total = 0;
    auto add = [&](int p, const char* t) {
        total += p;
        if (out) out->push_back({p, t});
    };
    if (n <= 0) return 0;
    if (count == 15) add(2, "fifteen");
    if (count == 31) add(2, "thirty-one");
    int k = 1;
    while (k < n && lowRank(seq[n - 1 - k]) == lowRank(seq[n - 1])) ++k;
    if (k == 2) add(2, "a pair");
    else if (k == 3) add(6, "a pair royal");
    else if (k >= 4) add(12, "a double pair royal");
    for (int len = n; len >= 3; --len) {
        unsigned mask = 0;
        int lo = 99, hi = 0;
        bool ok = true;
        for (int i = n - len; i < n && ok; ++i) {
            const int r = lowRank(seq[i]);
            if (mask >> r & 1u) ok = false;
            mask |= 1u << r;
            lo = std::min(lo, r);
            hi = std::max(hi, r);
        }
        if (ok && hi - lo == len - 1) {
            total += len;
            if (out) out->push_back({len, "a run of " + std::to_string(len)});
            break;
        }
    }
    return total;
}

std::string plural(int rank) {
    const std::string r = rankName(rank == 1 ? kAce : rank);
    return r == "6" ? "6s" : r + "s";
}

// A hand (or the crib) with the starter (kNoCard: none, for a computer
// player's first look).
int showPoints(const std::vector<Card>& hand, Card starter, bool isCrib, std::vector<Item>* out) {
    std::vector<Card> cs = hand;
    if (starter != kNoCard) cs.push_back(starter);
    const int m = static_cast<int>(cs.size());
    int total = 0;
    // Fifteens: every combination adding up to 15.
    int fifteens = 0;
    std::string combos;
    for (int mask = 1; mask < (1 << m); ++mask) {
        int sum = 0;
        for (int i = 0; i < m; ++i)
            if (mask >> i & 1) sum += cardValue(cs[static_cast<size_t>(i)]);
        if (sum != 15) continue;
        ++fifteens;
        if (out) {
            std::string c;
            for (int i = 0; i < m; ++i)
                if (mask >> i & 1) c += (c.empty() ? "" : "+") + rankShort(cs[static_cast<size_t>(i)]);
            combos += (combos.empty() ? "" : ", ") + c;
        }
    }
    if (fifteens) {
        total += 2 * fifteens;
        if (out)
            out->push_back({2 * fifteens, (fifteens == 1 ? std::string("a fifteen") : std::to_string(fifteens) + " fifteens") +
                                              " (" + combos + ")"});
    }
    // Pairs, and runs (each different run counted: a double run of 3 is 8).
    std::array<int, 14> cnt{};
    for (Card c : cs) ++cnt[static_cast<size_t>(lowRank(c))];
    for (int r = 1; r <= 13; ++r) {
        const int c = cnt[static_cast<size_t>(r)];
        if (c < 2) continue;
        const int p = c * (c - 1);
        total += p;
        if (out)
            out->push_back({p, std::string(c == 2 ? "a pair" : c == 3 ? "a pair royal" : "a double pair royal") + " of " +
                                   plural(r)});
    }
    for (int r = 1; r <= 13;) {
        if (!cnt[static_cast<size_t>(r)]) {
            ++r;
            continue;
        }
        const int s = r;
        int mult = 1;
        while (r <= 13 && cnt[static_cast<size_t>(r)]) mult *= cnt[static_cast<size_t>(r++)];
        const int len = r - s;
        if (len < 3) continue;
        total += len * mult;
        if (out) {
            const char* kind = mult == 1 ? "a run" : mult == 2 ? "a double run" : mult == 3 ? "a triple run" : "a double double run";
            out->push_back({len * mult, std::string(kind) + " of " + std::to_string(len)});
        }
    }
    // A flush: four in the hand (five with the starter); the crib only with five.
    if (hand.size() >= 4) {
        bool same = true;
        for (Card c : hand) same = same && suitOf(c) == suitOf(hand[0]);
        if (same) {
            const bool five = starter != kNoCard && suitOf(starter) == suitOf(hand[0]);
            if (five || !isCrib) {
                const int p = static_cast<int>(hand.size()) + (five ? 1 : 0);
                total += p;
                if (out) out->push_back({p, five ? "a flush of five" : "a flush"});
            }
        }
    }
    // His nob: the Jack of the starter's suit.
    if (starter != kNoCard)
        for (Card c : hand)
            if (rankOf(c) == kJack && suitOf(c) == suitOf(starter)) {
                total += 1;
                if (out) out->push_back({1, "his nob"});
            }
    return total;
}

std::string itemsText(const std::vector<Item>& items) {
    if (items.empty()) return "nothing";
    std::string s;
    for (size_t i = 0; i < items.size(); ++i)
        s += (i ? ", " : "") + items[i].text + " for " + std::to_string(items[i].points);
    return s;
}

// ---- The play, as a small copyable state the computer players search ------

constexpr int kMaxHand = 6;

struct PegEvent {
    int seat;
    int points;
    std::string why;
};

struct Peg {
    int n = 2;
    std::array<std::array<Card, kMaxHand>, 3> left{};
    std::array<int, 3> nleft{};
    std::array<Card, 16> seq{};
    int nseq = 0, count = 0, last = -1, turn = 0;
    std::array<bool, 3> gone{};
    std::array<int, 3> won{};
    bool mustGo = false, done = false;

    std::vector<Card> hand(int s) const {
        return std::vector<Card>(left[static_cast<size_t>(s)].begin(), left[static_cast<size_t>(s)].begin() + nleft[static_cast<size_t>(s)]);
    }
    void setHand(int s, const std::vector<Card>& h) {
        nleft[static_cast<size_t>(s)] = static_cast<int>(h.size());
        for (size_t i = 0; i < h.size(); ++i) left[static_cast<size_t>(s)][i] = h[i];
    }
    bool holds(int s, Card c) const {
        for (int i = 0; i < nleft[static_cast<size_t>(s)]; ++i)
            if (left[static_cast<size_t>(s)][static_cast<size_t>(i)] == c) return true;
        return false;
    }
    void remove(int s, Card c) {
        auto& l = left[static_cast<size_t>(s)];
        int& k = nleft[static_cast<size_t>(s)];
        for (int i = 0; i < k; ++i)
            if (l[static_cast<size_t>(i)] == c) {
                for (int j = i; j + 1 < k; ++j) l[static_cast<size_t>(j)] = l[static_cast<size_t>(j + 1)];
                --k;
                return;
            }
    }
    bool fits(Card c) const { return count + cardValue(c) <= 31; }
    bool canPlay(int s) const {
        for (int i = 0; i < nleft[static_cast<size_t>(s)]; ++i)
            if (fits(left[static_cast<size_t>(s)][static_cast<size_t>(i)])) return true;
        return false;
    }
    bool active(int s) const { return nleft[static_cast<size_t>(s)] > 0 && !gone[static_cast<size_t>(s)]; }

    void start(int leader) {
        nseq = count = 0;
        last = -1;
        gone = {};
        won = {};
        turn = leader;
        mustGo = false;
        done = false;
    }

    void play(int s, Card c, std::vector<PegEvent>* ev) {
        remove(s, c);
        seq[static_cast<size_t>(nseq++)] = c;
        count += cardValue(c);
        last = s;
        std::vector<Item> items;
        const int p = pegPoints(seq.data(), nseq, count, ev ? &items : nullptr);
        if (p) {
            won[static_cast<size_t>(s)] += p;
            if (ev) {
                std::string why;
                for (size_t i = 0; i < items.size(); ++i) why += (i ? " and " : "") + items[i].text;
                ev->push_back({s, p, why});
            }
        }
        if (count == 31) endCount(false, ev);
        else next(s, ev);
    }

    void go(int s, std::vector<PegEvent>* ev) {
        gone[static_cast<size_t>(s)] = true;
        next(s, ev);
    }

    // Whose turn after `from`: the next seat still in this count; when nobody
    // can play, the count ends.
    void next(int from, std::vector<PegEvent>* ev) {
        bool any = false;
        for (int s = 0; s < n; ++s) any = any || (active(s) && canPlay(s));
        if (!any) {
            endCount(true, ev);
            return;
        }
        for (int k = 1; k <= n; ++k) {
            const int s = (from + k) % n;
            if (active(s)) {
                turn = s;
                mustGo = !canPlay(s);
                return;
            }
        }
    }

    void endCount(bool goPoint, std::vector<PegEvent>* ev) {
        bool empty = true;
        for (int s = 0; s < n; ++s) empty = empty && nleft[static_cast<size_t>(s)] == 0;
        if (goPoint && last >= 0) {
            won[static_cast<size_t>(last)] += 1;
            if (ev) ev->push_back({last, 1, empty ? "the last card" : "the go"});
        }
        nseq = count = 0;
        gone = {};
        mustGo = false;
        if (empty) {
            done = true;
            return;
        }
        for (int k = 1; k <= n; ++k) {
            const int s = (last + k) % n;
            if (nleft[static_cast<size_t>(s)] > 0) {
                turn = s;
                return;
            }
        }
    }
};

// The rest of the play, every seat playing its best (the others against
// `me`): my points less the others'.
int pegSearch(const Peg& p, int me) {
    if (p.done) {
        int v = 0;
        for (int s = 0; s < p.n; ++s) v += s == me ? (p.n - 1) * p.won[static_cast<size_t>(s)] : -p.won[static_cast<size_t>(s)];
        return v;
    }
    const int s = p.turn;
    if (p.mustGo) {
        Peg q = p;
        q.go(s, nullptr);
        return pegSearch(q, me);
    }
    const bool maxi = s == me;
    int best = maxi ? INT_MIN : INT_MAX;
    unsigned seen = 0;
    for (int i = 0; i < p.nleft[static_cast<size_t>(s)]; ++i) {
        const Card c = p.left[static_cast<size_t>(s)][static_cast<size_t>(i)];
        const int r = lowRank(c);
        if ((seen >> r & 1u) || !p.fits(c)) continue; // suits don't matter in the play
        seen |= 1u << r;
        Peg q = p;
        q.play(s, c, nullptr);
        const int v = pegSearch(q, me);
        best = maxi ? std::max(best, v) : std::min(best, v);
    }
    return best;
}

enum Opt { kOptTarget, kOptMuggins };
enum ActType { kDiscard = 0, kCut = 1, kPlay = 2, kGo = 3, kClaim = 4 };
enum Phase { kDiscardPhase, kCutPhase, kPlayPhase, kShowPhase, kOver };
enum ButtonId { kBtnCrib = 1, kBtnCut = 2, kBtnGo = 3, kBtnLess = 4, kBtnMore = 5, kBtnMore2 = 6, kBtnClaim = 7 };
enum ZoneId { kZPack = 1, kZCrib = 2, kZPlay = 3, kZPlayed = 10 };
constexpr int kClaimMark = -9; // the claim being set (muggins) is kept in the selection
constexpr int kMaxClaim = 29;

struct TestDeal {
    int dealer = 0;
    std::vector<std::vector<Card>> hands;
    std::vector<Card> stock;
    Card starter = kNoCard;
    std::vector<int> scores;
};

class Cribbage : public Match {
public:
    explicit Cribbage(const Setup& s, const TestDeal* test = nullptr) : Match(s) {
        const int n = seats();
        scores_.assign(static_cast<size_t>(n), 0);
        prev_.assign(static_cast<size_t>(n), 0);
        if (test) {
            dealer_ = test->dealer % n;
            if (static_cast<int>(test->scores.size()) == n) scores_ = prev_ = test->scores;
            testStarter_ = test->starter;
            startHand(test);
        } else {
            cutForDeal();
            startHand(nullptr);
        }
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Cribbage>(*this); }

    int score(int s) const { return scores_[static_cast<size_t>(s)]; }
    // The score as shown: the board ends at the target, so a player who
    // pegs out with points to spare is shown at the target, as on the board.
    int shownScore(int s) const { return std::min(score(s), target()); }

    // ---- Rules --------------------------------------------------------------

    std::vector<int> waitingOn() const override {
        std::vector<int> w;
        switch (phase_) {
        case kDiscardPhase:
            for (int s = 0; s < seats(); ++s)
                if (!discarded_[static_cast<size_t>(s)]) w.push_back(s);
            break;
        case kCutPhase: w.push_back(cutter()); break;
        case kPlayPhase: w.push_back(peg_.turn); break;
        case kShowPhase: w.push_back(showSeat(showStep_)); break;
        case kOver: break;
        }
        return w;
    }

    bool isLegal(const Action& a) const override {
        if (a.seat < 0 || a.seat >= seats()) return false;
        switch (a.type) {
        case kDiscard: {
            if (phase_ != kDiscardPhase || discarded_[static_cast<size_t>(a.seat)]) return false;
            if (static_cast<int>(a.args.size()) != toCrib()) return false;
            return hasAll(peg_.hand(a.seat), a.args);
        }
        case kCut: return phase_ == kCutPhase && a.seat == cutter() && a.args.empty();
        case kPlay:
            return phase_ == kPlayPhase && a.seat == peg_.turn && !peg_.mustGo && a.args.size() == 1 &&
                   peg_.holds(a.seat, a.args[0]) && peg_.fits(a.args[0]);
        case kGo: return phase_ == kPlayPhase && a.seat == peg_.turn && peg_.mustGo && a.args.empty();
        case kClaim:
            return phase_ == kShowPhase && a.seat == showSeat(showStep_) && a.args.size() == 1 && a.args[0] >= 0 &&
                   a.args[0] <= kMaxClaim;
        }
        return false;
    }

    std::vector<Action> legalActions(int seat) const override {
        std::vector<Action> v;
        auto add = [&](const Action& a) {
            if (isLegal(a)) v.push_back(a);
        };
        switch (phase_) {
        case kDiscardPhase:
            for (const auto& d : discardChoices(peg_.hand(seat))) add({kDiscard, seat, d});
            break;
        case kCutPhase: add({kCut, seat, {}}); break;
        case kPlayPhase:
            for (Card c : peg_.hand(seat)) add({kPlay, seat, {c}});
            add({kGo, seat, {}});
            break;
        case kShowPhase:
            for (int c = 0; c <= kMaxClaim; ++c) add({kClaim, seat, {c}});
            break;
        case kOver: break;
        }
        return v;
    }

    std::vector<int> standings() const override {
        std::vector<int> v;
        for (int s = 0; s < seats(); ++s) v.push_back(s);
        std::stable_sort(v.begin(), v.end(), [&](int a, int b) { return score(a) > score(b); });
        return v;
    }

    std::string resultText() const override {
        const auto st = standings();
        std::string t = seatName(st[0]) + " wins, " + std::to_string(shownScore(st[0]));
        for (size_t i = 1; i < st.size(); ++i) t += (i + 1 == st.size() && i > 1 ? " and " : i > 1 ? ", " : " to ") + std::to_string(shownScore(st[i]));
        t += "!";
        if (target() == 121 && seats() == 2) {
            const int lo = score(st[1]);
            if (lo <= 60) t += " A double skunk: " + seatName(st[1]) + " didn't reach 61.";
            else if (lo <= 90) t += " A skunk: " + seatName(st[1]) + " didn't reach 91.";
        }
        return t;
    }

    std::string resultScore(int s) const override { return countOf(shownScore(s), "point"); }

    // ---- Tutorial -----------------------------------------------------------

    std::vector<TutorialNote> tutorialTour(int viewer) const override {
        const int me = viewer < 0 ? 0 : viewer;
        const int opp = (me + 1) % seats();
        std::vector<TutorialNote> t;
        t.push_back({"Welcome to Cribbage. You score points for fifteens, pairs, runs and flushes: first while you "
                     "play your cards one at a time, then when you count your hand. The first to " +
                         std::to_string(target()) + " points wins, at once, even in the middle of a hand.",
                     kPointNothing});
        t.push_back({"Above the table is the board: one track per player. The front peg is your score; the back peg "
                     "shows where it was before, so everyone can see what was just scored.",
                     kPointNothing});
        t.push_back({"These are your cards. Each hand begins with you putting " +
                         std::string(toCrib() == 2 ? "two of them" : "one of them") + " in the crib.",
                     kZoneHand});
        t.push_back({"Your opponent's cards, face down.", kZoneOpponent + opp});
        t.push_back({"The crib: a spare hand made of the cards everyone throws out. It scores for the dealer, so "
                     "throw good cards into your own crib and poor ones into your opponent's.",
                     kZCrib});
        t.push_back({"Then the pack is cut and the dealer turns up the top card: the starter. It counts as a fifth "
                     "card in every hand and in the crib. If it is a Jack, the dealer scores 2 for his heels.",
                     kZPack});
        t.push_back({"The play: in turn, lay a card here and say the count, which may not go over 31. Making the "
                     "count 15 or 31 scores 2, a pair 2 (three alike 6, four alike 12), and a run of three or more "
                     "a point a card. If you can't play, press Go; the last to play scores 1.",
                     kZPlay});
        t.push_back({"Cards you have played stay in front of you: they are your hand again for the count.",
                     kZPlayed + me});
        t.push_back({"The show: each hand is counted with the starter: 2 for each fifteen, pairs and runs as in the "
                     "play, 4 for a flush (5 with the starter), and 1 for the Jack of the starter's suit. The player "
                     "left of the dealer counts first, the dealer last, then the crib.",
                     kPointNothing});
        t.push_back({"The scores, the dealer, the starter and the count are here.", kPointSidebar});
        t.push_back({"Every card and every point scored is written here, newest at the bottom.", kPointLog});
        t.push_back({"This line always says what to do now. Rules shows the full rules at any time.", kPointPrompt});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (seat < 0 || seat >= seats()) return "Watch the game.";
        const auto w = waitingOn();
        if (std::find(w.begin(), w.end(), seat) == w.end())
            return phase_ == kOver ? resultText() : "It isn't your turn: watch the others and the log.";
        const auto hand = peg_.hand(seat);
        switch (phase_) {
        case kDiscardPhase: {
            const bool mine = seat == dealer_;
            std::string t = "Choose " + std::string(toCrib() == 2 ? "two cards" : "one card") + " for the crib: click " +
                            (toCrib() == 2 ? "them" : "it") + ", then press To the crib. The crib is " +
                            (mine ? "yours this hand (you deal)" : seatName(dealer_) + "'s this hand") + ". ";
            t += "Keep the cards that make fifteens, pairs and runs together. ";
            t += mine ? "As it is your crib, throwing in a pair, a 5, or two cards that add up to 15 helps you."
                      : "As the crib is not yours, avoid giving away 5s, pairs, or two cards that make 15 or nearly "
                        "make a run.";
            return t;
        }
        case kCutPhase:
            return "Cut the pack: click it or press Cut. " + seatName(dealer_) +
                   " turns up the top card of the cut, the starter, which counts in every hand. A Jack gives the "
                   "dealer 2 for his heels.";
        case kPlayPhase: {
            std::string t = "The count is " + std::to_string(peg_.count) + ". ";
            if (peg_.mustGo)
                return t + "None of your cards fits without going over 31, so press Go. The others play on if they "
                           "can; the last to play scores 1 for the go.";
            if (peg_.nseq == 0)
                t += "You lead. Leading a card below 5 is safe: nobody can make 15 with one card. ";
            std::vector<std::string> good;
            for (Card c : hand) {
                if (!peg_.fits(c)) continue;
                Peg q = peg_;
                q.play(seat, c, nullptr);
                const int p = q.won[static_cast<size_t>(seat)] - peg_.won[static_cast<size_t>(seat)];
                if (p > 0) good.push_back("the " + cardName(c) + " scores " + std::to_string(p));
            }
            if (!good.empty()) {
                t += "You can score now: ";
                for (size_t i = 0; i < good.size(); ++i) t += (i ? "; " : "") + good[i];
                t += ". ";
            }
            t += "Click a card to play it (greyed cards would go over 31). Avoid leaving the count at 5 or 21, "
                 "where a ten-card makes 15 or 31 for the next player.";
            return t;
        }
        case kShowPhase: {
            const bool crib = showStep_ == seats();
            return "Muggins: count your " + std::string(crib ? "crib" : "hand") +
                   " with the starter yourself. Add 2 for each fifteen, 2 for each pair, a point a card for runs, "
                   "4 for a flush (5 with the starter" +
                   (crib ? "; the crib needs all five" : "") +
                   "), and 1 for the Jack of the starter's suit. Set your claim with the buttons and press Claim. "
                   "Points you miss, or claim too many, go to your opponent.";
        }
        case kOver: return resultText();
        }
        return "";
    }

    // ---- Computer players ---------------------------------------------------

    Action aiAction(int seat, int level, tabletop::Rng& rng) const override {
        switch (phase_) {
        case kDiscardPhase: return {kDiscard, seat, chooseDiscard(seat, level, rng)};
        case kCutPhase: return {kCut, seat, {}};
        case kPlayPhase:
            if (peg_.mustGo) return {kGo, seat, {}};
            return {kPlay, seat, {choosePlay(seat, level, rng)}};
        case kShowPhase: {
            int c = showPoints(showCards(showStep_), starter_, showStep_ == seats(), nullptr);
            if (level <= 1 && c >= 2 && rng.below(4) == 0) c -= 2; // overlooks a fifteen
            return {kClaim, seat, {c}};
        }
        case kOver: break;
        }
        return {};
    }

    // ---- Screen -------------------------------------------------------------

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int n = seats();
        const bool seated = viewer >= 0 && viewer < n;
        const int view = seated ? viewer : 0;
        const auto w = waitingOn();
        std::vector<int> counts(static_cast<size_t>(n));
        std::vector<std::string> line2(static_cast<size_t>(n));
        for (int s = 0; s < n; ++s) {
            counts[static_cast<size_t>(s)] = peg_.nleft[static_cast<size_t>(s)];
            std::string l = "Score " + std::to_string(shownScore(s));
            if (s == dealer_) l += " (dealer)";
            if (phase_ == kDiscardPhase && discarded_[static_cast<size_t>(s)]) l += ", ready";
            if (phase_ == kPlayPhase && peg_.gone[static_cast<size_t>(s)]) l += ", said Go";
            line2[static_cast<size_t>(s)] = l;
        }
        addTable(sc, viewer, n, counts, line2, w);

        // The board: one track per player.
        for (int s = 0; s < n; ++s) {
            Track t;
            t.x = 330;
            t.y = 168 + 24 * static_cast<float>(s);
            t.w = 605;
            t.max = target();
            t.marks = 5;
            t.label = seatName(s);
            t.value = shownScore(s);
            t.behind = score(s) > 0 ? prev_[static_cast<size_t>(s)] : -1;
            t.active = std::find(w.begin(), w.end(), s) != w.end();
            sc.tracks.push_back(t);
        }

        // The pack, with the starter on top once cut.
        Zone pk;
        pk.id = kZPack;
        pk.lay = Lay::Pile;
        pk.x = 330;
        pk.y = 262;
        pk.label = starter_ == kNoCard ? "Pack" : "Starter";
        pk.showEmpty = true;
        pk.target = phase_ == kCutPhase;
        if (!stock_.empty()) pk.cards.push_back(SceneCard{kNoCard, false});
        if (starter_ != kNoCard) pk.cards.push_back(SceneCard{starter_, true});
        pk.count = static_cast<int>(stock_.size()) + (starter_ != kNoCard ? 1 : 0);
        sc.zones.push_back(pk);

        // The crib: face down until it is counted.
        Zone cz;
        cz.id = kZCrib;
        cz.x = 430;
        cz.y = 262;
        cz.label = seatName(dealer_) + "'s crib";
        cz.showEmpty = true;
        if (cribOpen_) {
            cz.lay = Lay::Row;
            cz.scale = 0.5f;
            cz.y = 290;
            for (Card c : crib_) cz.cards.push_back(SceneCard{c, true});
        } else {
            cz.lay = Lay::Pile;
            for (size_t i = 0; i < crib_.size(); ++i) cz.cards.push_back(SceneCard{kNoCard, false});
        }
        sc.zones.push_back(cz);

        // The cards of the current count.
        Zone pz;
        pz.id = kZPlay;
        pz.lay = Lay::Fan;
        pz.x = 610;
        pz.y = 262;
        // As wide as its cards (up to 420), so the label sits over them, or
        // over the empty slot.
        pz.w = std::min(420.0f, kCardW + kCardW * 0.62f * static_cast<float>(std::max(peg_.nseq - 1, 0)));
        pz.showEmpty = true;
        pz.label = phase_ == kPlayPhase ? "Count " + std::to_string(peg_.count) : "The play";
        for (int i = 0; i < peg_.nseq; ++i) {
            SceneCard c{peg_.seq[static_cast<size_t>(i)], true};
            c.glow = i + 1 == peg_.nseq;
            pz.cards.push_back(c);
        }
        sc.zones.push_back(pz);

        // What each seat has played this hand (its hand again for the show).
        for (int s = 0; s < n; ++s) {
            Zone z;
            z.id = kZPlayed + s;
            z.lay = Lay::Row;
            z.scale = 0.5f;
            const SeatPlace sp = seatPlace(s, view, n);
            switch (sp.side) {
            case 0: z.x = 840, z.y = 600; break;
            case 1: z.x = 70, z.y = 360; break;
            case 2: z.x = sp.x + 110, z.y = 90; break;
            default: z.x = 1060, z.y = 360; break;
            }
            if (s == viewer && !played_[static_cast<size_t>(s)].empty()) z.label = "Played";
            for (Card c : played_[static_cast<size_t>(s)]) {
                SceneCard sc1{c, true};
                bool inCount = false;
                for (int i = 0; i < peg_.nseq; ++i) inCount = inCount || peg_.seq[static_cast<size_t>(i)] == c;
                sc1.dim = phase_ == kPlayPhase && !inCount;
                z.cards.push_back(sc1);
            }
            sc.zones.push_back(z);
        }

        if (seated) {
            const auto shown = sortedHand(peg_.hand(viewer), 1);
            std::function<bool(Card)> playable;
            if (phase_ == kPlayPhase && viewer == peg_.turn) {
                const Peg& p = peg_;
                playable = [&p](Card c) { return p.fits(c); };
            }
            sc.zones.push_back(handZone(shown, playable, sel));
        }

        const bool mine = seated && std::find(w.begin(), w.end(), viewer) != w.end();
        switch (phase_) {
        case kDiscardPhase:
            if (mine) {
                const int k = toCrib();
                sc.prompt = "Choose " + std::string(k == 2 ? "two cards" : "a card") + " for " +
                            (viewer == dealer_ ? std::string("your crib") : seatName(dealer_) + "'s crib") + ".";
                const auto chosen = selectedCards(sel, kZoneHand, sortedHand(peg_.hand(viewer), 1));
                sc.buttons.push_back({kBtnCrib, "To the crib", static_cast<int>(chosen.size()) == k});
            } else {
                sc.prompt = "Waiting for the others to choose cards for the crib.";
            }
            break;
        case kCutPhase:
            if (mine) {
                sc.prompt = "Cut the pack for the starter: click the pack.";
                sc.buttons.push_back({kBtnCut, "Cut"});
            } else {
                sc.prompt = "Waiting for " + seatName(cutter()) + " to cut the pack.";
            }
            break;
        case kPlayPhase:
            if (mine && peg_.mustGo) {
                sc.prompt = "Count " + std::to_string(peg_.count) + ": you can't play without passing 31. Say Go.";
                sc.buttons.push_back({kBtnGo, "Go"});
            } else if (mine) {
                sc.prompt = peg_.nseq == 0 ? "Lead a card." : "Play a card (count " + std::to_string(peg_.count) + ").";
            } else {
                sc.prompt = "Waiting for " + seatName(peg_.turn) + " to play (count " + std::to_string(peg_.count) + ").";
            }
            break;
        case kShowPhase: {
            const bool crib = showStep_ == n;
            if (mine) {
                const int c = claimOf(sel);
                sc.prompt = std::string("Count your ") + (crib ? "crib" : "hand") + " with the starter, then claim.";
                sc.buttons.push_back({kBtnLess, "-1", c > 0});
                sc.buttons.push_back({kBtnMore, "+1", c < kMaxClaim});
                sc.buttons.push_back({kBtnMore2, "+2", c + 2 <= kMaxClaim});
                sc.buttons.push_back({kBtnClaim, "Claim " + std::to_string(c)});
            } else {
                sc.prompt = seatName(showSeat(showStep_)) + " is counting " + (crib ? "the crib." : "their hand.");
            }
            break;
        }
        case kOver: sc.prompt = resultText(); break;
        }

        sc.sidebar.push_back("Hand " + std::to_string(handNo_) + "   (game to " + std::to_string(target()) + ")");
        sc.sidebar.push_back("Dealer: " + seatName(dealer_));
        sc.sidebar.push_back("Starter: " + (starter_ == kNoCard ? std::string("not cut yet") : cardName(starter_)));
        if (phase_ == kPlayPhase) sc.sidebar.push_back("Count: " + std::to_string(peg_.count));
        if (muggins()) sc.sidebar.push_back("Muggins is on");
        sc.sidebar.push_back("");
        for (int s : standings()) sc.sidebar.push_back(seatName(s) + ": " + std::to_string(shownScore(s)));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (viewer < 0 || viewer >= seats()) return r;
        const auto w = waitingOn();
        if (std::find(w.begin(), w.end(), viewer) == w.end()) return r;
        auto act = [&](const Action& a) {
            if (isLegal(a)) {
                r.act = true;
                r.action = a;
                sel.clear();
            }
        };
        const auto shown = sortedHand(peg_.hand(viewer), 1);
        if (p.kind == Pick::ButtonPick) {
            switch (p.button) {
            case kBtnCrib: {
                const auto cs = selectedCards(sel, kZoneHand, shown);
                if (static_cast<int>(cs.size()) == toCrib()) act({kDiscard, viewer, cs});
                break;
            }
            case kBtnCut: act({kCut, viewer, {}}); break;
            case kBtnGo: act({kGo, viewer, {}}); break;
            case kBtnLess:
            case kBtnMore:
            case kBtnMore2: {
                if (phase_ != kShowPhase) break;
                const int d = p.button == kBtnLess ? -1 : p.button == kBtnMore ? 1 : 2;
                const int c = std::clamp(claimOf(sel) + d, 0, kMaxClaim);
                sel.clear();
                sel.push_back({Pick::ButtonPick, kClaimMark, c, kClaimMark});
                break;
            }
            case kBtnClaim: act({kClaim, viewer, {claimOf(sel)}}); break;
            }
            return r;
        }
        if (p.zone == kZPack && phase_ == kCutPhase) {
            act({kCut, viewer, {}});
            return r;
        }
        if (p.zone == kZoneHand && p.kind == Pick::CardPick && p.index >= 0 && p.index < static_cast<int>(shown.size())) {
            if (phase_ == kDiscardPhase) toggle(sel, p, static_cast<size_t>(toCrib()));
            else if (phase_ == kPlayPhase) act({kPlay, viewer, {shown[static_cast<size_t>(p.index)]}});
        }
        return r;
    }

protected:
    void doApply(const Action& a) override {
        const int n = seats();
        switch (a.type) {
        case kDiscard: {
            for (Card c : a.args) {
                peg_.remove(a.seat, c);
                crib_.push_back(c);
                cribOwner_.push_back(a.seat);
            }
            discarded_[static_cast<size_t>(a.seat)] = true;
            say(seatName(a.seat) + (a.args.size() == 2 ? " puts two cards" : " puts a card") + " in the crib.");
            say("You put " + cardList(a.args) + " in the crib.", a.seat);
            bool all = true;
            for (bool d : discarded_) all = all && d;
            if (all) phase_ = kCutPhase;
            return;
        }
        case kCut: {
            size_t pos = stock_.size();
            if (testStarter_ != kNoCard)
                for (size_t i = 0; i < stock_.size(); ++i)
                    if (stock_[i] == testStarter_) pos = i;
            testStarter_ = kNoCard;
            if (pos == stock_.size()) pos = static_cast<size_t>(rng_.below(static_cast<int>(stock_.size())));
            starter_ = stock_[pos];
            stock_.erase(stock_.begin() + static_cast<long>(pos));
            say(seatName(a.seat) + " cuts the pack; " + seatName(dealer_) + " turns up the " + cardName(starter_) + ".");
            if (rankOf(starter_) == kJack) {
                peg(dealer_, 2, "his heels");
                if (phase_ == kOver) {
                    gameOver();
                    return;
                }
            }
            phase_ = kPlayPhase;
            peg_.start((dealer_ + 1) % n);
            return;
        }
        case kPlay:
        case kGo: {
            std::vector<PegEvent> ev;
            if (a.type == kPlay) {
                const Card c = a.args[0];
                played_[static_cast<size_t>(a.seat)].push_back(c);
                const int count = peg_.count + cardValue(c);
                say(seatName(a.seat) + " plays the " + cardName(c) + ": " + std::to_string(count) + ".");
                peg_.play(a.seat, c, &ev);
            } else {
                say(seatName(a.seat) + " says go.");
                peg_.go(a.seat, &ev);
            }
            for (const PegEvent& e : ev) {
                peg(e.seat, e.points, e.why);
                if (phase_ == kOver) {
                    gameOver();
                    return;
                }
            }
            if (peg_.done) {
                say("The play is over.");
                beginShow();
            } else if (peg_.nseq == 0) {
                say("The count starts again; " + seatName(peg_.turn) + " leads.");
            }
            return;
        }
        case kClaim:
            showStep(showStep_, a.args[0]);
            if (phase_ == kOver) {
                gameOver();
                return;
            }
            if (++showStep_ > n) endHand();
            return;
        }
    }

    void hideFrom(int seat, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (int o = 0; o < seats(); ++o)
            if (o != seat)
                for (int i = 0; i < peg_.nleft[static_cast<size_t>(o)]; ++i)
                    slots.push_back(&peg_.left[static_cast<size_t>(o)][static_cast<size_t>(i)]);
        if (!cribOpen_)
            for (size_t i = 0; i < crib_.size(); ++i)
                if (cribOwner_[i] != seat) slots.push_back(&crib_[i]);
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    // ---- State --------------------------------------------------------------
    std::vector<int> scores_, prev_, cribOwner_;
    std::vector<bool> discarded_;
    std::vector<std::vector<Card>> played_;
    std::vector<Card> crib_, stock_;
    Peg peg_;
    Phase phase_ = kDiscardPhase;
    int dealer_ = 0, handNo_ = 0, showStep_ = 0;
    Card starter_ = kNoCard, testStarter_ = kNoCard;
    bool cribOpen_ = false;
    std::string showText_;             // the end-of-hand box: how each hand scored
    std::vector<PauseRow> showRows_;   // the end-of-hand box: the hands counted, as cards

    int target() const { return setup_.opt(kOptTarget) == 1 ? 61 : 121; }
    bool muggins() const { return setup_.opt(kOptMuggins) == 1; }
    int toCrib() const { return seats() == 2 ? 2 : 1; }
    int cutter() const { return (dealer_ + 1) % seats(); } // the player to the dealer's left
    int showSeat(int step) const { return step < seats() ? (dealer_ + 1 + step) % seats() : dealer_; }
    std::vector<Card> showCards(int step) const {
        return step < seats() ? played_[static_cast<size_t>(showSeat(step))] : crib_;
    }
    static int claimOf(const std::vector<Pick>& sel) {
        for (const Pick& p : sel)
            if (p.zone == kClaimMark) return p.index;
        return 0;
    }

    static std::vector<std::vector<Card>> discardChoices(const std::vector<Card>& hand) {
        std::vector<std::vector<Card>> v;
        const size_t k = hand.size() == 6 ? 2 : 1;
        for (size_t i = 0; i < hand.size(); ++i) {
            if (k == 1) {
                v.push_back({hand[i]});
                continue;
            }
            for (size_t j = i + 1; j < hand.size(); ++j) v.push_back({hand[i], hand[j]});
        }
        return v;
    }

    void cutForDeal() {
        const int n = seats();
        for (int tries = 0; tries < 50; ++tries) {
            std::vector<Card> deck = makeDeck();
            rng_.shuffle(deck);
            std::string t = "Cut for deal:";
            int low = 99, who = -1, ties = 0;
            for (int s = 0; s < n; ++s) {
                const Card c = deck[static_cast<size_t>(s)];
                t += std::string(s ? ", " : " ") + seatName(s) + " the " + cardName(c);
                const int v = cardValue(c); // the lower card deals; ten-cards tie
                if (v < low) low = v, who = s, ties = 0;
                else if (v == low) ++ties;
            }
            if (ties) {
                say(t + ". A tie: cut again.");
                continue;
            }
            say(t + ". " + seatName(who) + " deals first.");
            dealer_ = who;
            return;
        }
        dealer_ = 0;
    }

    void startHand(const TestDeal* test) {
        const int n = seats();
        ++handNo_;
        crib_.clear();
        cribOwner_.clear();
        discarded_.assign(static_cast<size_t>(n), false);
        played_.assign(static_cast<size_t>(n), {});
        starter_ = kNoCard;
        cribOpen_ = false;
        showText_.clear();
        showRows_.clear();
        showStep_ = 0;
        peg_ = Peg{};
        peg_.n = n;
        if (test) {
            for (int s = 0; s < n && s < static_cast<int>(test->hands.size()); ++s) peg_.setHand(s, test->hands[static_cast<size_t>(s)]);
            stock_ = test->stock;
        } else {
            std::vector<Card> deck = makeDeck();
            rng_.shuffle(deck);
            const int each = n == 2 ? 6 : 5;
            std::vector<std::vector<Card>> hands(static_cast<size_t>(n));
            for (int i = 0; i < each * n; ++i)
                hands[static_cast<size_t>((dealer_ + 1 + i) % n)].push_back(deck[static_cast<size_t>(i)]);
            for (int s = 0; s < n; ++s) peg_.setHand(s, hands[static_cast<size_t>(s)]);
            stock_.assign(deck.begin() + each * n, deck.end());
        }
        if (n == 3 && !stock_.empty()) { // one card dealt straight to the crib
            crib_.push_back(stock_.back());
            cribOwner_.push_back(-1);
            stock_.pop_back();
        }
        phase_ = kDiscardPhase;
        say("Hand " + std::to_string(handNo_) + ": " + seatName(dealer_) + " deals" +
            (n == 3 ? ", with one card to the crib." : "."));
    }

    // Every point goes through here: the back peg follows, and the game ends
    // the moment someone reaches the target.
    void peg(int s, int pts, const std::string& why) {
        if (phase_ == kOver || pts <= 0) return;
        prev_[static_cast<size_t>(s)] = scores_[static_cast<size_t>(s)];
        scores_[static_cast<size_t>(s)] += pts;
        say(seatName(s) + " pegs " + std::to_string(pts) + " for " + why + " (" + std::to_string(shownScore(s)) + ").");
        if (score(s) >= target()) {
            phase_ = kOver;
            say(resultText());
        }
    }

    void beginShow() {
        cribOpen_ = true;
        showStep_ = 0;
        showText_.clear();
        showRows_.clear();
        if (muggins()) {
            phase_ = kShowPhase;
            return;
        }
        for (int step = 0; step <= seats(); ++step) {
            showStep(step, -1);
            if (phase_ == kOver) {
                gameOver();
                return;
            }
        }
        endHand();
    }

    // Counts one hand (or the crib); claim -1: counted for the player.
    void showStep(int step, int claim) {
        const int s = showSeat(step);
        const bool crib = step == seats();
        const auto cards = showCards(step);
        std::vector<Item> items;
        const int total = showPoints(cards, starter_, crib, &items);
        const std::string what = crib ? seatName(s) + "'s crib" : seatName(s) + "'s hand";
        const std::string counted = itemsText(items) + " = " + std::to_string(total);
        say(what + ", " + cardList(cards) + " with the starter: " + counted + ".");
        showText_ += what + ": " + counted + "\n";
        PauseRow row;
        row.name = what;
        row.rest = sortedHand(cards, 1);
        row.text = countOf(total, "point");
        showRows_.push_back(row);
        if (claim < 0 || claim == total) {
            peg(s, total, crib ? "the crib" : "the hand");
            return;
        }
        const int other = (s + 1) % seats();
        if (claim > total) {
            const int over = claim - total;
            const std::string t = "Muggins! " + seatName(s) + " claimed " + std::to_string(claim) + ", but it is " +
                                  std::to_string(total) + ": " + seatName(other) + " takes the " +
                                  std::to_string(over) + " too many.";
            say(t);
            showText_ += "   " + t + "\n";
            peg(s, total, crib ? "the crib" : "the hand");
            peg(other, over, "muggins");
            return;
        }
        peg(s, claim, crib ? "the crib" : "the hand");
        const int missed = total - claim;
        const std::string t = "Muggins! " + seatName(s) + " claimed " + std::to_string(claim) + " and missed " +
                              std::to_string(missed) + ": " + seatName(other) + " takes them.";
        say(t);
        showText_ += "   " + t + "\n";
        peg(other, missed, "muggins");
    }

    std::string scoreLines() const {
        std::string t;
        for (int s = 0; s < seats(); ++s) t += seatName(s) + ":  " + std::to_string(shownScore(s)) + "\n";
        return t;
    }
    // The same on one line, for under the card rows: "Scores: A 8, B 13".
    std::string scoreLine() const {
        std::string t = "Scores:";
        for (int s = 0; s < seats(); ++s) t += std::string(s ? "," : "") + " " + seatName(s) + " " + std::to_string(shownScore(s));
        return t;
    }

    // The end-of-hand box: the hands counted as rows of cards, then how each
    // scored and the scores. The big box, so the cards can be shown larger.
    bool cardSummaries() const override { return true; }
    std::string showHead(const std::string& first) const {
        return first + ". The starter: the " + cardName(starter_);
    }

    void endHand() {
        pause(showHead("End of hand " + std::to_string(handNo_)), showRows_, showText_ + scoreLine());
        dealer_ = (dealer_ + 1) % seats();
        startHand(nullptr);
    }

    void gameOver() {
        // During the play no hand has been shown yet: text only.
        if (showRows_.empty()) {
            pause("Hand " + std::to_string(handNo_) + "\n\n" + resultText() + "\n\n" + scoreLines());
            return;
        }
        pause(showHead("Hand " + std::to_string(handNo_)), showRows_, showText_ + scoreLine() + "\n" + resultText());
    }

    // ---- Computer players ---------------------------------------------------

    std::vector<Card> chooseDiscard(int seat, int level, tabletop::Rng& rng) const {
        const auto hand = peg_.hand(seat);
        const auto choices = discardChoices(hand);
        if (level <= 1 && rng.below(3) == 0) return choices[static_cast<size_t>(rng.below(static_cast<int>(choices.size())))];
        const int sign = seat == dealer_ ? 1 : -1;
        // The starters it could be: every card not in this hand.
        std::vector<Card> starters;
        if (level >= 3) {
            for (Card c : makeDeck())
                if (!hasCard(hand, c)) starters.push_back(c);
        } else {
            starters.push_back(kNoCard);
        }
        const int k = static_cast<int>(starters.size());
        int best = INT_MIN;
        std::vector<Card> pickD = choices[0];
        for (const auto& d : choices) {
            std::vector<Card> kept = hand;
            removeCards(kept, d);
            int v = 0;
            for (Card st : starters) v += showPoints(kept, st, false, nullptr) * 4;
            if (level >= 2) {
                int cribV = 0;
                for (Card st : starters) cribV += showPoints(d, st, true, nullptr) * 4;
                int bonus = 0;
                for (Card c : d) bonus += rankOf(c) == 5 ? 8 : 0;
                if (d.size() == 2) {
                    const int gap = std::abs(lowRank(d[0]) - lowRank(d[1]));
                    if (gap == 1 || gap == 2) bonus += 3;
                    if (suitOf(d[0]) == suitOf(d[1])) bonus += 1;
                }
                v += sign * (cribV + bonus * k);
            }
            if (v > best) best = v, pickD = d;
        }
        return pickD;
    }

    Card choosePlay(int seat, int level, tabletop::Rng& rng) const {
        std::vector<Card> legal;
        // Straight from the array (a temporary hand() here set off a false
        // -Wfree-nonheap-object warning in gcc 15 at -O2).
        const auto& held = peg_.left[static_cast<size_t>(seat)];
        for (int i = 0; i < peg_.nleft[static_cast<size_t>(seat)]; ++i)
            if (peg_.fits(held[static_cast<size_t>(i)])) legal.push_back(held[static_cast<size_t>(i)]);
        if (legal.size() == 1) return legal[0];
        auto now = [&](Card c) {
            Peg q = peg_;
            q.play(seat, c, nullptr);
            return q.won[static_cast<size_t>(seat)] - peg_.won[static_cast<size_t>(seat)];
        };
        if (level <= 1) {
            if (rng.below(2) == 0) return legal[static_cast<size_t>(rng.below(static_cast<int>(legal.size())))];
            Card b = legal[0];
            for (Card c : legal)
                if (now(c) > now(b)) b = c;
            return b;
        }
        if (level >= 3) return searchPlay(seat, legal, rng);
        Card b = legal[0];
        int best = INT_MIN;
        for (Card c : legal) {
            const int v = heuristic(seat, c, now(c));
            if (v > best) best = v, b = c;
        }
        return b;
    }

    // Normal: points now, less the chances it gives the next player.
    int heuristic(int seat, Card c, int points) const {
        int v = points * 10;
        const int cnt = peg_.count + cardValue(c);
        const auto hand = peg_.hand(seat);
        if (cnt != 31) {
            if (cnt < 15 && 15 - cnt <= 10) v -= 15 - cnt == 10 ? 8 : 4;
            if (cnt > 15 && 31 - cnt <= 10) v -= 31 - cnt == 10 ? 8 : 4;
            int same = 0;
            for (Card h : hand) same += h != c && lowRank(h) == lowRank(c);
            v += same ? 3 : -3; // a pair for them, or a pair royal for us
        }
        if (peg_.nseq == 0) {
            if (cardValue(c) < 5) v += 4;
            if (lowRank(c) == 5) v -= 6;
        }
        v += cardValue(c) / 4; // keep low cards for the end of a count
        return v;
    }

    // Expert: plays out the rest of the hand against deals of the unseen cards.
    Card searchPlay(int seat, const std::vector<Card>& legal, tabletop::Rng& rng) const {
        const int n = seats();
        std::vector<Card> unseen;
        for (Card c : makeDeck()) {
            bool seen = peg_.holds(seat, c) || c == starter_;
            for (const auto& pl : played_) seen = seen || hasCard(pl, c);
            for (size_t i = 0; i < crib_.size(); ++i) seen = seen || (cribOwner_[i] == seat && crib_[i] == c);
            if (!seen) unseen.push_back(c);
        }
        const int samples = n == 2 ? 12 : 4;
        std::vector<int> total(legal.size(), 0);
        for (int k = 0; k < samples; ++k) {
            rng.shuffle(unseen);
            Peg base = peg_;
            size_t at = 0;
            for (int o = 0; o < n; ++o) {
                if (o == seat) continue;
                const int m = peg_.nleft[static_cast<size_t>(o)];
                for (int i = 0; i < m && at < unseen.size(); ++i) base.left[static_cast<size_t>(o)][static_cast<size_t>(i)] = unseen[at++];
            }
            for (size_t i = 0; i < legal.size(); ++i) {
                Peg q = base;
                q.play(seat, legal[i], nullptr);
                total[i] += pegSearch(q, seat);
            }
        }
        size_t b = 0;
        for (size_t i = 1; i < legal.size(); ++i)
            if (total[i] > total[b] || (total[i] == total[b] && cardValue(legal[i]) > cardValue(legal[b]))) b = i;
        return legal[b];
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Cribbage>(s); }

} // namespace

// For the rule tests (tests/games/cribbage.cpp).
namespace cribtest {
int showScore(const std::vector<Card>& hand, Card starter, bool isCrib) { return showPoints(hand, starter, isCrib, nullptr); }
int pegScore(const std::vector<Card>& seq) {
    int count = 0;
    for (Card c : seq) count += cardValue(c);
    return pegPoints(seq.data(), static_cast<int>(seq.size()), count, nullptr);
}
std::unique_ptr<Match> makeTest(const Setup& s, int dealer, const std::vector<std::vector<Card>>& hands,
                                const std::vector<Card>& stock, Card starter, const std::vector<int>& scores) {
    TestDeal d;
    d.dealer = dealer;
    d.hands = hands;
    d.stock = stock;
    d.starter = starter;
    d.scores = scores;
    return std::make_unique<Cribbage>(s, &d);
}
int score(const Match& m, int seat) {
    const auto* c = dynamic_cast<const Cribbage*>(&m);
    return c ? c->score(seat) : -1;
}
} // namespace cribtest

const GameInfo& cribbageInfo() {
    static const GameInfo info{
        "cribbage",
        "Cribbage",
        "Pub and casino",
        "Fifteens, pairs and runs: peg your way round the board to 121.",
        2,
        3,
        2,
        false,
        {
            {"target", "Game length", "The score that wins: 121 (twice round the board), or the short game of 61.",
             {"121", "61"}, 0},
            {"muggins", "Muggins", "Count your own hand and crib; points you overlook or over-claim go to your opponent.",
             {"Off", "On"}, 0},
        },
        &create,
        54, // you lead, and can keep four cards worth 12
    };
    return info;
}

} // namespace ct
