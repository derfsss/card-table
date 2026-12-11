#include "families/rummy/rummy.hpp"

#include <algorithm>

#include "cards/table.hpp"

namespace ct::rummy {

int ginValue(Card c) {
    if (isJoker(c) || c < 0) return 0;
    const int r = rankOf(c);
    if (r == kAce) return 1;
    return r >= 10 ? 10 : r;
}

bool isSet(const std::vector<Card>& cards, bool distinctSuits) {
    if (cards.size() < 3 || cards.size() > 4) return false;
    int seen = 0;
    for (Card c : cards) {
        if (isJoker(c) || c < 0 || c >= 52 || rankOf(c) != rankOf(cards[0])) return false;
        const int bit = 1 << (suitOf(c) & 3);
        if (distinctSuits && (seen & bit)) return false;
        seen |= bit;
    }
    return true;
}

namespace {
// Run positions of the cards with the ace low (or high); empty if not a run.
bool runWith(const std::vector<Card>& cards, bool aceHighNow) {
    std::vector<int> pos;
    for (Card c : cards) {
        if (isJoker(c) || c < 0 || c >= 52 || suitOf(c) != suitOf(cards[0])) return false;
        pos.push_back(rankOf(c) == kAce ? (aceHighNow ? 14 : 1) : rankOf(c));
    }
    std::sort(pos.begin(), pos.end());
    for (size_t i = 1; i < pos.size(); ++i)
        if (pos[i] != pos[i - 1] + 1) return false;
    return true;
}
} // namespace

bool isRun(const std::vector<Card>& cards, bool aceHigh) {
    if (cards.size() < 3) return false;
    return runWith(cards, false) || (aceHigh && runWith(cards, true));
}

bool isMeld(const std::vector<Card>& cards, bool aceHigh, bool distinctSuits) {
    return isSet(cards, distinctSuits) || isRun(cards, aceHigh);
}

std::vector<Card> meldOrder(const std::vector<Card>& meld, bool aceHigh) {
    std::vector<Card> v = meld;
    if (isRun(v, aceHigh)) {
        const bool high = !runWith(v, false);
        auto pos = [&](Card c) { return rankOf(c) == kAce ? (high ? 14 : 1) : rankOf(c); };
        std::sort(v.begin(), v.end(), [&](Card a, Card b) { return pos(a) < pos(b); });
    } else {
        std::sort(v.begin(), v.end(), [](Card a, Card b) { return suitOf(a) < suitOf(b); });
    }
    return v;
}

std::vector<std::vector<int>> allMelds(const std::vector<Card>& hand, bool aceHigh, bool distinctSuits) {
    std::vector<std::vector<int>> out;
    const int n = static_cast<int>(hand.size());
    // Sets: subsets of 3 or 4 cards of each rank.
    for (int r = 2; r <= kAce; ++r) {
        std::vector<int> idx;
        for (int i = 0; i < n; ++i)
            if (!isJoker(hand[static_cast<size_t>(i)]) && rankOf(hand[static_cast<size_t>(i)]) == r) idx.push_back(i);
        const int k = static_cast<int>(idx.size());
        if (k < 3 || k > 12) continue;
        for (int mask = 0; mask < (1 << k); ++mask) {
            const int bits = __builtin_popcount(static_cast<unsigned>(mask));
            if (bits < 3 || bits > 4) continue;
            std::vector<int> m;
            std::vector<Card> cs;
            for (int b = 0; b < k; ++b)
                if (mask & (1 << b)) m.push_back(idx[static_cast<size_t>(b)]), cs.push_back(hand[static_cast<size_t>(idx[static_cast<size_t>(b)])]);
            if (isSet(cs, distinctSuits)) out.push_back(m);
        }
    }
    // Runs: every stretch of 3 or more in each suit. With two packs, the
    // first copy of each card, and again the second copies where there are any.
    for (int su = 0; su < 4; ++su) {
        std::vector<int> at[15][2];
        int cnt[15] = {};
        for (int i = 0; i < n; ++i) {
            const Card c = hand[static_cast<size_t>(i)];
            if (suitOf(c) != su) continue;
            const int r = rankOf(c);
            if (cnt[r] < 2) at[r][cnt[r]].push_back(i);
            ++cnt[r];
            if (r == kAce) {
                if (cnt[1] < 2) at[1][cnt[1]].push_back(i);
                ++cnt[1];
            }
        }
        const int lo = 1, hi = aceHigh ? 14 : 13;
        for (int a = lo; a <= hi; ++a)
            for (int b = a + 2; b <= hi; ++b) {
                bool ok = true;
                for (int p = a; p <= b && ok; ++p) ok = cnt[p] > 0;
                if (!ok) break;
                for (int copy = 0; copy < 2; ++copy) {
                    bool any2 = false;
                    std::vector<int> m;
                    for (int p = a; p <= b; ++p) {
                        const bool second = copy == 1 && !at[p][1].empty();
                        any2 = any2 || second;
                        m.push_back(second ? at[p][1][0] : at[p][0][0]);
                    }
                    if (copy == 1 && !any2) continue;
                    out.push_back(m);
                }
            }
    }
    return out;
}

namespace {
struct Search {
    const std::vector<Card>* hand;
    ValueFn value;
    std::vector<std::vector<int>> melds;
    std::vector<std::vector<int>> byCard; // meld indices containing each card
    std::vector<int> suffixValue;
    long steps = 0, budget = 0;
    int best = 1 << 30;
    std::vector<int> bestPick, pick;

