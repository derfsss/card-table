#include "families/shedding/shedding.hpp"

namespace ct::shedding {

std::string listCards(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
    return s;
}

std::string rankWord(int rank) {
    static const char* const w[] = {"Two", "Three", "Four", "Five", "Six", "Seven", "Eight",
                                    "Nine", "Ten", "Jack", "Queen", "King", "Ace", "Joker"};
    return rank >= 2 && rank <= 15 ? w[rank - 2] : "?";
}

std::string rankPlural(int rank) { return rank == 6 ? "Sixes" : rankWord(rank) + "s"; }

std::string countOf(int n, int rank) {
    static const char* const num[] = {"no", "a", "two", "three", "four", "five", "six", "seven", "eight"};
    if (n == 1) return std::string(rank == kAce || rank == 8 ? "an " : "a ") + rankWord(rank);
    return (n >= 0 && n <= 8 ? std::string(num[n]) : std::to_string(n)) + " " + rankPlural(rank);
}

long long choose(int n, int k) {
    if (k < 0 || n < 0 || k > n) return 0;
    if (k > n - k) k = n - k;
    long long r = 1;
    for (int i = 1; i <= k; ++i) r = r * (n - k + i) / i; // exact at every step
    return r;
}

int chanceAtLeast(int pool, int good, int h, int k) {
    if (k <= 0) return 1000;
    if (h > pool) h = pool;
    const long long all = choose(pool, h);
    if (all <= 0) return 0;
    long long hit = 0;
    for (int j = k; j <= good && j <= h; ++j) hit += choose(good, j) * choose(pool - good, h - j);
    // all <= C(60,30) ~ 1.2e17 would overflow * 1000; pools here are at most 54.
    return static_cast<int>(hit * 1000 / all);
}

int chanceExactly(int pool, int good, int h, int k) {
    if (h > pool) h = pool;
    const long long all = choose(pool, h);
    if (all <= 0 || k < 0) return 0;
    return static_cast<int>(choose(good, k) * choose(pool - good, h - k) * 1000 / all);
}

} // namespace ct::shedding
