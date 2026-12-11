// The poker family's shared engine: Texas Hold'em, Omaha, Seven-Card Stud
// and Five-Card Draw. Hand values, the betting (no limit, pot limit, fixed
// limit; blinds, antes, a bring-in), side pots and the showdown, the name
// plates and betting buttons, and the computer players' shared parts (a
// partial shuffle for Monte Carlo trials, the board games' equity, and an
// equity-against-price decision). Each game adds its own deal, streets,
// screen, tutorial and computer players.
#pragma once
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "cards/match.hpp"
#include "families/chips/chips.hpp"

namespace ct::poker {

using chips::chipsText;
using chips::listCards;

template <class T> T& at(std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }
template <class T> const T& at(const std::vector<T>& v, int i) { return v[static_cast<size_t>(i)]; }

// ---- Hand values ----------------------------------------------------------------

enum Category { kHigh, kPair, kTwoPair, kTrips, kStraight, kFlush, kFullHouse, kQuads, kStraightFlush };

// The value of the best five of n cards (any n up to 8): the category, then
// up to five ranks that break ties, highest first. Bigger is better. With
// fewer than five cards only pairs, three and four of a kind count (a stud
// player's cards showing).
int handValue(const Card* cs, int n);
int categoryOf(int v);
int rankAt(int v, int i); // i = 0: the first tie-breaker
std::string rankWord(int r);   // "Seven"
std::string rankPlural(int r); // "Sixes"
std::string handName(int v);   // "a full house, Kings full of Fives"
// The best five of the hole cards and the board together (at most 8 cards).
int bestOf(const std::vector<Card>& hole, const std::vector<Card>& board);
// Omaha: the best hand using exactly two of the hole cards and three of the
// board. With fewer than three board cards: the best two hole cards alone.
int bestOmaha(const std::vector<Card>& hole, const std::vector<Card>& board);
// The showdown box: `lit` is the best five of `own` and `shared` (Omaha: two
// own and three shared), the own ones first, each group with the cards that
// make the rank first; `rest` the cards not used, own ones first. ownUsed:
// how many of the five are own cards. Returns the hand's value.
int scoringCards(const std::vector<Card>& own, const std::vector<Card>& shared, bool omaha, std::vector<Card>& lit,
                 std::vector<Card>& rest, int& ownUsed);
// The Chen score of two hole cards, doubled to stay whole: about 0 (7-2
// offsuit) to 40 (a pair of Aces).
int chenScore(Card a, Card b);
// Four to a flush or an open-ended straight among `all`, using one of `mine`.
bool hasDraw(const std::vector<Card>& mine, const std::vector<Card>& all);
// "QD 10S 2C": short card names, for summaries.
std::string shortCards(const std::vector<Card>& cs);

// ---- Options shared by the poker games -----------------------------------------------

enum Betting { kNoLimit = 0, kPotLimit = 1, kFixedLimit = 2 };
// "Betting": No limit / Pot limit / Fixed limit, with the game's usual one as default.
OptionDef bettingOption(int def);
OptionDef lengthOption();
OptionDef chipsOption();
int startChipsFor(int choice); // 1000, 2000, 500
int handsLimitFor(int choice); // 0 (no limit), 20, 50, 100
int risingEveryFor(int choice); // 0 (fixed), 10, 5
const char* bettingName(Betting b);

// ---- The game ---------------------------------------------------------------------

enum ActType { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3, kBringIn = 4, kDraw = 5 };
enum Phase { kBetting = 0, kOver = 1, kDrawing = 2 };
enum ButtonId { kBtnFold = 1, kBtnCheck, kBtnCall, kBtnMin, kBtnHalf, kBtnPot, kBtnAllIn, kBtnBig, kBtnBringIn, kBtnDraw };

// A partial shuffle of the unknown cards for Monte Carlo trials: take(i)
// puts a random card of those from i on at position i.
struct Sampler {
    std::vector<Card> pool;
    void take(int i, tabletop::Rng& rng) {
        const int n = static_cast<int>(pool.size());
        const int j = i + rng.below(n - i);
        std::swap(pool[static_cast<size_t>(i)], pool[static_cast<size_t>(j)]);
    }
    Card operator[](int i) const { return pool[static_cast<size_t>(i)]; }
    int size() const { return static_cast<int>(pool.size()); }
};

class PokerMatch : public Match {
public:
    std::vector<int> waitingOn() const override;
    bool isLegal(const Action& a) const override;
    std::vector<Action> legalActions(int seat) const override;
    std::vector<int> standings() const override { return chips::standingsByChips(chips_, outOrder_); }
    std::string resultText() const override;
    // Chips, or the hand a seat went out on.
    std::string resultScore(int s) const override;
    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override;
    bool seatOut(int s) const override { return at(out_, s) != 0; }
    // The big box only for a showdown (rows of cards); a hand won by folds
    // gets the smaller text box.
    bool cardSummaries() const override { return !pauseRows().empty(); }

protected:
    PokerMatch(const Setup& s, Betting b, int startChips);
    void doApply(const Action& a) override;

