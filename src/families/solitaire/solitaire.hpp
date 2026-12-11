// The shared solitaire engine: piles of cards (some face down), moves of the
// top cards of one pile to another, a stock, giving up, and the screen
// (click a card to pick it up, click where it goes). Klondike, FreeCell and
// Spider give the rules: which cards may be lifted and where they may go.
#pragma once
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::solitaire {

enum class Kind { Stock, Waste, Foundation, Cell, Tableau };

struct Pile {
    Kind kind = Kind::Tableau;
    std::vector<Card> cards;
    int down = 0;              // the first `down` cards are face down
    float x = 0, y = 0;        // top-left on the screen
    int size() const { return static_cast<int>(cards.size()); }
    int up() const { return size() - down; }
    bool empty() const { return cards.empty(); }
    Card top() const { return cards.empty() ? kNoCard : cards.back(); }
    // The card `n` from the top (0: the top card).
    Card fromTop(int n) const { return n < size() ? cards[static_cast<size_t>(size() - 1 - n)] : kNoCard; }
};

// Actions: {kGiveUp, 0}, {kMove, 0, {from, count, to}}, {kStock, 0}.
enum ActType { kGiveUp = 0, kMove = 1, kStock = 2 };
constexpr int kBtnGiveUp = 1;

// Card helpers (ace low, as in every patience here).
inline int rk(Card c) { return lowRank(c); }
inline bool sameSuit(Card a, Card b) { return suitOf(a) == suitOf(b); }
inline bool otherColour(Card a, Card b) { return isRed(a) != isRed(b); }

class Solitaire : public Match {
public:
    std::vector<int> waitingOn() const override;
    bool isLegal(const Action& a) const override;
    std::vector<int> standings() const override { return {0}; }
    std::string resultText() const override;
    Action aiAction(int seat, int level, tabletop::Rng& rng) const override;
    Scene scene(int viewer, const std::vector<Pick>& sel) const override;
    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override;
    std::vector<Action> legalActions(int seat) const override;
    // Tutorial help: the moves that can be made now and why, then a tip.
    std::string tutorialHelp(int seat) const override;

    // For the tests and the computer player.
    const std::vector<Pile>& piles() const { return piles_; }
    int pileIndex(Kind k, int nth) const; // the nth pile of a kind, or -1
    int onFoundations() const;
    bool won() const { return won_; }
    int moves() const { return moves_; }
    // Test only: replaces a pile's cards (face-down count `down`). Saves of
    // a match changed this way do not replay.
    void testSetPile(int pile, const std::vector<Card>& cards, int down);

protected:
    explicit Solitaire(const Setup& s) : Match(s) {}

    void doApply(const Action& a) override;
    void hideFrom(int seat, tabletop::Rng& rng) override;

    // ---- The game's rules ---------------------------------------------------
    // May the top `count` cards of `from` move to `to`? The engine has
    // already checked the counts, that from != to, that the cards are face
    // up and that `to` is not the stock or the waste.
    virtual bool canMove(int from, int count, int to) const = 0;
    // May the top `count` cards of a pile be picked up together?
    virtual bool canLift(int from, int count) const = 0;
    virtual bool stockLegal() const { return false; }
    virtual void doStock() {}
    // After a move or the stock (before face-down tops are turned up):
    // Spider removes finished runs here.
    virtual void settle() {}
    // After a move, with the number of tableau cards turned up (scoring).
    virtual void afterMove(int /*from*/, int /*count*/, int /*to*/, int /*turned*/) {}
    virtual int totalCards() const = 0;
    // The computer player's choice, made on a hidden copy.
    virtual Action think() const = 0;
    // Where a card clicked a second time goes (-1: nowhere). Default: a foundation.
    virtual int autoTarget(int from, int count) const;
    virtual void addSidebar(std::vector<std::string>& lines) const { (void)lines; }
    virtual std::string extraResult() const { return ""; }
    // How far a lost game got, for "You lost: ...".
    virtual std::string lostText() const {
        return std::to_string(onFoundations()) + " of " + std::to_string(totalCards()) + " cards on the foundations";
    }
    virtual std::string stockHint() const { return ""; }
    // Tutorial and log words.
    virtual std::string buildReason(Card moving, Card onto) const = 0; // "red on black, one lower"
    virtual std::string tip() const = 0;                               // a rule of thumb
    virtual std::string stockHelp() const { return ""; }               // when nothing on the table moves
    virtual std::string stockLog() const { return "You turn cards from the stock."; }
    std::string moveText(const Action& a, bool log) const;

    // ---- Helpers -------------------------------------------------------------
    // Is the top `count` of pile `p` a descending run (by colour or suit)?
    bool isRun(int p, int count, bool bySuit) const;
    // The cards shown in a pile's zone start at this index (a draw-3 waste
    // shows its last three).
    virtual int firstShown(int p) const;
    // Is a pile shown fanned left to right (a draw-3 waste) rather than as a pile?
    virtual bool fanned(int /*p*/) const { return false; }
    int tableauDown() const;
    int progress() const; // rises with every card to a foundation, turned up or out of the stock
    void finishDeal();    // call at the end of the constructor
    static bool legalIn(const std::vector<Action>& v, const Action& a);

    std::vector<Pile> piles_;
    bool done_ = false, won_ = false;
    int moves_ = 0;
    int bestProgress_ = 0, idle_ = 0; // actions since progress last rose

private:
    void turnUpTops(int& turned);
};

} // namespace ct::solitaire
