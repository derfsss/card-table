// Scene-building helpers shared by the games with players round a table:
// the viewer's hand at the bottom, everyone else's (face down, small) round
// the edge, cards played to the middle, and name plates.
#pragma once
#include <functional>

#include "cards/match.hpp"

namespace ct {

// Zone ids the helpers use. Games use their own ids below 1000.
constexpr int kZoneHand = 1000;      // the viewer's hand
constexpr int kZoneOpponent = 1100;  // + seat: another player's hand
constexpr int kZoneCentre = 1200;    // + seat: the card a seat played to the middle

// Display order for a hand: suits alternate colour (clubs, diamonds,
// spades, hearts), ranks low to high within a suit, jokers last.
std::vector<Card> sortedHand(const std::vector<Card>& hand, int ace = kAce);
// The order of the given suits when a game wants trumps at the right, etc.
std::vector<Card> sortedBySuits(const std::vector<Card>& hand, const int suitOrder[4], bool aceHigh = true);

// The viewer's hand, fanned across the bottom. `shown` is the display order
// (pick indices refer to it). playable(c) false greys a card out; selected
// cards are raised.
Zone handZone(const std::vector<Card>& shown, const std::function<bool(Card)>& playable,
              const std::vector<Pick>& sel, float maxWidth = 900);

// The other seats' hands, face down and small, with name plates for every
// seat. counts[s] is how many cards seat s holds; line2[s] is shown under
// the name. Seat `viewer` gets a plate above its hand. viewer may be -1
// (a spectator: seat 0's place is at the bottom).
void addTable(Scene& sc, int viewer, int seats, const std::vector<int>& counts,
              const std::vector<std::string>& line2, const std::vector<int>& active);

// The cards in the middle, one per seat, placed towards their players.
// plays: (seat, card) in play order; glowSeat's card is highlighted.
void addCentre(Scene& sc, int viewer, int seats, const std::vector<std::pair<int, Card>>& plays, int glowSeat = -1);

// True if the selection holds this card pick.
bool isSelected(const std::vector<Pick>& sel, int zone, int index);
// Toggle a card pick in the selection, allowing at most `max` cards.
void toggle(std::vector<Pick>& sel, const Pick& p, size_t max);
// The cards of the selected picks in a zone, given the zone's shown order.
std::vector<Card> selectedCards(const std::vector<Pick>& sel, int zone, const std::vector<Card>& shown);

// Removes one copy of each card from a hand; false (hand unchanged) if any is missing.
bool removeCards(std::vector<Card>& hand, const std::vector<Card>& cards);
bool hasCard(const std::vector<Card>& hand, Card c);
bool hasAll(const std::vector<Card>& hand, const std::vector<Card>& cards);

} // namespace ct