    // ---- What each game gives ------------------------------------------------------
    // A betting round is over (everyone has matched or is all in): deal on,
    // start the next round, or call showdown().
    virtual void roundOver() = 0;
    // Start the next hand (beginHand() first); called after each hand.
    virtual void newHand() = 0;
    // The value of seat s's hand at the showdown, and the cards it shows.
    virtual int showdownValue(int s) const = 0;
    virtual std::vector<Card> shownCards(int s) const { return at(holes_, s); }
    // The showdown box's two groups of a seat's cards: its own (hole cards;
    // Stud: face down) and the others (the board; Stud: face up).
    virtual void showdownGroups(int s, std::vector<Card>& own, std::vector<Card>& shared) const {
        own = shownCards(s);
        shared = board_;
    }
    // The line under the showdown box's head saying what the rows show, and
    // whether each row says how many own and shared cards play ("(2+3)").
    virtual std::string showdownKey() const { return ""; }
    virtual bool showdownCounts() const { return false; }
    // Omaha: a hand is two hole cards and three of the board.
    virtual bool omahaRule() const { return false; }
    // A line for the end-of-hand summary about the next hand ("\nThe blinds go up...").
    virtual std::string nextHandNote() const { return ""; }
    // " - D SB" etc. on a name plate.
    virtual std::string roles(int s) const { return s == button_ ? " - D" : ""; }
    // May this seat make the first bet of a round (Draw's openers)?
    virtual bool mayOpen(int) const { return true; }
    virtual int handsLimit() const = 0;

    // ---- The engine ----------------------------------------------------------------------
    void note(const std::string& t) {
        if (!quiet_) say(t);
    }
    int pot() const;
    void put(int s, int amount);  // a bet: counts towards this round
    void ante(int s, int amount); // dead money: into the pot only
    bool inHand(int s) const { return !at(holes_, s).empty() && !at(folded_, s); }
    bool canAct(int s) const { return inHand(s) && at(chips_, s) > 0; }
    int liveCount() const;  // players still in the hand
    int ableCount() const;  // ...and with chips to bet
    int nextLive(int s) const; // the next seat still with chips
    // Starts a hand: false (and the game is over) when one player is left or
    // the hands are all played. Otherwise the hand counter and every per-hand
    // flag are reset.
    bool beginHand();
    // A new betting round with nothing bet yet: unit is the smallest bet
    // (no and pot limit), limit the bet in fixed limit.
    void resetRound(int unit, int limit);
    // After `from` acts (or posts): the next to act, or the end of the round.
    void next(int from);
    void winUncontested();
    void showdown();
    // The end-of-hand box: head, the shown hands (rows), then sum.
    void endHand(std::ostringstream& sum, const std::string& head = "", std::vector<PauseRow> rows = {});
    // Pots from what everyone put in: (amount, seats who may win it), main first.
    std::vector<std::pair<int, std::vector<int>>> sidePots() const;