    void go(int i, unsigned long long used, int dw) {
        if (++steps > budget) return;
        const int n = static_cast<int>(hand->size());
        while (i < n && (used >> i & 1ULL)) ++i;
        if (dw >= best) return;
        if (i >= n) {
            best = dw;
            bestPick = pick;
            return;
        }
        // Use card i in a meld (melds first: they usually lead to the best).
        for (int m : byCard[static_cast<size_t>(i)]) {
            unsigned long long mm = 0;
            bool free = true;
            for (int j : melds[static_cast<size_t>(m)]) {
                if (used >> j & 1ULL) free = false;
                mm |= 1ULL << j;
            }
            if (!free) continue;
            pick.push_back(m);
            go(i + 1, used | mm, dw);
            pick.pop_back();
        }
        go(i + 1, used | (1ULL << i), dw + value((*hand)[static_cast<size_t>(i)]));
    }
};
} // namespace

Arrangement bestArrangement(const std::vector<Card>& hand, ValueFn value, bool aceHigh, bool distinctSuits, long budget) {
    Arrangement a;
    // Order by value, highest first: high cards decided early prune better.
    std::vector<Card> h = hand;
    std::stable_sort(h.begin(), h.end(), [&](Card x, Card y) { return value(x) > value(y); });
    if (h.size() > 64) h.resize(64); // never in practice
    Search s;
    s.hand = &h;
    s.value = value;
    s.budget = budget;
    s.melds = allMelds(h, aceHigh, distinctSuits);
    s.byCard.assign(h.size(), {});
    for (size_t m = 0; m < s.melds.size(); ++m) {
        const int lo = *std::min_element(s.melds[m].begin(), s.melds[m].end());
        s.byCard[static_cast<size_t>(lo)].push_back(static_cast<int>(m));
    }
    // Longer melds first.
    for (auto& v : s.byCard)
        std::stable_sort(v.begin(), v.end(), [&](int x, int y) { return s.melds[static_cast<size_t>(x)].size() > s.melds[static_cast<size_t>(y)].size(); });
    s.go(0, 0, 0);
    std::vector<bool> inMeld(h.size(), false);
    for (int m : s.bestPick) {
        std::vector<Card> cs;
        for (int j : s.melds[static_cast<size_t>(m)]) cs.push_back(h[static_cast<size_t>(j)]), inMeld[static_cast<size_t>(j)] = true;
        a.melds.push_back(meldOrder(cs, aceHigh));
    }
    for (size_t i = 0; i < h.size(); ++i)
        if (!inMeld[i]) a.deadwood.push_back(h[i]), a.value += value(h[i]);
    for (size_t i = h.size(); i < hand.size(); ++i) a.deadwood.push_back(hand[i]); // (only past 64 cards)
    std::sort(a.deadwood.begin(), a.deadwood.end(), [](Card x, Card y) {
        return lowRank(x) != lowRank(y) ? lowRank(x) < lowRank(y) : x < y;
    });
    std::sort(a.melds.begin(), a.melds.end(), [](const std::vector<Card>& x, const std::vector<Card>& y) {
        return lowRank(x.front()) != lowRank(y.front()) ? lowRank(x.front()) < lowRank(y.front()) : x.front() < y.front();
    });
    return a;
}

float meldWidth(int n, float scale, bool pile, float step) {
    const float cw = kCardW * scale;
    if (pile || n <= 1) return cw;
    return cw + cw * step * static_cast<float>(n - 1);
}

float packMelds(const std::vector<int>& counts, const std::vector<bool>& pile, float x, float y, float w, float h,
                std::vector<Placed>& out, float maxScale, float minScale, float labelH, const PackStyle& style) {
    for (float sc = maxScale; ; sc -= 0.05f) {
        const bool last = sc - 0.05f < minScale - 0.001f;
        out.clear();
        const float gapX = 10, gapY = 8, ch = kCardH * sc, groupGap = 34;
        float cx = x, cy = y + labelH;
        bool fits = true;
        size_t rowStart = 0;
        auto centreRow = [&](size_t end) {
            if (!style.centre || end <= rowStart) return;
            const float right = out[end - 1].x + out[end - 1].w;
            const float shift = std::max(0.0f, (x + w - right) / 2);
            for (size_t k = rowStart; k < end; ++k) out[k].x += shift;
        };
        for (size_t i = 0; i < counts.size(); ++i) {
            const float mw = std::min(w, meldWidth(counts[i], sc, i < pile.size() && pile[i], style.step));
            const bool group = i < style.group.size() && style.group[i] && cx > x;
            if (group) cx += groupGap - gapX;
            if (cx > x && cx + mw > x + w) {
                centreRow(i);
                rowStart = i;
                cx = x;
                cy += ch + gapY + labelH;
            }
            if (cy + ch > y + h) fits = false;
            out.push_back({cx, cy, mw});
            cx += mw + gapX;
        }
        centreRow(out.size());
        if (fits || last) return sc;
    }
}

Zone meldZone(int id, const std::vector<Card>& cards, const Placed& p, float scale) {
    Zone z;
    z.id = id;
    z.lay = Lay::Fan;
    z.x = p.x;
    z.y = p.y;
    z.w = p.w;
    z.scale = scale;
    for (Card c : cards) z.cards.push_back(SceneCard{c, true});
    return z;
}

std::vector<Card> sortedByRank(const std::vector<Card>& hand, bool aceHigh) {
    std::vector<Card> v = hand;
    static const int suitPos[4] = {0, 1, 3, 2}; // clubs, diamonds, spades, hearts
    auto key = [&](Card c) {
        if (isJoker(c) || c < 0) return 10000;
        const int r = aceHigh ? rankOf(c) : lowRank(c);
        return r * 10 + suitPos[suitOf(c) & 3];
    };
    std::stable_sort(v.begin(), v.end(), [&](Card a, Card b) { return key(a) < key(b); });
    return v;
}

std::string listCards(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
    return s;
}

std::string numberWord(int n) {
    static const char* const w[] = {"no",  "one", "two",   "three", "four",   "five",  "six",
                                    "seven", "eight", "nine", "ten", "eleven", "twelve"};
    return n >= 0 && n <= 12 ? w[n] : std::to_string(n);
}

std::string placeName(int place) { return rankName(place); }

std::string meldWords(const std::vector<Card>& cards, bool run, const std::vector<int>& as) {
    int jokers = 0, suit = -1, rank = 0;
    for (size_t i = 0; i < cards.size(); ++i) {
        if (isJoker(cards[i])) {
            ++jokers;
        } else {
            if (suit < 0) suit = suitOf(cards[i]);
            if (!rank) rank = rankOf(cards[i]);
        }
    }
    if (!run) {
        if (!as.empty()) rank = as[0] == 1 ? kAce : as[0];
        std::string s = numberWord(static_cast<int>(cards.size())) + " " + placeName(rank) + "s";
        if (jokers == 1) s += ", one a joker";
        else if (jokers > 1) s += ", " + numberWord(jokers) + " of them jokers";
        return s;
    }
    if (as.size() != cards.size() || as.empty()) return listCards(cards);
    const int lo = *std::min_element(as.begin(), as.end()), hi = *std::max_element(as.begin(), as.end());
    std::string s = "the " + placeName(lo) + " to " + placeName(hi) + " of " + suitName(suit);
    if (jokers) {
        std::vector<int> stands;
        for (size_t i = 0; i < cards.size(); ++i)
            if (isJoker(cards[i])) stands.push_back(as[i]);
        std::sort(stands.begin(), stands.end());
        s += jokers == 1 ? " (a joker as the " : " (jokers as the ";
        for (size_t i = 0; i < stands.size(); ++i)
            s += (i ? (i + 1 == stands.size() ? " and " : ", ") : "") + placeName(stands[i]);
        s += ")";
    }
    return s;
}

} // namespace ct::rummy
