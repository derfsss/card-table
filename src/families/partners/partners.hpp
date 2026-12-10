// Test seams for the four-player partnership auction games (Pinochle,
// Contract Bridge): a match whose deal is set by hand, and its scores.
// Defined in each game's file; used only by tests/games.
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"
#include "families/tricks/rig.hpp"

namespace ct::partners {

// Pinochle: Rig.hands are 12 cards each (duplicates allowed), Rig.scores
// the starting score per side. Returns {score0, score1}.
std::unique_ptr<Match> rigPinochle(const Setup& s, const tricks::Rig& r);
std::vector<int> pinochleScores(const Match& m);
// Pinochle: a hand's meld in points with `trump` as trumps.
int pinochleMeld(const std::vector<Card>& hand, int trump, bool extraMarriages = true);

// Bridge: Rig.hands are 13 cards each; Rig.scores (optional) are
// {below0, below1, above0, above1, games0, games1}. Returns the same six.
std::unique_ptr<Match> rigBridge(const Setup& s, const tricks::Rig& r);
std::vector<int> bridgeScores(const Match& m);
// Bridge scoring of one contract, for the tests: points to the declaring
// side (negative: to the defenders). level 1..7, strain 0..3 suits, 4 NT;
// doubled 0, 1 or 2; tricks = tricks the declarers won. Below-the-line
// points are returned in *below (0 when the contract fails).
int bridgeContractScore(int level, int strain, int doubled, bool vulnerable, int tricks, int* below);

} // namespace ct::partners
