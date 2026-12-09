// Klondike (docs/rules/klondike.md): the classic patience. Seven columns
// built down in alternating colours, a stock turned one or three at a time,
// four foundations built up by suit from the Ace.
#include <algorithm>

#include "families/solitaire/solitaire.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;

enum Opt { kOptDraw, kOptPasses, kOptScoring, kOptBack };
enum Scoring { kScoreNone = 0, kScoreStandard = 1, kScoreVegas = 2 };

constexpr std::uint64_t kTutorialSeed = 19;
constexpr int kStockPile = 0, kWastePile = 1, kFirstFoundation = 2, kFirstColumn = 6, kColumns = 7;
constexpr float kPitch = 100, kLeft = (kScreenW - (kColumns - 1) * kPitch - kCardW) / 2, kTop = 44, kTableauTop = 168;

class Klondike : public Solitaire {
public:
    explicit Klondike(const Setup& s) : Solitaire(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        piles_[kStockPile].kind = Kind::Stock;
        piles_[kWastePile].kind = Kind::Waste;
        for (int f = 0; f < 4; ++f) piles_[static_cast<size_t>(kFirstFoundation + f)].kind = Kind::Foundation;
        for (int c = 0; c < kColumns; ++c) piles_[static_cast<size_t>(kFirstColumn + c)].kind = Kind::Tableau;
        // Positions: stock, waste, gap, four foundations; the columns below.
        piles_[kStockPile].x = kLeft;
        piles_[kWastePile].x = kLeft + kPitch;
        for (int f = 0; f < 4; ++f) piles_[static_cast<size_t>(kFirstFoundation + f)].x = kLeft + (3 + f) * kPitch;
        for (int i = 0; i < kFirstColumn; ++i) piles_[static_cast<size_t>(i)].y = kTop;
        size_t next = 0;
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.x = kLeft + c * kPitch;
            p.y = kTableauTop;
            for (int k = 0; k <= c; ++k) p.cards.push_back(deck[next++]);
            p.down = c;
        }
        piles_[kStockPile].cards.assign(deck.begin() + static_cast<long>(next), deck.end());
        if (scoring() == kScoreVegas) score_ = -52;
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Klondike>(*this); }

