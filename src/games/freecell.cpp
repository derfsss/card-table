// FreeCell (docs/rules/freecell.md): every card dealt face up into eight
// columns, four free cells holding one card each, foundations built up by
// suit from the Ace.
#include <algorithm>
#include <queue>
#include <unordered_set>

#include "families/solitaire/solitaire.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;

enum Opt { kOptCells, kOptBuild, kOptMulti };
enum Multi { kMultiSupermove = 0, kMultiOne = 1, kMultiRelaxed = 2 };

constexpr std::uint64_t kTutorialSeed = 5;
constexpr int kFirstFoundation = 0, kFirstColumn = 4, kColumns = 8, kFirstCell = kFirstColumn + kColumns;
// The top row sits low enough for its labels ("Free cells", "Foundations").
constexpr float kPitch = 100, kLeft = (kScreenW - (kColumns - 1) * kPitch - kCardW) / 2, kTop = 62, kTableauTop = 184;
constexpr float kGroupGap = 60; // between the free cells and the foundations

class FreeCell : public Solitaire {
public:
    explicit FreeCell(const Setup& s) : Solitaire(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        const int cells = 4 - std::clamp(setup_.opt(kOptCells), 0, 3);
        piles_.resize(static_cast<size_t>(kFirstCell + cells));
        // The cells, a gap, the foundations: the row centred, however many cells.
        const float rowW = static_cast<float>(cells + 4 - 1) * kPitch + kCardW + kGroupGap - (kPitch - kCardW);
        const float rowLeft = (kScreenW - rowW) / 2;
        for (int c = 0; c < cells; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstCell + c)];
            p.kind = Kind::Cell;
            p.x = rowLeft + static_cast<float>(c) * kPitch;
            p.y = kTop;
        }
        for (int f = 0; f < 4; ++f) {
            Pile& p = piles_[static_cast<size_t>(kFirstFoundation + f)];
            p.kind = Kind::Foundation;
            p.x = rowLeft + static_cast<float>(cells + f) * kPitch - (kPitch - kCardW) + kGroupGap;
            p.y = kTop;
        }
        for (int c = 0; c < kColumns; ++c) {
            Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            p.kind = Kind::Tableau;
            p.x = kLeft + c * kPitch;
            p.y = kTableauTop;
        }
        for (size_t i = 0; i < deck.size(); ++i) piles_[kFirstColumn + i % kColumns].cards.push_back(deck[i]);
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<FreeCell>(*this); }

    // Labels over the two groups of the top row, near each group's middle.
    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc = Solitaire::scene(viewer, sel);
        const int cells = static_cast<int>(piles_.size()) - kFirstCell;
        for (Zone& z : sc.zones) {
            if (cells > 0 && z.id == kFirstCell + (cells - 1) / 2) z.label = cells == 1 ? "Free cell" : "Free cells";
            if (z.id == kFirstFoundation + 1) z.label = "Foundations";
        }
        return sc;
    }

    // The most cards that may move as one to `to` now.
    int maxMove(int to) const {
        switch (setup_.opt(kOptMulti)) {
        case kMultiOne: return 1;
        case kMultiRelaxed: return 52;
        default: break;
        }
        int cells = 0, cols = 0;
        for (size_t i = 0; i < piles_.size(); ++i) {
            if (!piles_[i].empty() || static_cast<int>(i) == to) continue;
            if (piles_[i].kind == Kind::Cell) ++cells;
            if (piles_[i].kind == Kind::Tableau) ++cols;
        }
        return (cells + 1) << std::min(cols, 8);
    }

