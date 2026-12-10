// A small base for the simple patiences (Clock, Accordion, Golf, TriPeaks,
// Pyramid). The Solitaire base is built round moving cards from pile to
// pile and onto suit foundations; these games instead remove pairs, play to
// one waste pile, shift a row of piles or turn cards round a clock, so they
// share only the solo plumbing here: one seat, a game that ends by itself or
// by giving up (pressed twice), a move count, and computer players that get
// their level and their own random numbers.
#pragma once
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::patience {

// Action types: give up is 0 in every game; each game numbers its own from 1.
constexpr int kGiveUp = 0;
constexpr int kBtnGiveUp = 900;

// Ranks with the Ace low (1) and King 13.
inline int rk(Card c) { return lowRank(c); }
// One higher or lower, with or without King-Ace wrapping round.
inline bool nextTo(Card a, Card b, bool wrap) {
    const int d = rk(a) - rk(b);
    return d == 1 || d == -1 || (wrap && (d == 12 || d == -12));
}

class Patience : public Match {
public:
    std::vector<int> waitingOn() const override;
    bool isLegal(const Action& a) const override;
    std::vector<int> standings() const override { return {0}; }
    Action aiAction(int seat, int level, tabletop::Rng& rng) const override;
    std::vector<Action> legalActions(int seat) const override;

    bool won() const { return won_; }
    bool finished() const { return done_; }
    int moves() const { return moves_; }
    // Test only: replaces the cards in play with `piles`, each listed bottom
    // to top, in an order each game gives with its own override. Saves of a
    // match changed this way do not replay.
    virtual void testLayout(const std::vector<std::vector<Card>>& piles) { (void)piles; }

protected:
    explicit Patience(const Setup& s) : Match(s) {}

    void doApply(const Action& a) override;

    // ---- The game's rules ---------------------------------------------------
    // Is this action (not give up; seat 0, game not over) legal now?
    virtual bool legal(const Action& a) const = 0;
    // Every legal action other than giving up.
    virtual std::vector<Action> moveList() const = 0;
    // Makes the move (already checked), with its log line. Calls finish()
    // when the game ends.
    virtual void play(const Action& a) = 0;
    // The computer's move at level 1..3, made on a hidden copy.
    virtual Action think(int level, tabletop::Rng& rng) const = 0;
    // Whether a Give up button is offered (not in Clock, which has no choices).
    virtual bool canGiveUp() const { return true; }

    // Ends the game: logs the result.
    void finish(bool won);

    // ---- Screen helpers -------------------------------------------------------
    static bool givingUp(const std::vector<Pick>& sel) {
        return sel.size() == 1 && sel[0].kind == Pick::ButtonPick && sel[0].button == kBtnGiveUp;
    }
    // Adds the Give up button (or its confirmation) while the game is on.
    void addGiveUp(Scene& sc, const std::vector<Pick>& sel) const;
    // Handles a click on the Give up button: true if the click was that button.
    bool pickGiveUp(std::vector<Pick>& sel, const Pick& p, PickResult& r) const;
    // The prompt while Give up waits for its second click, or for a viewer
    // who isn't playing or a game that is over; empty otherwise.
    std::string standardPrompt(int viewer, const std::vector<Pick>& sel) const;

    // A legal action from the list, chosen at random (the Beginner's habit).
    static Action anyOf(const std::vector<Action>& v, tabletop::Rng& rng);

    bool done_ = false, won_ = false;
    int moves_ = 0;
};

} // namespace ct::patience
