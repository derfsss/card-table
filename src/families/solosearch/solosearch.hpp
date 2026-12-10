// Computer players for the patiences built on the solitaire engine (Yukon,
// Canfield, Forty Thieves, Scorpion), at three levels:
// - Beginner: a move that looks better at once, often not the best one;
// - Normal: searches a few moves ahead (best first, a few dozen positions)
//   and makes the first move towards the best position it finds;
// - Expert: the same search, ten times as far (or shared out among the
//   first moves, where the game says that does better); once the player
//   knows the stock's cards, its search turns the stock too.
// A level moves only towards a position the game values higher than the one
// on the table, so it can't shuffle cards back and forth for ever; when
// nothing helps it turns the stock (if the game has one) and at last gives
// up. The search runs on the hidden copy, so a card it sees turned up is
// only a guess (the face-down cards were shuffled).
#pragma once
#include <memory>
#include <string>

#include "families/solitaire/solitaire.hpp"

namespace ct::solosearch {

using solitaire::Kind;
using solitaire::Pile;

class Searching : public solitaire::Solitaire {
public:
    Action aiAction(int seat, int level, tabletop::Rng& rng) const override;

protected:
    explicit Searching(const Setup& s) : Solitaire(s) {}

    // A copy of the game for looking ahead.
    virtual std::unique_ptr<Searching> copy() const = 0;
    // Does `over` build on `under` in a column (the game's rule, without
    // any wrap the game doesn't have)?
    virtual bool builds(Card under, Card over) const = 0;
    // What an empty column is worth to the computer player.
    virtual int emptyWorth() const { return 12; }
    // Can this card go up to a foundation now?
    virtual bool fitsFoundation(Card c) const;
    // A move up to a foundation that can't hurt: made at once.
    virtual bool safeUp(const Action& a) const;
    // How good the position is (higher is better).
    virtual int value() const;
    // How many actions without progress the waste may still be turned over
    // to go through the stock again (a stock with cards in it is always turned).
    virtual int stockPatience() const;
    virtual int searchBudget() const { return 400; }

    // The Normal player is the one the tutorial suggests moves with.
    Action think() const override { return choose(2, nullptr); }
    Action choose(int level, tabletop::Rng* rng) const;

    // Face-down cards outside the stock.
    int hiddenCards() const;
    int stockSize() const;
    std::string key() const;

    void doApply(const Action& a) override;
    // Rises with every card to a foundation, turned up, or played from the
    // stock or waste (the reserve's face-down cards count too, unlike the
    // engine's own measure).
    int advance() const;
    int bestAdvance_ = -1000, stale_ = 0; // actions since advance() last rose

    // Does the player know the stock's cards (seen on an earlier pass, or on
    // show)? Then they aren't shuffled for the computer player, and the
    // Expert's search may turn the stock.
    virtual bool stockKnown() const { return false; }
    void hideFrom(int seat, tabletop::Rng& rng) override;
    // Expert: share the search out among the first moves (each gets its own
    // look ahead) rather than one search from the position on the table.
    virtual bool splitRoot() const { return false; }

private:
    std::vector<Action> candidates(bool withStock) const;
    // Best first from `root`, at most `budget` positions: the best value
    // found (a win counts most), and the first move towards it.
    static int explore(const Searching& root, int budget, bool withStock, Action* first);
    bool search(int now, int budget, bool withStock, Action& out) const;
    bool searchEach(int now, int budget, Action& out) const;
    std::unique_ptr<Searching> lean() const;
};

} // namespace ct::solosearch