protected:
    int totalCards() const override { return 52; }

    bool bySuit() const { return setup_.opt(kOptBuild) == 1; }
    bool builds(Card upper, Card lower) const {
        return rk(lower) == rk(upper) + 1 && (bySuit() ? sameSuit(lower, upper) : otherColour(lower, upper));
    }

    bool canLift(int from, int count) const override {
        const Pile& p = piles_[static_cast<size_t>(from)];
        if (p.kind == Kind::Cell) return count == 1;
        if (p.kind == Kind::Tableau) return isRun(from, count, bySuit());
        return false;
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(to)];
        const Card base = f.fromTop(count - 1);
        switch (t.kind) {
        case Kind::Foundation:
            if (count != 1) return false;
            if (t.empty()) return rk(base) == 1;
            return sameSuit(base, t.top()) && rk(base) == rk(t.top()) + 1;
        case Kind::Cell: return count == 1 && t.empty() && f.kind != Kind::Cell;
        case Kind::Tableau:
            if (count > maxMove(to)) return false;
            return t.empty() || builds(base, t.top());
        default: return false;
        }
    }

    void addSidebar(std::vector<std::string>& lines) const override {
        int cells = 0;
        for (const Pile& p : piles_)
            if (p.kind == Kind::Cell && p.empty()) ++cells;
        lines.push_back("Free cells empty: " + std::to_string(cells));
        if (setup_.opt(kOptMulti) == kMultiSupermove && !done_) {
            int cols = 0, left = 0;
            for (const Pile& p : piles_) {
                if (p.kind == Kind::Tableau && p.empty()) ++cols;
                if (p.kind != Kind::Foundation) left += p.size();
            }
            // Never more than the cards still to play.
            const int most = (cells + 1) << cols;
            lines.push_back("Cards you can move at once: " + std::to_string(std::min(most, left)) +
                            (cols && most / 2 < left ? " (half that to an empty column)" : ""));
        }
    }

    // ---- Tutorial -------------------------------------------------------------
    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        const int cells = static_cast<int>(piles_.size()) - kFirstCell;
        const std::string build = bySuit() ? "in the same suit: the 6 of Spades on the 7 of Spades"
                                           : "in alternating colours: a red 6 on a black 7";
        std::vector<TutorialNote> t = {
            {"Welcome to FreeCell. The aim is to move all 52 cards up to the foundations: one pile for each suit, "
             "from the Ace up to the King. Every card is face up, so almost every deal can be won.",
             kPointNothing},
            {"These eight columns are the tableau. Only the top card of a column moves, onto a card one higher " +
                 build + ". Any card may go into an empty column.",
             kFirstColumn + 3},
            {"The foundations start with the Aces and build up in suit: Ace, 2, 3 and so on to the King. Cards "
             "never come back down.",
             kFirstFoundation},
        };
        if (cells > 0)
            t.push_back({"These are the free cells. Each holds any one card while you dig out the cards you need. "
                         "Don't fill them all: empty cells keep you free to move.",
                         kFirstCell});
        if (setup_.opt(kOptMulti) == kMultiSupermove)
            t.push_back({"A run in order may move together if the free cells and empty columns would let you move "
                         "it one card at a time. The side panel shows how many cards that is now.",
                         kPointSidebar});
        t.push_back({"To move a card, click it, then click where it goes. Click a card twice to send it to its "
                     "foundation. Give up ends the game when you are stuck; Undo takes moves back.",
                     kPointButtons});
        return t;
    }

    std::string buildReason(Card moving, Card /*onto*/) const override {
        if (bySuit()) return "same suit, one lower";
        return std::string(isRed(moving) ? "red on black" : "black on red") + ", one lower";
    }
    std::string tip() const override {
        return "Tip: free the Aces and 2s, and keep cells and columns empty.";
    }

    // ---- Computer player ------------------------------------------------------
    // Plays safe cards to the foundations at once; otherwise searches ahead
    // (best first, a few thousand positions) for a win, or failing that for
    // the best position it can see, and makes the first move towards it.
    // Gives up when no position it finds is better than the current one.
    Action think() const override {
        if (idle_ > 150) return {kGiveUp, 0, {}};
        const Pos now = toPos();
        for (const Action& a : legalActions(0))
            if (a.type == kMove && piles_[static_cast<size_t>(a.args[2])].kind == Kind::Foundation &&
                safeCard(now, piles_[static_cast<size_t>(a.args[0])].top()))
                return a;
        return search();
    }

