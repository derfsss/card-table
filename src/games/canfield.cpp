// Canfield (docs/rules/canfield.md): a reserve of thirteen cards, four
// columns built down in alternating colours, and foundations that start
// from the rank of the first card dealt to them and wrap from King to Ace.
// The stock is turned three at a time with no limit on passes.
#include <algorithm>

#include "families/solosearch/solosearch.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;
using solosearch::Searching;

enum Opt { kOptDraw, kOptPasses, kOptScoring };

constexpr std::uint64_t kTutorialSeed = 2; // won by the Normal computer player
constexpr int kStockPile = 0, kWastePile = 1, kReserve = 2, kFirstFoundation = 3, kFirstColumn = 7, kColumns = 4;
constexpr float kPitch = 100, kLeft = (kScreenW - 6 * kPitch - kCardW) / 2, kTop = 44, kLowTop = 196;

// One rank lower, a 2 going down to the Ace and the Ace to the King.
int below(int r) { return r == 1 ? kKing : r - 1; }

class Canfield : public Searching {
public:
    explicit Canfield(const Setup& s) : Searching(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        piles_[kStockPile].kind = Kind::Stock;
        piles_[kWastePile].kind = Kind::Waste;
        piles_[kReserve].kind = Kind::Waste; // nothing may be put on it
        piles_[kStockPile].x = kLeft;
        piles_[kWastePile].x = kLeft + kPitch;
        piles_[kStockPile].y = piles_[kWastePile].y = kTop;
        piles_[kReserve].x = kLeft;
        piles_[kReserve].y = kLowTop;
        for (int f = 0; f < 4; ++f) {
            Pile& p = piles_[static_cast<size_t>(kFirstFoundation + f)];
            p.kind = Kind::Foundation;
            p.x = kLeft + (3 + f) * kPitch;
            p.y = kTop;
        }
        size_t next = 0;
        // Thirteen to the reserve, the top one face up.
        for (int k = 0; k < 13; ++k) piles_[kReserve].cards.push_back(deck[next++]);
        piles_[kReserve].down = 12;
        // The next card starts the first foundation and sets the base rank.
        piles_[kFirstFoundation].cards.push_back(deck[next++]);
        base_ = rk(piles_[kFirstFoundation].top());
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.kind = Kind::Tableau;
            p.x = kLeft + (3 + c) * kPitch;
            p.y = kLowTop;
            p.cards.push_back(deck[next++]);
        }
        piles_[kStockPile].cards.assign(deck.begin() + static_cast<long>(next), deck.end());
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Canfield>(*this); }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc = Searching::scene(viewer, sel);
        for (Zone& z : sc.zones)
            if (z.id == kReserve) z.label = "Reserve";
        return sc;
    }

