// The trick-taking family: following suit, trumps and who wins a trick.
// Hearts, Spades, Oh Hell, Whist and Euchre build on this.
#pragma once
#include <utility>
#include <vector>

#include "cards/card.hpp"

namespace ct::tricks {

using Play = std::pair<int, Card>; // (seat, card)

struct TrickRules {
    int trump = -1; // trump suit, -1 for none
    // The suit a card belongs to for following and trumping (Euchre's left
    // bower belongs to the trump suit). nullptr: its printed suit.
    int (*suitFn)(Card c, int trump) = nullptr;
    // A card's strength within its (effective) suit; higher wins. nullptr: rank.
    int (*powerFn)(Card c, int trump) = nullptr;

    int suit(Card c) const { return suitFn ? suitFn(c, trump) : suitOf(c); }
    int power(Card c) const { return powerFn ? powerFn(c, trump) : rankOf(c); }
};

// The seat whose card wins the trick: the highest trump, or else the
// highest card of the suit led.
int winner(const std::vector<Play>& trick, const TrickRules& r);
// The index in `trick` of the winning card so far.
int winningIndex(const std::vector<Play>& trick, const TrickRules& r);
// Cards in `hand` that may be played to a trick led with `ledSuit` (-1: leading,
// anything goes): the led suit if the hand has any, otherwise anything.
std::vector<Card> mayFollow(const std::vector<Card>& hand, int ledSuit, const TrickRules& r);
bool hasSuit(const std::vector<Card>& hand, int suit, const TrickRules& r);

} // namespace ct::tricks
