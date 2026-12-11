// Scorpion (docs/rules/scorpion.md): seven columns of seven, some face
// down; any face-up card moves with the cards on it onto the next card up
// of its suit. Win by building each suit, King down to Ace, in a column.
// Three spare cards are dealt onto the first three columns when you choose.
#include <algorithm>

#include "families/solosearch/solosearch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;
using solosearch::Searching;

enum Opt { kOptDeal, kOptEmpty, kOptSpares };

constexpr std::uint64_t kTutorialSeed = 7; // won by the Normal computer player
constexpr int kStockPile = 0, kFirstColumn = 1, kColumns = 7;
constexpr int kKnot = 8; // the computer player's cost of a knot (below)
constexpr float kPitch = 100, kStockGap = 160, kLeft = (kScreenW - kStockGap - (kColumns - 1) * kPitch - kCardW) / 2,
                kTop = 44;

class Scorpion : public Searching {
public:
    explicit Scorpion(const Setup& s) : Searching(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        piles_[kStockPile].kind = Kind::Stock;
        piles_[kStockPile].x = kLeft;
        piles_[kStockPile].y = kTop + 24; // room above for its label
        // Scorpion: three face-down cards in each of the first four columns;
        // Scorpion II: in the first three.
        const int downCols = setup_.opt(kOptDeal) == 1 ? 3 : 4;
        size_t next = 0;
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.kind = Kind::Tableau;
            p.x = kLeft + kStockGap + c * kPitch;
            p.y = kTop;
            for (int k = 0; k < 7; ++k) p.cards.push_back(deck[next++]);
            p.down = c < downCols ? 3 : 0;
        }
        piles_[kStockPile].cards.assign(deck.begin() + static_cast<long>(next), deck.end());
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Scorpion>(*this); }

    std::string resultText() const override {
        if (won_) return "You won!";
        return "You lost: " + std::to_string(suitsDone()) + " of 4 suits finished.";
    }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc = Searching::scene(viewer, sel);
        if (sc.sidebar.size() > 1) sc.sidebar[1] = "Suits finished: " + std::to_string(suitsDone()) + " of 4";
        // Spare cards dealt face up show all three, one below the other.
        const Pile& st = piles_[kStockPile];
        for (Zone& z : sc.zones)
            if (z.id == kStockPile) z.label = "Spare cards";
        if (sparesUp() && !st.empty())
            for (Zone& z : sc.zones) {
                if (z.id != kStockPile) continue;
                z.lay = Lay::Column;
                z.h = kCardH + 80;
                z.count = -1;
                z.cards.clear();
                for (Card c : st.cards) {
                    SceneCard s;
                    s.card = c;
                    z.cards.push_back(s);
                }
            }
        return sc;
    }

