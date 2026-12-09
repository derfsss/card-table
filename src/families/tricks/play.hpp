// Card play for computer players in trick-taking games: a heuristic that
// knows whether the seat wants this trick or not, leads from strength,
// wins cheaply, ducks, trumps when void and leaves tricks its partner has
// won. Spades, Oh Hell, Whist and Euchre use it (their Normal players, and
// the play-outs their Expert players search with).
#pragma once
#include <cstdint>
#include <vector>

#include "cards/card.hpp"
#include "families/tricks/tricks.hpp"
#include "tabletop/rng.hpp"

namespace ct::tricks {

// A set of the 52 standard cards.
using Mask = std::uint64_t;
constexpr Mask bit(Card c) { return c >= 0 && c < 52 ? Mask(1) << c : 0; }
Mask maskOf(const std::vector<Card>& cards);
inline bool inMask(Mask m, Card c) { return (m & bit(c)) != 0; }

struct PlayView {
    const std::vector<Card>* hand = nullptr; // the seat's whole hand
    std::vector<Card> legal;                 // what it may play now
    const std::vector<Play>* trick = nullptr;
    TrickRules rules;
    int seat = 0;
    int partner = -1;   // -1: none (or a partner to be overtaken, e.g. a nil bidder)
    int inTrick = 4;    // how many cards this trick will have
    Mask unseen = 0;    // cards that someone else may still play
};

// want: +1 to win this trick, -1 to lose it. level 1 plays simply.
Card choosePlay(const PlayView& v, int want, int level, tabletop::Rng& rng);

// No unseen card of the same (effective) suit beats it.
bool isMaster(Card c, Mask unseen, const TrickRules& r);
// Would the seat be winning the trick after playing c?
bool wouldWin(const std::vector<Play>& trick, int seat, Card c, const TrickRules& r);
// Strength across suits: trumps above everything else.
int strength(Card c, const TrickRules& r);

// Rough count of tricks a hand will take with the given trump (-1: none),
// in tenths. players: how many hands share the deck (cards beyond the
// hands are not dealt).
int estimateTricks10(const std::vector<Card>& hand, int trump, int players);

} // namespace ct::tricks
