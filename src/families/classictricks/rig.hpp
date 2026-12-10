// Test seams for Black Maria, Knockout Whist, Pitch and Ninety-Nine: a match
// whose deal is set by hand, and its scores. Defined in each game's file;
// used only by tests/games. (The older trick games' seams are in
// families/tricks/rig.hpp.)
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"

namespace ct::classic {

struct Rig {
    int dealer = 0;
    std::vector<std::vector<Card>> hands; // per seat, as dealt (before any pass or bid)
    std::vector<int> scores;              // starting scores per seat (per side in a partnership)
    Card turnUp = kNoCard;                // Knockout Whist: the card that sets trumps
    int trump = -1;                       // Ninety-Nine: this deal's trump suit (-1: none)
    std::vector<bool> out;                // Knockout Whist: seats already knocked out
    int handNo = 1;                       // Knockout Whist: which hand of seven (1..7)
};

// Black Maria: scores per seat.
std::unique_ptr<Match> rigBlackMaria(const Setup& s, const Rig& r);
std::vector<int> blackMariaScores(const Match& m);

// Knockout Whist: tricks won this hand per seat, then 1/0 per seat for "still in".
std::unique_ptr<Match> rigKnockoutWhist(const Setup& s, const Rig& r);
std::vector<int> knockoutWhistState(const Match& m);

// Pitch: scores per seat (per side with partners).
std::unique_ptr<Match> rigPitch(const Setup& s, const Rig& r);
std::vector<int> pitchScores(const Match& m);

// Ninety-Nine: scores per seat.
std::unique_ptr<Match> rigNinetyNine(const Setup& s, const Rig& r);
std::vector<int> ninetyNineScores(const Match& m);

} // namespace ct::classic
