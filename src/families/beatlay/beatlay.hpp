// Durak, Sevens and Spite and Malice (Shedding family; pagat's "beating",
// "layout" and "competitive patience" games): the test-only constructors
// that build a position by hand for the rule checks in tests/games/<id>.cpp.
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"

namespace ct::beatlay {

// Sevens: p.layout holds the cards already on the table (any order).
struct SevensPosition {
    std::vector<std::vector<Card>> hands; // per seat
    std::vector<Card> layout;
    int turn = 0;
    std::vector<int> scores; // penalty points or chips (empty: zeros)
    int pot = 0;             // chips in the pot
};
std::unique_ptr<Match> sevensAt(const Setup& s, const SevensPosition& p);

// Durak: a fresh bout about to start, p.attacker to lead against the next
// seat holding cards. p.stock: top is last; p.stock[0] is the trump card
// turned face up under it (empty stock: p.trump gives the trump suit).
struct DurakPosition {
    std::vector<std::vector<Card>> hands; // per seat
    std::vector<Card> stock;
    int trump = kHearts;
    int attacker = 0;
    std::vector<int> losses; // times each seat was the fool (empty: zeros)
};
std::unique_ptr<Match> durakAt(const Setup& s, const DurakPosition& p);

} // namespace ct::beatlay
