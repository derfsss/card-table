// Test seams for the trick-taking games: a match whose deal is set by hand,
// and its scores. Defined in each game's file; used only by tests/games.
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"

namespace ct::tricks {

struct Rig {
    int dealer = 0;
    std::vector<std::vector<Card>> hands; // per seat, as dealt (before any exchange)
    Card turnUp = kNoCard;                // Oh Hell / Whist trump card, Euchre up-card
    std::vector<int> scores;              // starting scores: per team (Spades, Whist, Euchre) or seat (Oh Hell)
    std::vector<int> bags;                // Spades: starting bags per team
    int handSize = 0;                     // Oh Hell: the hand's size (0: hands[0].size())
};

// Spades: scores and bags per team {score0, score1, bags0, bags1}.
std::unique_ptr<Match> rigSpades(const Setup& s, const Rig& r);
std::vector<int> spadesScores(const Match& m);

// Oh Hell: scores per seat.
std::unique_ptr<Match> rigOhHell(const Setup& s, const Rig& r);
std::vector<int> ohHellScores(const Match& m);

// Whist: {score0, score1, games0, games1}.
std::unique_ptr<Match> rigWhist(const Setup& s, const Rig& r);
std::vector<int> whistScores(const Match& m);

// Euchre: {score0, score1}.
std::unique_ptr<Match> rigEuchre(const Setup& s, const Rig& r);
std::vector<int> euchreScores(const Match& m);

} // namespace ct::tricks