protected:
    int totalCards() const override { return 52; }

    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        switch (p.kind) {
        case Kind::Waste:
        case Kind::Foundation: return count == 1;
        case Kind::Tableau: return isRun(from, count, false);
        default: return false;
        }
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
        if (t.kind != Kind::Tableau) return false;
        if (f.kind == Kind::Foundation && setup_.opt(kOptBack) != 0) return false;
        if (t.empty()) return rk(base) == kKing;
        return t.up() > 0 && otherColour(base, t.top()) && rk(t.top()) == rk(base) + 1;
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
        if (scoring() == kScoreStandard) score_ = std::max(0, score_ - (draw() == 1 ? 100 : 20));
    }

    void afterMove(int from, int /*count*/, int to, int turned) override {
        if (piles_[kWastePile].empty()) lastTurn_ = 0;
        else if (from == kWastePile && lastTurn_ > 1) --lastTurn_;
        const Kind fk = piles_[static_cast<size_t>(from)].kind, tk = piles_[static_cast<size_t>(to)].kind;
        if (scoring() == kScoreVegas) {
            score_ = -52 + 5 * onFoundations();
            return;
        }
        if (scoring() != kScoreStandard) return;
        int d = 5 * turned;
        if (fk == Kind::Waste && tk == Kind::Tableau) d += 5;
        if (tk == Kind::Foundation && fk != Kind::Foundation) d += 10;
        if (fk == Kind::Foundation && tk == Kind::Tableau) d -= 15;
        score_ = std::max(0, score_ + d);
    }

    // A draw-3 waste shows the cards of the last turn, fanned.
    bool fanned(int p) const override { return p == kWastePile && draw() == 3; }
    int firstShown(int p) const override {
        if (!fanned(p)) return Solitaire::firstShown(p);
        const int n = piles_[kWastePile].size();
        return std::max(0, n - std::max(1, lastTurn_));
    }

    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back("Stock: " + std::to_string(piles_[kStockPile].size()) + " cards, turned " +
                        (draw() == 1 ? "one" : "three") + " at a time");
        const int left = redealsLeft();
        lines.push_back(left < 0 ? "Passes through the stock: unlimited"
                                 : "Passes left after this one: " + std::to_string(left));
        if (scoring() == kScoreStandard) lines.push_back("Score: " + std::to_string(score_));
        if (scoring() == kScoreVegas) lines.push_back("Score: " + money(score_));
    }

    std::string extraResult() const override {
        if (scoring() == kScoreStandard) return "Score: " + std::to_string(score_) + ".";
        if (scoring() == kScoreVegas) return "Score: " + money(score_) + ".";
        return "";
    }

    std::string stockHint() const override {
        if (!piles_[kStockPile].empty()) return " Click the stock to turn cards.";
        if (stockLegal()) return " Click the empty stock to turn the waste over.";
        return "";
    }

    // ---- Tutorial -------------------------------------------------------------
    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        const std::string turn = draw() == 1 ? "one card" : "three cards";
        const int left = redealsLeft();
        return {
            {"Welcome to Klondike. The aim is to move all 52 cards up to the foundations: one pile for each suit, "
             "from the Ace up to the King.",
             kPointNothing},
            {"These seven columns are the tableau. Build them down in alternating colours: a red 6 on a black 7. "
             "A face-up card moves together with the cards on top of it.",
             kFirstColumn + 3},
            {"The face-down cards are the problem. When you move the last face-up card off a column, the card "
             "under it turns over. Only a King may go into an empty column.",
             kFirstColumn + 6},
            {"The foundations start with the Aces and build up in suit: Ace, 2, 3 and so on to the King.",
             kFirstFoundation},
            {"When nothing else helps, click the stock to turn " + turn + " over onto the waste." +
                 (left < 0 ? " When it runs out, click its empty place to go through the waste again."
                           : left == 0 ? " You may go through it only once." : " You may go through it three times."),
             kStockPile},
            {"The top card of the waste may be played to the tableau or to a foundation.", kWastePile},
            {"To move a card, click it, then click where it goes. Click a card twice to send it to its foundation. "
             "Give up ends the game when you are stuck; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card moving, Card /*onto*/) const override {
        return std::string(isRed(moving) ? "red on black" : "black on red") + ", one lower";
    }
    std::string tip() const override {
        return "Tip: turning up face-down cards matters most.";
    }
    std::string stockHelp() const override {
        if (!piles_[kStockPile].empty()) return "Nothing on the table can move: click the stock to turn more cards.";
        if (stockLegal()) return "The stock is used up: click its empty place to turn the waste over and go through it again.";
        return "";
    }
    std::string stockLog() const override {
        if (piles_[kStockPile].empty()) return "You turn the waste over to make a new stock.";
        return draw() == 1 ? "You turn a card from the stock." : "You turn three cards from the stock.";
    }

    // ---- Computer player ------------------------------------------------------
    // Plays to the foundations, turns up face-down cards, plays from the
    // waste, and turns the stock; gives up after a whole pass through the
    // stock with no progress.
    Action think() const override {
        const auto legal = legalActions(0);
        const Pile& waste = piles_[kWastePile];
        bool kingWaits = !waste.empty() && rk(waste.top()) == kKing;
        for (int c = 0; c < kColumns; ++c) {
            const Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            if (p.down > 0 && p.up() > 0 && rk(p.cards[static_cast<size_t>(p.down)]) == kKing) kingWaits = true;
        }
        Action best;
        int bestScore = 0;
        for (const Action& a : legal) {
            if (a.type != kMove) continue;
            const int from = a.args[0], count = a.args[1], to = a.args[2];
            const Pile& f = piles_[static_cast<size_t>(from)];
            const Pile& t = piles_[static_cast<size_t>(to)];
            int sc = 0;
            if (f.kind == Kind::Foundation) {
                sc = 0;
            } else if (t.kind == Kind::Foundation) {
                sc = 100 + (f.kind == Kind::Tableau && f.up() == 1 && f.down > 0 ? 10 : 0);
            } else if (f.kind == Kind::Waste) {
                sc = 50;
            } else if (count == f.up() && f.down > 0) {
                sc = 80 + f.down; // turns up a card
            } else if (count == f.up() && f.down == 0) {
                // Empties a column: worth it only for a King waiting to come out.
                sc = kingWaits && rk(f.cards[0]) != kKing && !t.empty() ? 30 : 0;
            } else if (count < f.up()) {
                // Uncovers a card that can go to a foundation.
                const Card under = f.fromTop(count);
                for (int fi = 0; fi < 4; ++fi) {
                    const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + fi)];
                    if (fd.empty() ? rk(under) == 1 : sameSuit(under, fd.top()) && rk(under) == rk(fd.top()) + 1)
                        sc = 60;
                }
            }
            if (sc > bestScore) best = a, bestScore = sc;
        }
        if (bestScore > 0) return best;
        const int cycle = (piles_[kStockPile].size() + waste.size() + draw() - 1) / draw() + 2;
        if (stockLegal() && idle_ <= cycle) return {kStock, 0, {}};
        return {kGiveUp, 0, {}};
    }

private:
    int score_ = 0;
    int redeals_ = 0;
    int lastTurn_ = 0; // cards of the last turn still on the waste (draw 3)

    int draw() const { return setup_.opt(kOptDraw) == 1 ? 3 : 1; }
    int scoring() const { return setup_.opt(kOptScoring); }
    // Turning the waste over again: -1 unlimited, else how many times more.
    int redealsLeft() const {
        switch (setup_.opt(kOptPasses)) {
        case 1: return std::max(0, 2 - redeals_);
        case 2: return 0;
        default: return -1;
        }
    }
    static std::string money(int v) { return (v < 0 ? "-$" : "$") + std::to_string(v < 0 ? -v : v); }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Klondike>(s); }

} // namespace

const GameInfo& klondikeInfo() {
    static const GameInfo info{
        "klondike",
        "Klondike",
        "Solitaire",
        "The classic patience: build the foundations up.",
        1,
        1,
        1,
        true,
        {
            {"draw", "Cards turned from the stock", "How many cards each click on the stock turns over.",
             {"One", "Three"}, 0},
            {"passes", "Passes through the stock", "How many times you may go through the stock.",
             {"Unlimited", "Three", "One"}, 0},
            {"scoring", "Scoring", "Standard: points for each useful move. Vegas: $5 a card on the foundations, less $52.",
             {"None", "Standard", "Vegas"}, 1},
            {"back", "Cards back from the foundations", "Whether a card may be moved off a foundation onto a column.",
             {"Allowed", "Not allowed"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
