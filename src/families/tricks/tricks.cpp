#include "families/tricks/tricks.hpp"

namespace ct::tricks {

int winningIndex(const std::vector<Play>& trick, const TrickRules& r) {
    if (trick.empty()) return -1;
    const int led = r.suit(trick[0].second);
    int best = 0;
    for (int i = 1; i < static_cast<int>(trick.size()); ++i) {
        const Card c = trick[static_cast<size_t>(i)].second, b = trick[static_cast<size_t>(best)].second;
        const int cs = r.suit(c), bs = r.suit(b);
        const bool cTrump = r.trump >= 0 && cs == r.trump, bTrump = r.trump >= 0 && bs == r.trump;
        if (cTrump && !bTrump) best = i;
        else if (cTrump == bTrump && cs == bs && (cs == led || cTrump) && r.power(c) > r.power(b)) best = i;
    }
    return best;
}

int winner(const std::vector<Play>& trick, const TrickRules& r) {
    const int i = winningIndex(trick, r);
    return i < 0 ? -1 : trick[static_cast<size_t>(i)].first;
}

bool hasSuit(const std::vector<Card>& hand, int suit, const TrickRules& r) {
    for (Card c : hand)
        if (r.suit(c) == suit) return true;
    return false;
}

std::vector<Card> mayFollow(const std::vector<Card>& hand, int ledSuit, const TrickRules& r) {
    if (ledSuit < 0 || !hasSuit(hand, ledSuit, r)) return hand;
    std::vector<Card> v;
    for (Card c : hand)
        if (r.suit(c) == ledSuit) v.push_back(c);
    return v;
}

} // namespace ct::tricks
