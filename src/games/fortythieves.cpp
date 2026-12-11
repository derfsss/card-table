// Forty Thieves (docs/rules/fortythieves.md), also called Napoleon at St
// Helena: two packs, ten columns of four face-up cards built down in suit,
// one card moved at a time, eight foundations, and a stock gone through once.
#include <algorithm>

#include "families/solosearch/solosearch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;
using solosearch::Searching;

enum Opt { kOptPasses, kOptRuns };

constexpr std::uint64_t kTutorialSeed = 58; // five Aces and 2s on top of the columns
constexpr int kStockPile = 0, kWastePile = 1, kFirstFoundation = 2, kFoundations = 8, kFirstColumn = 10, kColumns = 10;
// The top row sits low enough for the stock's and waste's labels; the two
// stand apart from the foundations.
constexpr float kPitch = 100, kLeft = (kScreenW - (kColumns - 1) * kPitch - kCardW) / 2, kTop = 62, kTableauTop = 184;
constexpr float kStockShift = 30;

class FortyThieves : public Searching {
public:
    explicit FortyThieves(const Setup& s) : Searching(s) {
        std::vector<Card> deck = makeDeck(2);
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        piles_[kStockPile].kind = Kind::Stock;
        piles_[kWastePile].kind = Kind::Waste;
        piles_[kStockPile].x = kLeft - kStockShift;
        piles_[kWastePile].x = kLeft + kPitch - kStockShift;
        piles_[kStockPile].y = piles_[kWastePile].y = kTop;
        for (int f = 0; f < kFoundations; ++f) {
            Pile& p = piles_[static_cast<size_t>(kFirstFoundation + f)];
            p.kind = Kind::Foundation;
            p.x = kLeft + (2 + f) * kPitch;
            p.y = kTop;
        }
        size_t next = 0;
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.kind = Kind::Tableau;
            p.x = kLeft + c * kPitch;
            p.y = kTableauTop;
            for (int k = 0; k < 4; ++k) p.cards.push_back(deck[next++]);
        }
        piles_[kStockPile].cards.assign(deck.begin() + static_cast<long>(next), deck.end());
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<FortyThieves>(*this); }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc = Searching::scene(viewer, sel);
        for (Zone& z : sc.zones) {
            if (z.id == kStockPile) z.label = "Stock";
            if (z.id == kWastePile) z.label = "Waste";
            if (z.id == kFirstFoundation + 3) z.label = "Foundations";
        }
        return sc;
    }

