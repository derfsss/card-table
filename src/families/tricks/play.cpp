#include "families/tricks/play.hpp"

#include <algorithm>

namespace ct::tricks {

Mask maskOf(const std::vector<Card>& cards) {
    Mask m = 0;
    for (Card c : cards) m |= bit(c);
    return m;
}

int strength(Card c, const TrickRules& r) { return r.power(c) + (r.trump >= 0 && r.suit(c) == r.trump ? 100 : 0); }

bool isMaster(Card c, Mask unseen, const TrickRules& r) {
    const int s = r.suit(c), p = r.power(c);
    for (Card x = 0; x < 52; ++x)
        if (inMask(unseen, x) && r.suit(x) == s && r.power(x) > p) return false;
    return true;
}

bool wouldWin(const std::vector<Play>& trick, int seat, Card c, const TrickRules& r) {
    std::vector<Play> t = trick;
    t.push_back({seat, c});
    return winner(t, r) == seat;
}

namespace {

bool isTrump(Card c, const TrickRules& r) { return r.trump >= 0 && r.suit(c) == r.trump; }

Card lowestOf(const std::vector<Card>& v, const TrickRules& r) {
    return *std::min_element(v.begin(), v.end(), [&](Card a, Card b) { return strength(a, r) < strength(b, r); });
}
Card highestOf(const std::vector<Card>& v, const TrickRules& r) {
    return *std::max_element(v.begin(), v.end(), [&](Card a, Card b) { return strength(a, r) < strength(b, r); });
}

int suitCount(const std::vector<Card>& hand, int suit, const TrickRules& r) {
    int n = 0;
    for (Card c : hand) n += r.suit(c) == suit;
    return n;
}

// A card to throw away when the trick is lost to us (or won by partner):
// the lowest non-trump, from the shortest suit on ties.
Card discard(const PlayView& v) {
    const auto& r = v.rules;
    std::vector<Card> plain;
    for (Card c : v.legal)
        if (!isTrump(c, r)) plain.push_back(c);
    if (plain.empty()) return lowestOf(v.legal, r);
    Card best = plain[0];
    int bestKey = 1 << 30;
    for (Card c : plain) {
        const int key = r.power(c) * 20 + suitCount(*v.hand, r.suit(c), r);
        if (key < bestKey) best = c, bestKey = key;
    }
    return best;
}

Card leadToWin(const PlayView& v) {
    const auto& r = v.rules;
    const auto& L = v.legal;
    // Sure winners outside trumps first.
    std::vector<Card> masters;
    for (Card c : L)
        if (!isTrump(c, r) && isMaster(c, v.unseen, r)) masters.push_back(c);
    if (!masters.empty()) return highestOf(masters, r);
    int trumps = 0, unseenTrumps = 0;
    for (Card c : *v.hand) trumps += isTrump(c, r);
    for (Card x = 0; x < 52; ++x) unseenTrumps += inMask(v.unseen, x) && isTrump(x, r);
    // Draw trumps with the top trump.
    for (Card c : L)
        if (isTrump(c, r) && isMaster(c, v.unseen, r) && trumps >= 2 && unseenTrumps > 0) return c;
    std::vector<Card> plain;
    for (Card c : L)
        if (!isTrump(c, r)) plain.push_back(c);
    if (plain.empty()) return isMaster(highestOf(L, r), v.unseen, r) ? highestOf(L, r) : lowestOf(L, r);
    // With trumps to spare, lead from a short suit to make a void; otherwise
    // lead low from the longest suit.
    const bool shortFirst = trumps >= 2 && unseenTrumps > 0;
    Card best = plain[0];
    int bestKey = 1 << 30;
    for (Card c : plain) {
        const int len = suitCount(*v.hand, r.suit(c), r);
        const int key = (shortFirst ? len : 20 - len) * 100 + r.power(c);
        if (key < bestKey) best = c, bestKey = key;
    }
    return best;
}

Card leadToLose(const PlayView& v) {
    const auto& r = v.rules;
    std::vector<Card> plain;
    for (Card c : v.legal)
        if (!isTrump(c, r)) plain.push_back(c);
    const auto& pool = plain.empty() ? v.legal : plain;
    // The lowest card, preferring suits where others hold many higher cards.
    Card best = pool[0];
    int bestKey = 1 << 30;
    for (Card c : pool) {
        int above = 0;
        for (Card x = 0; x < 52; ++x) above += inMask(v.unseen, x) && r.suit(x) == r.suit(c) && r.power(x) > r.power(c);
        const int key = r.power(c) * 10 - std::min(above, 9);
        if (key < bestKey) best = c, bestKey = key;
    }
    return best;
}

} // namespace

Card choosePlay(const PlayView& v, int want, int level, tabletop::Rng& rng) {
    const auto& L = v.legal;
    const auto& r = v.rules;
    const auto& t = *v.trick;
    if (L.size() == 1) return L[0];
    std::vector<Card> winners, unders;
    for (Card c : L) (wouldWin(t, v.seat, c, r) ? winners : unders).push_back(c);

    if (level <= 1) {
        // A beginner: often just plays any card it may.
        if (t.empty() || rng.below(5) < 2) return L[static_cast<size_t>(rng.below(static_cast<int>(L.size())))];
        if (want > 0) return winners.empty() ? lowestOf(L, r) : highestOf(winners, r);
        return lowestOf(L, r);
    }
    if (t.empty()) return want > 0 ? leadToWin(v) : leadToLose(v);

    const bool last = static_cast<int>(t.size()) + 1 >= v.inTrick;
    if (want > 0) {
        const Play cur = t[static_cast<size_t>(winningIndex(t, r))];
        if (cur.first == v.partner && v.partner >= 0 && (last || isMaster(cur.second, v.unseen, r))) return discard(v);
        if (winners.empty()) return discard(v);
        if (last) return lowestOf(winners, r);
        std::vector<Card> sure;
        for (Card c : winners)
            if (isMaster(c, v.unseen, r)) sure.push_back(c);
        if (!sure.empty()) return lowestOf(sure, r);
        const int led = r.suit(t[0].second);
        if (t.size() == 1 && r.suit(L[0]) == led && cur.first != v.partner) return lowestOf(L, r); // second hand low
        if (cur.first == v.partner) return discard(v);
        return lowestOf(winners, r);
    }
    if (!unders.empty()) return highestOf(unders, r);
    return last ? highestOf(L, r) : lowestOf(L, r);
}

int estimateTricks10(const std::vector<Card>& hand, int trump, int players) {
    const int n = static_cast<int>(hand.size());
    if (n == 0) return 0;
    const Mask mine = maskOf(hand);
    // Tenths of the deck that is dealt out to the others.
    const int dealt10 = std::clamp((players - 1) * n * 10 / std::max(1, 52 - n), 0, 10);
    int total = 0, trumpWinners = 0, trumps = 0;
    int len[4] = {};
    for (Card c : hand) ++len[suitOf(c) & 3];
    for (int s = 0; s < 4; ++s) {
        std::vector<int> ranks;
        for (Card c : hand)
            if (suitOf(c) == s) ranks.push_back(rankOf(c));
        std::sort(ranks.rbegin(), ranks.rend());
        const int L = static_cast<int>(ranks.size());
        for (int i = 0; i < L; ++i) {
            int higher = 0; // higher cards of this suit held by nobody here
            for (int rk = ranks[static_cast<size_t>(i)] + 1; rk <= kAce; ++rk) higher += !inMask(mine, makeCard(s, rk));
            const int guards = L - 1 - i;
            int v = 0;
            if (s == trump) {
                ++trumps;
                if (higher == 0) v = 10;
                else if (guards >= higher && higher <= 2) v = higher == 1 ? 7 : 5;
                else if (i >= 3) v = 6;
                if (v >= 7) ++trumpWinners;
            } else {
                if (higher == 0) v = 9;
                else if (guards >= higher && higher <= 2) v = higher == 1 ? 6 : 3;
                // Higher cards may not have been dealt at all.
                if (higher > 0) v += (10 - v) * (10 - dealt10) / 10 * (higher <= 2 ? 1 : 0) / 2;
                if (trump >= 0 && i + higher >= 3) v /= 2; // likely trumped by then
            }
            total += v;
        }
    }
    if (trump >= 0) {
        int spare = std::max(0, trumps - trumpWinners);
        for (int s = 0; s < 4 && spare > 0; ++s) {
            if (s == trump) continue;
            if (len[s] == 0) {
                const int use = std::min(spare, 2);
                total += use * 7;
                spare -= use;
            } else if (len[s] == 1) {
                total += 4;
                --spare;
            }
        }
    }
    return total;
}

} // namespace ct::tricks
