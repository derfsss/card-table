// The shedding and party family: Crazy Eights, Go Fish, Cheat and President.
// Small helpers they share, and the test-only constructors that build a
// position by hand for the rule checks in tests/games/<id>.cpp.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::shedding {

// "Seven of Hearts, Two of Clubs and Joker".
std::string listCards(const std::vector<Card>& cs);
// "Ace", "Seven" ... and plurals "Aces", "Sixes"; rank 2..14 (15: Joker).
std::string rankWord(int rank);
std::string rankPlural(int rank);
// "a Seven", "three Kings".
std::string countOf(int n, int rank);

// Binomial coefficient (0 when k is out of range). Exact up to n = 60.
long long choose(int n, int k);
// Chance, in thousandths, that h cards drawn at random from a pool of
// `pool` cards holding `good` good ones include at least k good ones.
int chanceAtLeast(int pool, int good, int h, int k);
// The same for exactly k good ones.
int chanceExactly(int pool, int good, int h, int k);

// A position set up by hand, for tests. Each game uses the fields it needs.
struct Position {
    std::vector<std::vector<Card>> hands; // per seat
    std::vector<Card> stock;              // Crazy Eights / Go Fish: top is last
    std::vector<Card> pile;               // discard pile / Cheat pile: top is last
    int turn = 0;                         // the seat to act
    int suit = -1;                        // Crazy Eights: the suit to follow (after an eight)
    int rank = 0;                         // Cheat: the rank to call now
    std::vector<int> scores;              // running scores (empty: zeros)
};

// Test-only constructors (the match starts from `p` instead of a deal).
std::unique_ptr<Match> crazyEightsAt(const Setup& s, const Position& p);
std::unique_ptr<Match> goFishAt(const Setup& s, const Position& p);
std::unique_ptr<Match> cheatAt(const Setup& s, const Position& p);
// President: p.turn leads a fresh trick; p.scores the running points.
std::unique_ptr<Match> presidentAt(const Setup& s, const Position& p);

} // namespace ct::shedding