protected:
    std::unique_ptr<Searching> copy() const override { return std::make_unique<Scorpion>(*this); }
    int totalCards() const override { return 52; }

    bool kingsOnly() const { return setup_.opt(kOptEmpty) == 0; }
    bool sparesUp() const { return setup_.opt(kOptSpares) == 1; }
    // Spare cards on show are known to the player.
    bool stockKnown() const override { return sparesUp(); }

    bool builds(Card under, Card over) const override { return sameSuit(under, over) && rk(under) == rk(over) + 1; }

    // A column holding one whole suit, King at the bottom, Ace on top.
    bool finished(const Pile& p) const {
        if (p.size() != 13 || p.down > 0 || rk(p.cards[0]) != kKing) return false;
        for (int i = 1; i < 13; ++i)
            if (!builds(p.cards[static_cast<size_t>(i - 1)], p.cards[static_cast<size_t>(i)])) return false;
        return true;
    }
    int suitsDone() const {
        int n = 0;
        for (int c = 0; c < kColumns; ++c) n += finished(piles_[static_cast<size_t>(kFirstColumn + c)]);
        return n;
    }

    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        return p.kind == Kind::Tableau && count <= p.up();
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& t = piles_[static_cast<size_t>(to)];
        if (t.kind != Kind::Tableau) return false;
        const Card base = piles_[static_cast<size_t>(from)].fromTop(count - 1);
        if (t.empty()) return !kingsOnly() || rk(base) == kKing;
        return builds(t.top(), base);
    }

    bool stockLegal() const override { return !piles_[kStockPile].empty(); }
    void doStock() override {
        auto& stock = piles_[kStockPile].cards;
        for (int c = 0; c < 3 && !stock.empty(); ++c) {
            piles_[static_cast<size_t>(kFirstColumn + c)].cards.push_back(stock.back());
            stock.pop_back();
        }
    }

    // Four finished suits win; they stay where they are.
    void settle() override {
        if (!done_ && suitsDone() == 4) {
            done_ = won_ = true;
            say("You won!");
        }
    }

    // Clicking a card twice: onto the next card of its suit, else to an empty column.
    int autoTarget(int from, int count) const override {
        int empty = -1;
        for (int c = 0; c < kColumns; ++c) {
            const int to = kFirstColumn + c;
            if (!isLegal({kMove, 0, {from, count, to}})) continue;
            if (!piles_[static_cast<size_t>(to)].empty()) return to;
            if (empty < 0) empty = to;
        }
        return empty;
    }

    // ---- Computer player ------------------------------------------------------
    // Runs in suit standing on a King at the bottom of a column are there for
    // good: they count extra.
    int value() const override {
        int v = Searching::value();
        for (int c = 0; c < kColumns; ++c) {
            const Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            if (p.empty() || p.down > 0 || rk(p.cards[0]) != kKing) continue;
            int n = 1;
            while (n < p.size() && builds(p.cards[static_cast<size_t>(n - 1)], p.cards[static_cast<size_t>(n)])) ++n;
            v += 12 * n + (n == 13 ? 200 : 0);
        }
        // Knots: a card lying somewhere above the next card up of its own
        // suit, in the same column, can't be built on it without first moving
        // both apart. Kings above other cards must move to an empty column.
        for (int c = 0; c < kColumns; ++c) {
            const Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            for (int i = p.down; i < p.size(); ++i) {
                const Card x = p.cards[static_cast<size_t>(i)];
                if (rk(x) == kKing && i > 0) v -= kKnot;
                for (int j = p.down; j + 1 < i; ++j)
                    if (builds(p.cards[static_cast<size_t>(j)], x)) v -= kKnot;
            }
        }
        return v;
    }
    int emptyWorth() const override { return kingsOnly() ? 10 : 30; }

    // ---- Screen and words -----------------------------------------------------
    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back("Spare cards: " + std::to_string(piles_[kStockPile].size()) +
                        (sparesUp() ? " (face up)" : ""));
        lines.push_back(kingsOnly() ? "Empty columns: Kings only" : "Empty columns: any card (Wasp)");
        lines.push_back("Face-down cards left: " + std::to_string(tableauDown()));
    }

    std::string stockHint() const override {
        return piles_[kStockPile].empty() ? "" : " Click the spares to deal them out.";
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        return {
            {"Welcome to Scorpion. The aim is to build all four suits, each from the King down to the Ace, in four "
             "of the columns. There are no foundations: the finished suits stay where they are.",
             kPointNothing},
            {"A card goes on the next card up of its own suit: the 6 of Spades on the 7 of Spades. Nothing goes on "
             "an Ace.",
             kFirstColumn + 5},
            {"Any face-up card may move, taking every card on top of it along, in any order. Only the card you pick "
             "up has to fit.",
             kFirstColumn + 6},
            {std::string(setup_.opt(kOptDeal) == 1 ? "The first three columns" : "The first four columns") +
                 " hide three face-down cards each. When the last card above one moves away, it turns over. " +
                 (kingsOnly() ? "Only a King (with the cards on it) may go into an empty column."
                              : "Any card (with the cards on it) may go into an empty column."),
             kFirstColumn},
            {std::string("These are the three spare cards") + (sparesUp() ? ", on show from the start" : "") +
                 ". Click them when you are stuck: they are dealt face up onto the first three columns. You can do "
                 "this only once.",
             kStockPile},
            {"To move cards, click a card, then click where it goes. Click it twice to let the game choose. Give up "
             "ends the game; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card /*moving*/, Card /*onto*/) const override { return "same suit, one lower"; }
    std::string tip() const override {
        return "Tip: free the face-down cards in the first columns early, and don't bury a King you will need.";
    }
    std::string stockHelp() const override {
        if (!piles_[kStockPile].empty()) return "Nothing on the table helps now: click the spare cards to deal them.";
        return "";
    }
    std::string stockLog() const override { return "You deal the spare cards onto the first three columns."; }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Scorpion>(s); }

} // namespace

const GameInfo& scorpionInfo() {
    static const GameInfo info{
        "scorpion",
        "Scorpion",
        "Solitaire",
        "Build whole suits in the columns, King down to Ace.",
        1,
        1,
        1,
        true,
        {
            {"deal", "Face-down cards", "Scorpion hides three cards in each of the first four columns; Scorpion II "
             "in the first three only (easier).",
             {"First four columns", "First three (Scorpion II)"}, 0},
            {"empty", "Empty columns", "What may go into an empty column: any card is the Wasp variant (easier).",
             {"Kings only", "Any card (Wasp)"}, 0},
            {"spares", "The three spare cards", "Whether you can see the spare cards before they are dealt.",
             {"Face down", "Face up"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
