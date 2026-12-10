#include "families/chips/chips.hpp"

#include <algorithm>

namespace ct::chips {

std::string chipsText(int n) { return std::to_string(n) + (n == 1 ? " chip" : " chips"); }

std::string listCards(const std::vector<Card>& cs) {
    std::string s;
    for (size_t i = 0; i < cs.size(); ++i) s += (i ? (i + 1 == cs.size() ? " and " : ", ") : "") + cardName(cs[i]);
    return s;
}

std::vector<int> standingsByChips(const std::vector<int>& chips, const std::vector<int>& outOrder) {
    const int n = static_cast<int>(chips.size());
    auto outAt = [&](int s) {
        for (size_t i = 0; i < outOrder.size(); ++i)
            if (outOrder[i] == s) return static_cast<int>(i);
        return n + 1; // never out
    };
    std::vector<int> order(static_cast<size_t>(n));
    for (int s = 0; s < n; ++s) order[static_cast<size_t>(s)] = s;
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const int ca = chips[static_cast<size_t>(a)], cb = chips[static_cast<size_t>(b)];
        if (ca != cb) return ca > cb;
        return outAt(a) > outAt(b);
    });
    return order;
}

std::string resultByChips(const Match& m, const std::vector<int>& chips, const std::vector<int>& outOrder) {
    const auto st = standingsByChips(chips, outOrder);
    if (st.empty()) return "";
    const int top = chips[static_cast<size_t>(st[0])];
    int tied = 0;
    for (int c : chips) tied += c == top;
    if (tied > 1 && top > 0) return "A shared lead with " + chipsText(top) + "; " + m.seatName(st[0]) + " is placed first.";
    return m.seatName(st[0]) + " wins with " + chipsText(top) + "!";
}

} // namespace ct::chips
