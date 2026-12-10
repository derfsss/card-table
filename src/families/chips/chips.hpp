// The pub and casino family's chip games: Blackjack and Texas Hold'em.
// Chips are plain integers. Small helpers both games use, and the
// test-only constructors that build a position by hand for the rule checks
// in tests/games/<id>.cpp.
// The poker games (Hold'em, Omaha, Stud, Draw) share their engine in
// families/poker/poker.hpp.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::chips {

// "1 chip", "250 chips".
std::string chipsText(int n);
// "Ace of Spades, Ten of Hearts and Two of Clubs".
std::string listCards(const std::vector<Card>& cs);

// Final placing by chips, most first. Seats that went broke are placed by
// when they went out (later is better); outOrder lists them, first out
// first. Ties keep seat order.
std::vector<int> standingsByChips(const std::vector<int>& chips, const std::vector<int>& outOrder);
// The one-line result: "A wins with 1450 chips!" (or a shared lead).
std::string resultByChips(const Match& m, const std::vector<int>& chips, const std::vector<int>& outOrder);

// ---- Test-only positions ------------------------------------------------------

// Blackjack: the next round starts with these chips (empty: 1000 each),
// and the shoe deals `next` first, in order (front first), then the rest
// of a freshly shuffled shoe. `round` is the round about to be played.
struct BlackjackPosition {
    std::vector<int> chips;
    std::vector<Card> next;
    int round = 1;
};
std::unique_ptr<Match> blackjackAt(const Setup& s, const BlackjackPosition& p);

// Texas Hold'em: a hand dealt by hand. holes[s] is seat s's two cards
// (empty for a seat with no chips); board the five community cards in the
// order they come; the blinds are posted at once.
struct HoldemPosition {
    std::vector<int> chips;   // empty: 1000 each
    std::vector<std::vector<Card>> holes;
    std::vector<Card> board;
    int dealer = 0;           // the button
    int hand = 1;             // the hand number (for rising blinds)
};
std::unique_ptr<Match> holdemAt(const Setup& s, const HoldemPosition& p);

} // namespace ct::chips
