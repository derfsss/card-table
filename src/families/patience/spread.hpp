// A spread of overlapping cards (Golf's columns, TriPeaks' peaks, the
// Pyramid): each place holds one card, which is free to play once every
// card overlapping it has gone. Also the shared base of Golf and TriPeaks:
// play a free card onto the waste pile when it is one higher or lower than
// the waste card, or turn the next card from the stock.
#pragma once
#include <string>
#include <vector>

#include "families/patience/patience.hpp"

namespace ct::patience {

struct Slot {
    Card card = kNoCard;
    bool up = true;          // face up
    bool gone = false;       // played off
    float x = 0, y = 0;      // top-left on the screen
    std::vector<int> over;   // the places that overlap this one
};

// Is place i still there and not overlapped by any card still there?
bool isFree(const std::vector<Slot>& s, int i);
// Turns face up every face-down card that is now free; returns how many.
int turnUpFree(std::vector<Slot>& s);
// How many cards are still in the spread.
int cardsLeft(const std::vector<Slot>& s);
// Zones for the cards still there (ids from 0, the place's index), in order,
// so that later places (drawn on top) are hit first. selected(i) raises a
// card; playable(i) false greys a free card out; covered and face-down
// cards are greyed.
template <class Sel, class Play>
void addSlotZones(Scene& sc, const std::vector<Slot>& s, Sel selected, Play playable, int glow = -1) {
    for (size_t i = 0; i < s.size(); ++i) {
        const Slot& sl = s[i];
        if (sl.gone) continue;
        const int p = static_cast<int>(i);
        Zone z;
        z.id = p;
        z.lay = Lay::Pile;
        z.x = sl.x;
        z.y = sl.y;
        SceneCard c;
        c.up = sl.up;
        c.card = sl.up ? sl.card : kNoCard;
        c.down = !sl.up;
        const bool free = isFree(s, p);
        c.dim = !sl.up || !free || !playable(p);
        c.sel = selected(p);
        c.glow = p == glow;
        z.cards.push_back(c);
        sc.zones.push_back(z);
    }
}

// ---- Golf and TriPeaks ------------------------------------------------------

// Actions: {kPlay, 0, {place}}, {kTurn, 0}.
constexpr int kPlay = 1, kTurnStock = 2;
constexpr int kStockZone = 200, kWasteZone = 201;

class Chain : public Patience {
public:
    std::string resultText() const override;
    Scene scene(int viewer, const std::vector<Pick>& sel) const override;
    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override;
    std::string tutorialHelp(int seat) const override;

    // Test only: the spread's cards (one per place, in place order; kNoCard
    // for a place already played), then the waste (top last), then the
    // stock (top last).
    void testLayout(const std::vector<std::vector<Card>>& piles) override;

    const std::vector<Slot>& slots() const { return slots_; }
    int stockLeft() const { return static_cast<int>(stock_.size()); }
    Card wasteTop() const { return waste_.empty() ? kNoCard : waste_.back(); }

protected:
    explicit Chain(const Setup& s) : Patience(s) {}

    bool legal(const Action& a) const override;
    std::vector<Action> moveList() const override;
    void play(const Action& a) override;
    Action think(int level, tabletop::Rng& rng) const override;
    void hideFrom(int seat, tabletop::Rng& rng) override;

    // ---- The game's rules ---------------------------------------------------
    virtual bool wrap() const = 0;
    // May anything go on this waste card? (Golf: not on a King.)
    virtual bool takes(Card /*wasteTop*/) const { return true; }
    // Scoring hooks: a card played from the spread (with its place in the
    // streak, from 1), a card turned from the stock, the spread cleared.
    virtual void onPlay(int /*slot*/, int /*streak*/) {}
    virtual void onTurn() {}
    // The deal is over (cleared: the spread is empty). The game calls
    // finish(), or deals again (Golf's next hole).
    virtual void dealOver(bool cleared) = 0;
    // Words.
    virtual std::string scoreLine() const { return ""; } // for the sidebar and prompt
    virtual std::string tip() const = 0;

    // Deals the spread's places (already laid out) from the deck, turns one
    // card to the waste and leaves the rest as the stock.
    void dealFrom(std::vector<Card>& deck);
    bool fits(Card c) const { return !waste_.empty() && takes(waste_.back()) && nextTo(c, waste_.back(), wrap()); }
    bool dealDone() const; // nothing left to do: spread empty, or no play and no stock

    std::vector<Slot> slots_;
    std::vector<Card> stock_, waste_; // top cards last
    int streak_ = 0;                  // cards played since the stock was last turned
    int lastSlot_ = -1;
    float stockX_ = 0, stockY_ = 0;   // the stock; the waste is to its right

private:
    static constexpr int kRollouts = 12;
    // The Normal player's liking for playing place i: the cards it frees
    // and the cards that could follow it.
    int normalScore(const std::vector<Slot>& s, int i) const;
    // Plays a position out to the end the Normal way; returns its worth
    // (cards cleared, and more for clearing them all).
    int rollout(std::vector<Slot>& s, std::vector<Card>& stock, Card top) const;
};

} // namespace ct::patience
