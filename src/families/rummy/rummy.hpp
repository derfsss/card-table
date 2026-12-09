// The rummy family: sets and runs of natural cards, the least-deadwood
// arrangement of a hand, and laying out many melds on the table. Gin Rummy,
// Rummy 500 and Canasta build on this. No wild cards here: the games that
// have them (Rummy 500's jokers, Canasta's twos and jokers) check those
// themselves.
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"

namespace ct::rummy {

// A card's place in a run: 2..13 for the plain ranks, the ace 1 (low) or 14 (high).
// Card points for Gin Rummy: ace 1, pips at face value, pictures 10.
int ginValue(Card c);

// 3 or 4 natural cards of one rank (all different suits when distinctSuits,
// which matters only with two packs).
bool isSet(const std::vector<Card>& cards, bool distinctSuits = false);
// 3 or more natural cards of one suit in sequence. The ace is low (A-2-3);
// with aceHigh it may instead be high (Q-K-A), never both (no K-A-2).
bool isRun(const std::vector<Card>& cards, bool aceHigh = false);
bool isMeld(const std::vector<Card>& cards, bool aceHigh = false, bool distinctSuits = false);

// The cards of a run in order (ace placed low or high as it fits), or of a set by suit.
std::vector<Card> meldOrder(const std::vector<Card>& meld, bool aceHigh = false);

// Every set and run that can be made from the hand, as hand indices.
std::vector<std::vector<int>> allMelds(const std::vector<Card>& hand, bool aceHigh = false, bool distinctSuits = false);

using ValueFn = int (*)(Card);

struct Arrangement {
    std::vector<std::vector<Card>> melds; // each in meldOrder
    std::vector<Card> deadwood;           // low to high
    int value = 0;                        // the deadwood's points
};
// The arrangement of the hand into separate sets and runs that leaves the
// least deadwood (by `value`). Exact for hands up to ~20 cards; bigger
// hands stop searching after `budget` steps and return the best found.
Arrangement bestArrangement(const std::vector<Card>& hand, ValueFn value, bool aceHigh = false,
                            bool distinctSuits = false, long budget = 200000);

// Meld layout: places boxes of n cards (an overlapped fan, or a pile when
// pile[i]) in rows inside the rectangle, at the largest scale (maxScale down
// to minScale) at which they all fit. Each box gets `labelH` pixels above it.
struct Placed {
    float x = 0, y = 0, w = 0;
};
constexpr float kMeldStep = 0.42f; // a fanned meld card shows this much of its width
float meldWidth(int n, float scale, bool pile = false);
float packMelds(const std::vector<int>& counts, const std::vector<bool>& pile, float x, float y, float w, float h,
                std::vector<Placed>& out, float maxScale = 0.6f, float minScale = 0.3f, float labelH = 0);
// A fanned meld zone at a placed position.
Zone meldZone(int id, const std::vector<Card>& cards, const Placed& p, float scale);

// A view mode for a hand (the "Sort" button): 0 by suit, 1 by rank.
std::vector<Card> sortedByRank(const std::vector<Card>& hand, bool aceHigh = true);

std::string listCards(const std::vector<Card>& cs);

// ---- Test hooks --------------------------------------------------------------
// A position to start a game from (tests): the first hand uses these cards
// instead of a shuffle; later hands are shuffled as usual.
struct TestDeal {
    int dealer = 0;
    std::vector<std::vector<Card>> hands;
    std::vector<Card> discard; // bottom first
    std::vector<Card> stock;   // back() is the top card
    std::vector<int> scores;   // per seat (Gin, Rummy 500) or per side (Canasta); empty: zeros
};
std::unique_ptr<Match> makeGinRummyTest(const Setup& s, const TestDeal& d);
std::unique_ptr<Match> makeRummy500Test(const Setup& s, const TestDeal& d);
std::unique_ptr<Match> makeCanastaTest(const Setup& s, const TestDeal& d);
// The running score of a seat (Gin, Rummy 500) or a side (Canasta: the
// side of that seat). 0 for another game.
int ginTestScore(const Match& m, int seat);
int rummy500TestScore(const Match& m, int seat);
int canastaTestScore(const Match& m, int seat);

} // namespace ct::rummy
