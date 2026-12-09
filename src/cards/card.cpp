#include "cards/card.hpp"

namespace ct {

std::vector<Card> makeDeck(int packs, int jokers) {
    std::vector<Card> d;
    for (int p = 0; p < packs; ++p)
        for (Card c = 0; c < 52; ++c) d.push_back(c);
    for (int j = 0; j < jokers; ++j) d.push_back(kJoker);
    return d;
}

const char* suitName(int suit) {
    static const char* n[] = {"Clubs", "Diamonds", "Hearts", "Spades"};
    return suit >= 0 && suit < 4 ? n[suit] : "?";
}

const char* rankName(int rank) {
    static const char* n[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "Jack", "Queen", "King", "Ace"};
    if (rank == 1) return "Ace";
    return rank >= 2 && rank <= 14 ? n[rank - 2] : "?";
}

std::string cardName(Card c) {
    if (isJoker(c)) return "Joker";
    if (c < 0 || c >= 52) return "?";
    return std::string(rankName(rankOf(c))) + " of " + suitName(suitOf(c));
}

std::string shortName(Card c) {
    if (isJoker(c)) return "Jo";
    if (c < 0 || c >= 52) return "?";
    static const char* r[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
    static const char s[] = {'C', 'D', 'H', 'S'};
    return std::string(r[rankOf(c) - 2]) + s[suitOf(c)];
}

} // namespace ct