    int minRaiseTo() const;
    bool mayRaise(int s) const;
    // The raise buttons: (button id, raise-to amount), lowest first.
    std::vector<std::pair<int, int>> raiseChoices(int s) const;

    // ---- Screen helpers -----------------------------------------------------------------
    std::string tagLine(int s) const;
    // Others round the table, clockwise from the viewer's left (centre of the seat's cards).
    std::pair<float, float> place(int s, int viewer) const;
    // The prompt and buttons of the viewer's betting turn (or "Waiting for").
    void addBetting(Scene& sc, int viewer) const;
    // Side pots, once someone still in is all in.
    void addPotLines(Scene& sc) const;

    // ---- Computer players' helpers ------------------------------------------------------
    int activeOpponents(int seat) const;
    Action raiseTo(int seat, int want) const; // snapped to a legal amount (or a call/check)
    Action callOrCheck(int seat) const;
    Action foldOrCheck(int seat) const;
    // Equity (thousandths) against the price: Expert's betting, shared by
    // the games after their first round. `firstRound`: weak hands only see
    // the next card cheaply.
    Action decideByEquity(int seat, int eq, bool firstRound, tabletop::Rng& rng) const;
    // A board game's (Hold'em, Omaha) chance to win in thousandths, dealing
    // the unknown cards `sims` times. plausible(cards, s): may seat s hold
    // these hole cards, given its betting (drawn again a few times if not).
    int boardEquity(int seat, int sims, tabletop::Rng& rng, bool omaha,
                    const std::function<bool(const Card*, int)>& plausible) const;

    Betting betting_;
    std::vector<std::vector<Card>> holes_;
    std::vector<Card> board_, runout_, deck_;
    std::vector<int> chips_, committed_, total_, startStack_, outOrder_;
    std::vector<int> outHand_; // the hand each seat went out on (0: still in, or out from the start)
    std::vector<int> folded_, acted_, betWhenActed_, shown_, out_, winners_; // flags
    std::vector<int> calledOn_, raisedOn_; // bit k: called / bet or raised on street k, this hand
    int phase_ = kBetting;
    int handNo_ = 0, button_ = -1, turn_ = 0, street_ = 0;
    int currentBet_ = 0, lastRaise_ = 0, fullRaiseLevel_ = 0;
    int unit_ = 0;        // the smallest bet (no and pot limit)
    int roundLimit_ = 0;  // fixed limit: the bet this round
    int altLimit_ = 0;    // fixed limit: a bigger first bet also allowed (Stud's open pair)
    int bets_ = 0;        // full bets and raises this round (fixed limit: at most 4)
    bool noFullBet_ = false; // only a bring-in so far this round
    bool bringInDue_ = false;
    int bringIn_ = 0;
    std::string lastResult_;
    bool quiet_ = false;
};

// ---- Test-only positions ------------------------------------------------------

// Omaha: a hand dealt by hand, as chips::HoldemPosition (four hole cards each).
std::unique_ptr<Match> omahaAt(const Setup& s, const chips::HoldemPosition& p);

// Seven-Card Stud: cards[s] is the order seat s receives its cards in (two
// down, four up, one down; a seat with no chips gets none); `stock`, when
// not empty, is the whole of the rest of the pack, dealt from the front (so a
// short stock can run out). The antes and bring-in follow at once.
struct StudPosition {
    std::vector<int> chips; // empty: 1000 each
    std::vector<std::vector<Card>> cards;
    std::vector<Card> stock;
    int dealer = 0;
    int hand = 1;
};
std::unique_ptr<Match> studAt(const Setup& s, const StudPosition& p);

// Five-Card Draw: hands[s] is seat s's five cards; `stock` the first cards
// of the pack to be drawn, front first (then the rest, shuffled).
struct DrawPosition {
    std::vector<int> chips; // empty: 1000 each
    std::vector<std::vector<Card>> hands;
    std::vector<Card> stock;
    int dealer = 0;
    int hand = 1;
};
std::unique_ptr<Match> drawAt(const Setup& s, const DrawPosition& p);

} // namespace ct::poker
