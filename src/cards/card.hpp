// Playing cards. A card is a small int: suit * 13 + (rank - 2) for the 52
// standard cards (ranks 2..14, ace high), then the jokers. Games with two
// packs simply hold two of each value.
#pragma once
#include <string>
#include <vector>

namespace ct {

using Card = int;
constexpr Card kNoCard = -1;
constexpr Card kJoker = 52;   // both jokers have this value
constexpr int kAce = 14, kKing = 13, kQueen = 12, kJack = 11;

enum Suit { kClubs = 0, kDiamonds = 1, kHearts = 2, kSpades = 3 };
constexpr int kSuits = 4;

constexpr Card makeCard(int suit, int rank) { return suit * 13 + (rank - 2); }
constexpr int suitOf(Card c) { return c >= 0 && c < 52 ? c / 13 : -1; }
constexpr int rankOf(Card c) { return c >= 0 && c < 52 ? c % 13 + 2 : 0; }
constexpr bool isJoker(Card c) { return c == kJoker; }
constexpr bool isRed(Card c) { return suitOf(c) == kDiamonds || suitOf(c) == kHearts; }
// Ace counted low (1) for games where it is: A,2..K.
constexpr int lowRank(Card c) { return rankOf(c) == kAce ? 1 : rankOf(c); }

// 52 cards in a fixed order (packs times), plus jokers.
std::vector<Card> makeDeck(int packs = 1, int jokers = 0);

const char* suitName(int suit);        // "Spades"
const char* rankName(int rank);        // "Queen", "10", "Ace"
std::string cardName(Card c);          // "Queen of Spades", "Joker"
std::string shortName(Card c);         // "QS", "10H", "Jo"

} // namespace ct
