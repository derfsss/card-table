// A base for trick-taking games with players round a table: hands, the
// trick in play, the cards already played, quiet copies for computer
// players to search with, and the Expert's search (try each choice against
// guesses of the hidden cards, playing the hand out with the Normal player).
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"
#include "families/tricks/play.hpp"

namespace ct::tricks {

class TrickMatch : public Match {
protected:
    explicit TrickMatch(const Setup& s) : Match(s) {}

    // ---- For the Expert's search -----------------------------------------
    // The Normal player's action for a seat (used in play-outs).
    virtual Action normalAction(int seat, tabletop::Rng& rng) const = 0;
    // After a hand has been scored: how good it was for `seat` (its side's
    // gain less the others').
    virtual long long handValue(int seat) const = 0;

    // Averages each candidate over `sims` guesses of the hidden cards (the
    // same guesses for every candidate) and returns the best one.
    Action searchBest(int seat, const std::vector<Action>& cands, int sims, tabletop::Rng& rng) const;

    // say() and pause(), skipped in a search copy.
    void note(const std::string& text, int seat = -1) {
        if (!quiet_) say(text, seat);
    }
    void notePause(const std::string& text) {
        if (!quiet_) pause(text);
    }

    // Common state.
    std::vector<std::vector<Card>> hands_;
    std::vector<Play> trick_, lastTrick_;
    int lastWinner_ = -1, turn_ = 0;
    int handsDone_ = 0; // hands scored so far
    Mask played_ = 0;   // cards in finished tricks
    bool quiet_ = false;

    // The cards a seat cannot see the place of and that may still be played:
    // within `deck`, not in its hand, not played. (`known`: more cards it
    // knows are out of play, e.g. its own discard.)
    Mask unseenBy(int seat, Mask deck, Mask known = 0) const;

    // Tutorial help for a card play: what was led, what must be followed,
    // who is winning (and whether it is the partner), what trumps can do,
    // and a rule of thumb. `want`: +1 the seat wants tricks, -1 it doesn't.
    std::string playHelp(int seat, const std::vector<Card>& legal, const TrickRules& r, int partner, int want) const;
    // "hearts"
    static std::string suitWord(int suit);

    // Known voids: bit s of voids_[seat] is set once the seat failed to
    // follow (effective) suit s. Games call noteFollow() for each card played.
    std::vector<int> voids_;
    void noteFollow(int seat, Card c, const TrickRules& r);
    // hideFrom's shuffle: slots[s] are the cards of seat s hidden from the
    // viewer. Shuffles them among all the slots, keeping (when it can) each
    // seat's known voids: a hidden card goes only where it could be.
    void shuffleHidden(std::vector<std::vector<Card*>>& slots, const TrickRules& r, tabletop::Rng& rng) const;

    // Tricks each seat has won in the whole game, and standings for a
    // partnership game (seats s and s+2): the winning side first, and
    // within each side the partner who won more tricks first.
    std::vector<int> gameTricks_ = std::vector<int>(kMaxSeats, 0);
    std::vector<int> teamStandings(int winner) const;

    // A list for log lines: "the Ace of Spades, the 2 of Hearts and ..."
    static std::string listCards(const std::vector<Card>& cs);
};

// addCentre for six or more seats, where cards placed towards their players
// would pile on each other: the others' cards in a row (in seat order from
// the viewer's left), the viewer's below the middle. Zone ids as addCentre.
void addCentreRow(Scene& sc, int viewer, int seats, const std::vector<Play>& plays, int glowSeat);

// "Ada and Cleo"
std::string pairName(const Match& m, int a, int b);

} // namespace ct::tricks