protected:
    std::unique_ptr<Searching> copy() const override { return std::make_unique<FortyThieves>(*this); }
    int totalCards() const override { return 104; }

    bool runs() const { return setup_.opt(kOptRuns) == 1; }

    bool builds(Card under, Card over) const override { return sameSuit(under, over) && rk(under) == rk(over) + 1; }

    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        if (p.kind == Kind::Waste) return count == 1;
        if (p.kind != Kind::Tableau) return false;
        return count == 1 || (runs() && isRun(from, count, true));
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(to)];
        const Card base = f.fromTop(count - 1);
        if (t.kind == Kind::Foundation) {
            if (count != 1 || f.kind == Kind::Foundation) return false;
            if (t.empty()) return rk(base) == 1;
            return sameSuit(base, t.top()) && rk(base) == rk(t.top()) + 1;
        }
        if (t.kind != Kind::Tableau || f.kind == Kind::Foundation) return false;
        return t.empty() || builds(t.top(), base);
    }

    bool stockLegal() const override {
        if (!piles_[kStockPile].empty()) return true;
        return !piles_[kWastePile].empty() && redealsLeft() != 0;
    }

    void doStock() override {
        auto& stock = piles_[kStockPile].cards;
        auto& waste = piles_[kWastePile].cards;
        if (!stock.empty()) {
            waste.push_back(stock.back());
            stock.pop_back();
            return;
        }
        stock.assign(waste.rbegin(), waste.rend());
        waste.clear();
        ++redeals_;
    }

    // Clicking a card twice: a foundation, else a column in suit, else an empty column.
    int autoTarget(int from, int count) const override {
        const int t = Searching::autoTarget(from, count);
        if (t >= 0) return t;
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
    int emptyWorth() const override { return 30; }
    int searchBudget() const override { return 150; } // ten columns: many moves a position
    // After a whole pass the player has seen every card of the stock, in order.
    bool stockKnown() const override { return redeals_ > 0; }
    // Safe when both foundations of the suit have reached the card below it
    // (so no card of that suit still needs it to build on).
    bool safeUp(const Action& a) const override {
        if (a.type != kMove || piles_[static_cast<size_t>(a.args[2])].kind != Kind::Foundation) return false;
        const Card c = piles_[static_cast<size_t>(a.args[0])].top();
        if (rk(c) <= 2) return true;
        int ready = 0;
        for (int f = 0; f < kFoundations; ++f) {
            const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
            if (!fd.empty() && sameSuit(fd.top(), c) && rk(fd.top()) >= rk(c) - 1) ++ready;
        }
        return ready >= 2;
    }

    // ---- Screen and words -----------------------------------------------------
    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back("Stock: " + std::to_string(piles_[kStockPile].size()) + " cards");
        const int left = redealsLeft();
        lines.push_back(left < 0 ? "Passes through the stock: unlimited"
                                 : "Passes left after this one: " + std::to_string(left));
        lines.push_back(runs() ? "Moving: runs in suit together" : "Moving: one card at a time");
    }

    std::string stockHint() const override {
        if (!piles_[kStockPile].empty()) return " Click the stock to turn a card.";
        if (stockLegal()) return " Click the empty stock to turn the waste over.";
        return "";
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        const int left = redealsLeft();
        return {
            {"Welcome to Forty Thieves. Two packs are used. The aim is to move all 104 cards up to the eight "
             "foundations, two for each suit, from the Ace up to the King.",
             kPointNothing},
            {"These ten columns of four are the tableau. Build them down in suit: the 6 of Spades on the 7 of "
             "Spades. " +
                 std::string(runs() ? "A run in suit may move together."
                                    : "Only the top card of a column moves: to shift a run, move it one card at a time."),
             kFirstColumn + 4},
            {"Any card may go into an empty column. Empty columns are your most precious thing here: use them "
             "with care.",
             kFirstColumn + 9},
            {"The foundations start with the Aces and build up in suit to the King.", kFirstFoundation},
            {std::string("Click the stock to turn a card onto the waste. Its top card may be played to a column or "
                         "a foundation.") +
                 (left == 0 ? " You go through the stock only once, so think before you turn."
                            : left < 0 ? " When the stock is used up you may turn the waste over again."
                                       : " You may go through it twice."),
             kStockPile},
            {"To move a card, click it, then click where it goes. Click a card twice to send it to a foundation "
             "(or failing that, a column). Give up ends the game; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card /*moving*/, Card /*onto*/) const override { return "same suit, one lower"; }
    std::string tip() const override {
        return "Tip: free the Aces and 2s first, and keep an empty column for as long as you can.";
    }
    std::string stockHelp() const override {
        if (!piles_[kStockPile].empty()) return "Nothing on the table helps now: click the stock to turn a card.";
        if (stockLegal()) return "The stock is used up: click its empty place to turn the waste over.";
        return "";
    }
    std::string stockLog() const override {
        if (piles_[kStockPile].empty()) return "You turn the waste over to make a new stock.";
        return "You turn a card from the stock.";
    }

private:
    int redeals_ = 0;
    int redealsLeft() const {
        switch (setup_.opt(kOptPasses)) {
        case 1: return std::max(0, 1 - redeals_);
        case 2: return -1;
        default: return 0;
        }
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<FortyThieves>(s); }

} // namespace

const GameInfo& fortyThievesInfo() {
    static const GameInfo info{
        "fortythieves",
        "Forty Thieves",
        "Solitaire",
        "Two packs, ten columns, one card at a time.",
        1,
        1,
        1,
        true,
        {
            {"passes", "Passes through the stock", "How many times you may go through the stock.",
             {"One", "Two", "Unlimited"}, 0},
            {"runs", "Moving runs", "Whether a run in suit may move together (as in Josephine), or one card at a time.",
             {"One card at a time", "Runs in suit"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
