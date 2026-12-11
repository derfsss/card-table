// The family games: Old Maid, Beggar My Neighbour, War and Casino.
// Small helpers they share, and the test-only constructors that build a
// position by hand for the rule checks in tests/games/<id>.cpp.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::family {

// "Seven of Hearts, Two of Clubs and Ace of Spades".
std::string listCards(const std::vector<Card>& cs);
// "A, B and C".
std::string listNames(const Match& m, const std::vector<int>& seats);
// "1 card", "2 cards".
std::string cardCount(int n);
// The result box's score for a player who went out: "went out 1st", "went out 2nd".
std::string wentOut(int order);

// A position set up by hand, for tests. Each game uses the fields it needs.
struct Position {
    // Old Maid: each hand, in its offered (face-down) order.
    // War, Beggar My Neighbour: each seat's face-down pile, top card first.
    // Casino: each hand.
    std::vector<std::vector<Card>> hands;
    std::vector<Card> table;  // Beggar: the centre pile (bottom first). Casino: loose cards on the table.
    std::vector<Card> stock;  // Casino: the cards still to deal (next first)
    int turn = 0;             // the seat to act
    int owed = 0;             // Beggar: cards still to pay (0: none)
    int payee = -1;           // Beggar: who played the last court card or Ace
};

// Test-only constructors (the match starts from `p` instead of a deal).
std::unique_ptr<Match> oldMaidAt(const Setup& s, const Position& p);
std::unique_ptr<Match> warAt(const Setup& s, const Position& p);
std::unique_ptr<Match> beggarAt(const Setup& s, const Position& p);
std::unique_ptr<Match> casinoAt(const Setup& s, const Position& p);

// ---- The pile games (War, Beggar My Neighbour) -----------------------------
// Each seat keeps a face-down pile and turns the top card. Nobody may look at
// their own pile, so every pile is drawn face down, the viewer's too. The
// owner's top card still rides in its own scene, face down: the computer
// players' hidden copies keep each seat's own top card in place (with no
// decisions to make, it changes nothing), and that is what lets the hidden
// copies differ from seat to seat.

// Where a seat's pile goes for this viewer, with its name plate above or
// beside it, and where its played cards go towards the centre.
struct PileSpot {
    float px, py;   // the pile's top-left
    float tx, ty;   // the name plate's centre
    float cx, cy;   // the top-left of the cards it plays to the middle
    int side;       // 0 bottom, 1 left, 2 top, 3 right
};
PileSpot pileSpot(int seat, int viewer, int seats);

// A seat's pile as a zone: face down for everyone (the owner's scene holds
// the top card's value, still face down).
Zone pileZone(int id, const std::vector<Card>& pile, bool ownerViews, const PileSpot& sp, const std::string& label);

} // namespace ct::family