protected:
    std::unique_ptr<Searching> copy() const override { return std::make_unique<Canfield>(*this); }
    int totalCards() const override { return 52; }

    // Rank counted from the base card: the base is 1, the card below it 13.
    int rel(Card c) const { return (rk(c) - base_ + 13) % 13 + 1; }

    bool builds(Card under, Card over) const override {
        return otherColour(under, over) && rk(over) == below(rk(under));
    }

    bool fitsFoundation(Card c) const override {
        for (int f = 0; f < 4; ++f) {
            const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
            if (fd.empty() ? rk(c) == base_ : sameSuit(c, fd.top()) && below(rk(c)) == rk(fd.top())) return true;
        }
        return false;
    }

    // A run in the columns: down in alternating colours, the Ace going on the 2 and the King on the Ace.
    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        if (p.kind == Kind::Waste) return count == 1;
        if (p.kind != Kind::Tableau || count > p.up()) return false;
        for (int i = 0; i + 1 < count; ++i)
            if (!builds(p.fromTop(i + 1), p.fromTop(i))) return false;
        return true;
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(to)];
        const Card moving = f.fromTop(count - 1);
        if (t.kind == Kind::Foundation) {
            if (count != 1 || f.kind == Kind::Foundation) return false;
            if (t.empty()) return rk(moving) == base_;
            return sameSuit(moving, t.top()) && below(rk(moving)) == rk(t.top());
        }
        if (t.kind != Kind::Tableau || f.kind == Kind::Foundation) return false;
        // From a column: its top card alone, or the whole column.
        if (f.kind == Kind::Tableau && count != 1 && count != f.size()) return false;
        // An empty column is filled from the reserve (by itself), or once that is gone, from the waste.
        if (t.empty()) return f.kind == Kind::Waste;
        return builds(t.top(), moving);
    }

    // Empty columns are filled from the reserve at once; its new top card turns up.
    void settle() override {
        Pile& r = piles_[kReserve];
        for (int c = 0; c < kColumns && !r.empty(); ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            if (!p.empty()) continue;
            say("The " + cardName(r.top()) + " fills the empty column from the reserve.");
            p.cards.push_back(r.top());
            r.cards.pop_back();
        }
        r.down = std::max(0, r.size() - 1);
    }

    bool stockLegal() const override {
        if (!piles_[kStockPile].empty()) return true;
        return !piles_[kWastePile].empty() && redealsLeft() != 0;
    }

    void doStock() override {
        auto& stock = piles_[kStockPile].cards;
        auto& waste = piles_[kWastePile].cards;
        if (!stock.empty()) {
            for (int i = 0; i < draw() && !stock.empty(); ++i) {
                waste.push_back(stock.back());
                stock.pop_back();
            }
            lastTurn_ = std::min(draw(), static_cast<int>(waste.size()));
            return;
        }
        stock.assign(waste.rbegin(), waste.rend());
        waste.clear();
        lastTurn_ = 0;
        ++redeals_;
    }

    void afterMove(int from, int /*count*/, int /*to*/, int /*turned*/) override {
        if (piles_[kWastePile].empty()) lastTurn_ = 0;
        else if (from == kWastePile && lastTurn_ > 1) --lastTurn_;
    }

    bool fanned(int p) const override { return p == kWastePile && draw() == 3; }
    int firstShown(int p) const override {
        if (!fanned(p)) return Searching::firstShown(p);
        const int n = piles_[kWastePile].size();
        return std::max(0, n - std::max(1, lastTurn_));
    }

    int autoTarget(int from, int count) const override {
        const int t = Searching::autoTarget(from, count);
        if (t >= 0) return t;
        for (int c = 0; c < kColumns; ++c)
            if (isLegal({kMove, 0, {from, count, kFirstColumn + c}})) return kFirstColumn + c;
        return -1;
    }

    // ---- Computer player ------------------------------------------------------
    int value() const override {
        // The reserve is what holds Canfield up: every card out of it counts.
        return Searching::value() - 40 * piles_[kReserve].size();
    }
    int emptyWorth() const override { return piles_[kReserve].empty() ? 25 : 0; }
    bool safeUp(const Action& a) const override {
        if (a.type != kMove || piles_[static_cast<size_t>(a.args[2])].kind != Kind::Foundation) return false;
        const Card c = piles_[static_cast<size_t>(a.args[0])].top();
        if (rel(c) <= 2) return true;
        int opposite = 0;
        for (int f = 0; f < 4; ++f) {
            const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
            if (!fd.empty() && isRed(fd.top()) != isRed(c) && rel(fd.top()) >= rel(c) - 1) ++opposite;
        }
        return opposite >= 2;
    }
    // After a whole pass the player has seen every card of the stock, in order.
    bool stockKnown() const override { return redeals_ > 0; }
    // Few moves on the table at a time: the Expert does better looking ahead from each one.
    bool splitRoot() const override { return true; }
    int stockPatience() const override {
        return (piles_[kStockPile].size() + piles_[kWastePile].size() + draw() - 1) / draw() + 2;
    }

    // ---- Screen and words -----------------------------------------------------
    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back(std::string("Foundations start at: ") + rankName(base_ == 1 ? kAce : base_));
        lines.push_back("Reserve: " + std::to_string(piles_[kReserve].size()) + " cards");
        lines.push_back("Stock: " + std::to_string(piles_[kStockPile].size()) + " cards, turned " +
                        (draw() == 1 ? "one" : "three") + " at a time");
        const int left = redealsLeft();
        lines.push_back(left < 0 ? "Passes through the stock: unlimited"
                                 : "Passes left after this one: " + std::to_string(left));
        if (casino()) lines.push_back("Score: " + money(score()));
    }

    std::string extraResult() const override { return casino() ? "Score: " + money(score()) + "." : ""; }

    std::string stockHint() const override {
        if (!piles_[kStockPile].empty()) return " Click the stock to turn cards.";
        if (stockLegal()) return " Click the empty stock to turn the waste over.";
        return "";
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        const std::string baseName = rankName(base_ == 1 ? kAce : base_);
        const std::string an = base_ == 1 || base_ == 8 ? "an " : "a ";
        const int left = redealsLeft();
        return {
            {"Welcome to Canfield. The aim is to move all 52 cards up to the four foundations, one for each suit.",
             kPointNothing},
            {"The first foundation was started with " + an + baseName + ". Every foundation starts with " + an + baseName +
                 " and builds up in suit, going round from the King to the Ace when it gets there.",
             kFirstFoundation},
            {"This is the reserve: thirteen cards, only the top one face up. Getting it empty is the key to "
             "Canfield. Its top card may go to a foundation or onto a column.",
             kReserve},
            {"These four columns are the tableau. Build them down in alternating colours; a King may go on an Ace. "
             "You may move the top card of a column, or the whole column at once, but not part of it.",
             kFirstColumn + 1},
            {"When a column empties, the top card of the reserve fills it at once. When the reserve is gone, you "
             "may fill it from the waste.",
             kFirstColumn + 3},
            {std::string("Click the stock to turn ") + (draw() == 1 ? "one card" : "three cards") +
                 " onto the waste; only the top card of the waste can be played." +
                 (left < 0 ? " When the stock runs out, click its empty place to go through the waste again."
                           : left == 0 ? " You may go through it only once."
                                       : " You may go through it three times."),
             kStockPile},
            {"To move a card, click it, then click where it goes. Click a card twice to send it to a foundation "
             "(or failing that, a column). Give up ends the game; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card moving, Card /*onto*/) const override {
        return std::string(isRed(moving) ? "red on black" : "black on red") + ", one lower";
    }
    std::string tip() const override { return "Tip: play from the reserve whenever you can: it holds the game up."; }
    std::string stockHelp() const override {
        if (!piles_[kStockPile].empty()) return "Nothing on the table helps now: click the stock to turn more cards.";
        if (stockLegal()) return "The stock is used up: click its empty place to turn the waste over and go through it again.";
        return "";
    }
    std::string stockLog() const override {
        if (piles_[kStockPile].empty()) return "You turn the waste over to make a new stock.";
        return draw() == 1 ? "You turn a card from the stock." : "You turn three cards from the stock.";
    }

private:
    int base_ = 0; // the rank the foundations start at (Ace low: 1)
    int redeals_ = 0;
    int lastTurn_ = 0;

    int draw() const { return setup_.opt(kOptDraw) == 1 ? 1 : 3; }
    bool casino() const { return setup_.opt(kOptScoring) == 1; }
    int score() const { return -52 + 5 * onFoundations(); }
    int redealsLeft() const {
        switch (setup_.opt(kOptPasses)) {
        case 1: return std::max(0, 2 - redeals_);
        case 2: return 0;
        default: return -1;
        }
    }
    static std::string money(int v) { return (v < 0 ? "-$" : "$") + std::to_string(v < 0 ? -v : v); }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Canfield>(s); }

} // namespace

const GameInfo& canfieldInfo() {
    static const GameInfo info{
        "canfield",
        "Canfield",
        "Solitaire",
        "A reserve of thirteen and a moving base card.",
        1,
        1,
        1,
        true,
        {
            {"draw", "Cards turned from the stock", "How many cards each click on the stock turns over.",
             {"Three", "One"}, 0},
            {"passes", "Passes through the stock", "How many times you may go through the stock.",
             {"Unlimited", "Three", "One"}, 0},
            {"scoring", "Scoring", "Casino: you pay $52 for the pack and win $5 for every card on the foundations.",
             {"None", "Casino"}, 1},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