private:
    // ---- The search's own compact position -----------------------------------
    struct Pos {
        std::vector<std::vector<Card>> col;
        std::vector<Card> cell; // kNoCard: empty
        int found[4] = {0, 0, 0, 0};
        int onFound() const { return found[0] + found[1] + found[2] + found[3]; }
    };
    // A move in a Pos: where 0..7 are columns, 8.. cells, 100+s the foundation of suit s.
    struct Step {
        int from = 0, count = 1, to = 0;
    };
    struct Node {
        Pos pos;
        int parent = -1, depth = 0, value = 0;
        Step first; // the move from the root that leads here
    };

    static constexpr int kCellBase = 8, kFoundBase = 100;

    bool buildsOn(Card upper, Card lower) const { return builds(upper, lower); }

    Pos toPos() const {
        Pos p;
        for (int c = 0; c < kColumns; ++c) p.col.push_back(piles_[static_cast<size_t>(kFirstColumn + c)].cards);
        for (size_t i = kFirstCell; i < piles_.size(); ++i) p.cell.push_back(piles_[i].top());
        for (int f = 0; f < 4; ++f) {
            const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
            if (!fd.empty()) p.found[suitOf(fd.top()) & 3] = rk(fd.top());
        }
        return p;
    }

    int posMax(const Pos& p, int to) const {
        switch (setup_.opt(kOptMulti)) {
        case kMultiOne: return 1;
        case kMultiRelaxed: return 52;
        default: break;
        }
        int cells = 0, cols = 0;
        for (Card c : p.cell) cells += c == kNoCard;
        for (int c = 0; c < kColumns; ++c) cols += p.col[static_cast<size_t>(c)].empty() && c != to;
        return (cells + 1) << cols;
    }

    static Card& cellAt(Pos& p, int i) { return p.cell[static_cast<size_t>(i - kCellBase)]; }
    static std::vector<Card>& colAt(Pos& p, int i) { return p.col[static_cast<size_t>(i)]; }

    void steps(const Pos& p, std::vector<Step>& out) const {
        out.clear();
        const int cells = static_cast<int>(p.cell.size());
        int freeCell = -1;
        for (int i = 0; i < cells; ++i)
            if (p.cell[static_cast<size_t>(i)] == kNoCard && freeCell < 0) freeCell = kCellBase + i;
        auto toFound = [&](Card c) { return p.found[suitOf(c) & 3] + 1 == rk(c); };
        // From the cells.
        for (int i = 0; i < cells; ++i) {
            const Card c = p.cell[static_cast<size_t>(i)];
            if (c == kNoCard) continue;
            if (toFound(c)) out.push_back({kCellBase + i, 1, kFoundBase + (suitOf(c) & 3)});
            bool toEmpty = false;
            for (int t = 0; t < kColumns; ++t) {
                const auto& tc = p.col[static_cast<size_t>(t)];
                if (tc.empty()) {
                    if (!toEmpty) out.push_back({kCellBase + i, 1, t});
                    toEmpty = true;
                } else if (buildsOn(c, tc.back())) {
                    out.push_back({kCellBase + i, 1, t});
                }
            }
        }
        // From the columns.
        for (int f = 0; f < kColumns; ++f) {
            const auto& fc = p.col[static_cast<size_t>(f)];
            if (fc.empty()) continue;
            const int n = static_cast<int>(fc.size());
            if (toFound(fc.back())) out.push_back({f, 1, kFoundBase + (suitOf(fc.back()) & 3)});
            int run = 1;
            while (run < n && buildsOn(fc[static_cast<size_t>(n - run)], fc[static_cast<size_t>(n - run - 1)])) ++run;
            bool toEmpty = false;
            for (int t = 0; t < kColumns; ++t) {
                if (t == f) continue;
                const auto& tc = p.col[static_cast<size_t>(t)];
                if (tc.empty()) {
                    if (toEmpty) continue;
                    toEmpty = true;
                    // The longest run that fits, unless that is the whole column.
                    const int k = std::min(run, posMax(p, t));
                    if (k < n) out.push_back({f, k, t});
                    if (k > 1 && k - 1 < n) out.push_back({f, 1, t});
                    continue;
                }
                // Only one count can fit on a given card.
                const int need = rk(tc.back()) - 1;
                for (int k = 1; k <= run; ++k)
                    if (rk(fc[static_cast<size_t>(n - k)]) == need && buildsOn(fc[static_cast<size_t>(n - k)], tc.back()) &&
                        k <= posMax(p, t))
                        out.push_back({f, k, t});
            }
            if (freeCell >= 0) out.push_back({f, 1, freeCell});
        }
    }

    static void doStep(Pos& p, const Step& s) {
        std::vector<Card> moving;
        if (s.from >= kCellBase) {
            moving.push_back(cellAt(p, s.from));
            cellAt(p, s.from) = kNoCard;
        } else {
            auto& fc = colAt(p, s.from);
            moving.assign(fc.end() - s.count, fc.end());
            fc.erase(fc.end() - s.count, fc.end());
        }
        if (s.to >= kFoundBase) p.found[s.to - kFoundBase] = rk(moving[0]);
        else if (s.to >= kCellBase) cellAt(p, s.to) = moving[0];
        else colAt(p, s.to).insert(colAt(p, s.to).end(), moving.begin(), moving.end());
    }

    bool safeCard(const Pos& p, Card c) const {
        const int r = rk(c);
        if (p.found[suitOf(c) & 3] + 1 != r) return false;
        if (r <= 2) return true;
        for (int s = 0; s < 4; ++s) {
            const bool other = bySuit() ? s != (suitOf(c) & 3) : (s == kDiamonds || s == kHearts) != isRed(c);
            if (other && p.found[s] < r - 1) return false;
        }
        return true;
    }

    // Plays every safe card to the foundations (the next call does it for real).
    void autoplay(Pos& p) const {
        for (bool again = true; again;) {
            again = false;
            for (Card& c : p.cell)
                if (c != kNoCard && safeCard(p, c)) {
                    p.found[suitOf(c) & 3] = rk(c);
                    c = kNoCard;
                    again = true;
                }
            for (auto& col : p.col)
                while (!col.empty() && safeCard(p, col.back())) {
                    p.found[suitOf(col.back()) & 3] = rk(col.back());
                    col.pop_back();
                    again = true;
                }
        }
    }

    static std::string key(const Pos& p) {
        std::vector<std::string> cols;
        for (const auto& c : p.col) cols.emplace_back(c.begin(), c.end());
        std::sort(cols.begin(), cols.end());
        std::string k;
        for (const auto& c : cols) k += c, k += char(127);
        std::string cells(p.cell.begin(), p.cell.end());
        std::sort(cells.begin(), cells.end());
        k += cells;
        for (int f : p.found) k += char(f);
        return k;
    }

    int value(const Pos& p) const {
        const int on = p.onFound();
        if (on == 52) return 1 << 20;
        int v = 100 * on;
        int cells = 0, cols = 0;
        for (Card c : p.cell) cells += c == kNoCard;
        for (const auto& col : p.col) {
            if (col.empty()) {
                ++cols;
                continue;
            }
            for (size_t i = 1; i < col.size(); ++i)
                if (!buildsOn(col[i], col[i - 1])) v -= 4;
        }
        v += 12 * cells + 30 * cols;
        // How deep the next card of each suit is buried.
        for (int s = 0; s < 4; ++s) {
            const int r = p.found[s];
            if (r >= kKing) continue;
            const Card want = makeCard(s, r == 0 ? kAce : r + 1);
            for (const auto& col : p.col)
                for (size_t i = 0; i < col.size(); ++i)
                    if (col[i] == want) v -= 8 * static_cast<int>(col.size() - 1 - i);
        }
        return v;
    }

    // The real action for a search step from the root.
    Action toAction(const Step& s) const {
        auto pile = [&](int i) {
            if (i >= kFoundBase) {
                int empty = -1;
                for (int f = 0; f < 4; ++f) {
                    const Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
                    if (!fd.empty() && (suitOf(fd.top()) & 3) == i - kFoundBase) return kFirstFoundation + f;
                    if (fd.empty() && empty < 0) empty = kFirstFoundation + f;
                }
                return empty;
            }
            if (i >= kCellBase) return kFirstCell + i - kCellBase;
            return kFirstColumn + i;
        };
        return {kMove, 0, {pile(s.from), s.count, pile(s.to)}};
    }

    Action search() const {
        std::vector<Node> nodes;
        std::unordered_set<std::string> seen;
        using QItem = std::pair<int, int>; // value, node (higher value first)
        std::priority_queue<QItem> open;
        Node root;
        root.pos = toPos();
        root.value = value(root.pos);
        seen.insert(key(root.pos));
        nodes.push_back(root);
        open.push({root.value, 0});
        int bestNode = 0;
        std::vector<Step> st;
        for (int expanded = 0; !open.empty() && expanded < kBudget; ++expanded) {
            const int ni = open.top().second;
            open.pop();
            steps(nodes[static_cast<size_t>(ni)].pos, st);
            for (const Step& s : st) {
                Node child;
                child.pos = nodes[static_cast<size_t>(ni)].pos;
                doStep(child.pos, s);
                autoplay(child.pos);
                if (!seen.insert(key(child.pos)).second) continue;
                child.parent = ni;
                child.depth = nodes[static_cast<size_t>(ni)].depth + 1;
                child.first = ni == 0 ? s : nodes[static_cast<size_t>(ni)].first;
                child.value = value(child.pos) - child.depth; // shorter is better
                const int ci = static_cast<int>(nodes.size());
                const bool win = child.pos.onFound() == 52;
                nodes.push_back(std::move(child));
                if (win) return toAction(nodes.back().first);
                if (nodes.back().value > nodes[static_cast<size_t>(bestNode)].value) bestNode = ci;
                open.push({nodes.back().value, ci});
            }
        }
        if (bestNode == 0) return {kGiveUp, 0, {}};
        const Action a = toAction(nodes[static_cast<size_t>(bestNode)].first);
        return isLegal(a) ? a : Action{kGiveUp, 0, {}};
    }

    static constexpr int kBudget = 3000;
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<FreeCell>(s); }

} // namespace

const GameInfo& freecellInfo() {
    static const GameInfo info{
        "freecell",
        "FreeCell",
        "Solitaire",
        "Every card face up and four free cells.",
        1,
        1,
        1,
        true,
        {
            {"cells", "Free cells", "How many free cells there are: fewer makes the game harder.",
             {"4", "3", "2", "1"}, 0},
            {"build", "Building on the columns", "Alternate colours, or the same suit only (Baker's Game).",
             {"Alternate colours", "Same suit"}, 0},
            {"multi", "Moving several cards",
             "Standard: as many as the free cells and empty columns would let you move one at a time.",
             {"Standard", "One card at a time", "Any number"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
