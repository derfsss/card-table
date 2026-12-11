// Spider (docs/rules/spider.md): two packs, ten columns, build down in any
// suit but move only runs of one suit; a King-to-Ace run of one suit goes
// off to a foundation. The stock deals one more card to every column.
#include <algorithm>
#include <queue>
#include <unordered_set>

#include "families/solitaire/solitaire.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace solitaire;

enum Opt { kOptSuits, kOptDeal, kOptScoring };

constexpr std::uint64_t kTutorialSeed = 1; // with one suit: won by the Normal computer player
constexpr int kStockPile = 0, kFirstFoundation = 1, kFoundations = 8, kFirstColumn = 9, kColumns = 10;
constexpr float kPitch = 100, kLeft = (kScreenW - (kColumns - 1) * kPitch - kCardW) / 2, kTop = 44, kTableauTop = 168;

class Spider : public Solitaire {
public:
    explicit Spider(const Setup& s) : Solitaire(s) {
        std::vector<Card> deck;
        static const int suits4[] = {kClubs, kDiamonds, kHearts, kSpades};
        static const int suits2[] = {kSpades, kHearts};
        const int nSuits = setup_.opt(kOptSuits) == 2 ? 1 : setup_.opt(kOptSuits) == 1 ? 2 : 4;
        for (int k = 0; k < 8; ++k) {
            const int suit = nSuits == 4 ? suits4[k % 4] : nSuits == 2 ? suits2[k % 2] : kSpades;
            for (int r = 2; r <= kAce; ++r) deck.push_back(makeCard(suit, r));
        }
        rng_.shuffle(deck);
        piles_.resize(kFirstColumn + kColumns);
        piles_[kStockPile].kind = Kind::Stock;
        piles_[kStockPile].x = kLeft;
        piles_[kStockPile].y = kTop;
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
            const int n = c < 4 ? 6 : 5;
            for (int k = 0; k < n; ++k) p.cards.push_back(deck[next++]);
            p.down = n - 1;
        }
        piles_[kStockPile].cards.assign(deck.begin() + static_cast<long>(next), deck.end());
        finishDeal();
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Spider>(*this); }

protected:
    int totalCards() const override { return 104; }

    bool canLift(int from, int count) const override {
        return piles_[static_cast<size_t>(from)].kind == Kind::Tableau && isRun(from, count, true);
    }

    bool canMove(int from, int count, int to) const override {
        const Pile& t = piles_[static_cast<size_t>(to)];
        if (t.kind != Kind::Tableau) return false;
        if (t.empty()) return true;
        return rk(t.top()) == rk(piles_[static_cast<size_t>(from)].fromTop(count - 1)) + 1;
    }

    bool anyEmptyColumn() const {
        for (int c = 0; c < kColumns; ++c)
            if (piles_[static_cast<size_t>(kFirstColumn + c)].empty()) return true;
        return false;
    }

    bool stockLegal() const override {
        if (piles_[kStockPile].empty()) return false;
        return setup_.opt(kOptDeal) == 1 || !anyEmptyColumn();
    }

    void doStock() override {
        auto& stock = piles_[kStockPile].cards;
        for (int c = 0; c < kColumns && !stock.empty(); ++c) {
            piles_[static_cast<size_t>(kFirstColumn + c)].cards.push_back(stock.back());
            stock.pop_back();
        }
    }

    // A whole run, King down to Ace in one suit, goes to a foundation.
    void settle() override {
        for (int c = 0; c < kColumns; ++c) {
            const int col = kFirstColumn + c;
            Pile& p = piles_[static_cast<size_t>(col)];
            if (p.up() < 13 || rk(p.top()) != 1 || !isRun(col, 13, true)) continue;
            for (int f = 0; f < kFoundations; ++f) {
                Pile& fd = piles_[static_cast<size_t>(kFirstFoundation + f)];
                if (!fd.empty()) continue;
                say(std::string("A run of ") + suitName(suitOf(p.top())) + " from King to Ace is finished.");
                for (int k = 0; k < 13; ++k) {
                    fd.cards.push_back(p.cards.back()); // Ace first: the King ends on top
                    p.cards.pop_back();
                }
                break;
            }
        }
    }

    int autoTarget(int from, int count) const override {
        // Same suit first, then any card, then an empty column.
        int best = -1, bestScore = 0;
        const Card base = piles_[static_cast<size_t>(from)].fromTop(count - 1);
        for (int c = 0; c < kColumns; ++c) {
            const int to = kFirstColumn + c;
            if (!isLegal({kMove, 0, {from, count, to}})) continue;
            const Pile& t = piles_[static_cast<size_t>(to)];
            const int sc = t.empty() ? 1 : sameSuit(t.top(), base) ? 3 : 2;
            if (sc > bestScore) best = to, bestScore = sc;
        }
        return best;
    }

    int runs() const { return onFoundations() / 13; }
    int score() const { return 500 - moves_ + 100 * runs(); }
    bool scoring() const { return setup_.opt(kOptScoring) == 1; }

    void addSidebar(std::vector<std::string>& lines) const override {
        lines.push_back("Runs finished: " + std::to_string(runs()) + " of 8");
        lines.push_back("Deals left in the stock: " + std::to_string(piles_[kStockPile].size() / kColumns));
        if (scoring()) lines.push_back("Score: " + std::to_string(score()));
    }

    std::string lostText() const override { return std::to_string(runs()) + " of 8 runs finished"; }
    std::string extraResult() const override { return scoring() ? "Score: " + std::to_string(score()) + "." : ""; }

    std::string stockHint() const override {
        if (piles_[kStockPile].empty()) return "";
        if (!stockLegal()) return " Fill the empty columns before dealing.";
        return " Click the stock to deal a row.";
    }

    // ---- Tutorial -------------------------------------------------------------
    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        return {
            {"Welcome to Spider. The aim is to build eight runs, each from King down to Ace in one suit. A finished "
             "run leaves the table by itself; when all eight are gone, you have won.",
             kPointNothing},
            {"These ten columns are the tableau. Any card may go on a card one higher, of any suit: a 6 on any 7. "
             "But cards move together only when they are a run in one suit.",
             kFirstColumn + 4},
            {"When you move the last face-up card off a column, the card under it turns over. Any card or one-suit "
             "run may go into an empty column.",
             kFirstColumn + 9},
            {"Finished runs, King to Ace in one suit, go here.", kFirstFoundation},
            {"When you are stuck, click the stock to deal a new row: one card onto every column. There are five "
             "deals." +
                 std::string(setup_.opt(kOptDeal) == 0 ? " Every column must have a card before you deal." : ""),
             kStockPile},
            {"To move cards, click a card, then click where it goes. Click it twice to let the game choose. Give up "
             "ends the game when you are stuck; Undo takes moves back.",
             kPointButtons},
        };
    }

    std::string buildReason(Card moving, Card onto) const override {
        return sameSuit(moving, onto) ? "same suit, one lower" : "any suit, one lower";
    }
    std::string tip() const override {
        return "Tip: build in one suit where you can: only one-suit runs move together.";
    }
    std::string stockHelp() const override {
        if (stockLegal()) return "Nothing useful moves on the table: click the stock to deal a new row.";
        if (!piles_[kStockPile].empty())
            return "Fill the empty column first (any card or one-suit run can go there); then you can deal.";
        return "";
    }
    std::string stockLog() const override { return "You deal a new row."; }

    // ---- Computer player ------------------------------------------------------
    // Searches the moves on the table (best first, a couple of thousand
    // positions; face-down cards count as unknown even when turned up) for
    // finished runs, turned-up cards and cards on the next card of their
    // suit, and makes the first move towards the best position found. When
    // nothing improves it deals (filling empty columns first if the rules
    // say so), and gives up when the stock is gone too.
    Action think() const override {
        if (idle_ > 300) return {kGiveUp, 0, {}};
        Action a;
        if (search(a)) return a;
        if (stockLegal()) return {kStock, 0, {}};
        if (!piles_[kStockPile].empty() && fillMove(a)) return a;
        return {kGiveUp, 0, {}};
    }

private:
    static constexpr Card kUnknown = -2;
    static constexpr int kBudget = 500;

    struct Col {
        int down = 0;
        std::vector<Card> up; // kUnknown: a card turned up during the search
    };
    struct Node {
        std::vector<Col> col;
        int runs = 0, value = 0, depth = 0;
        Action first;
    };

    // Same-suit, descending, known: may move together.
    static bool link(Card lower, Card upper) {
        return lower >= 0 && upper >= 0 && sameSuit(lower, upper) && rk(lower) == rk(upper) + 1;
    }

    // The fill before a deal: the smallest run not already on the next card of its suit.
    bool fillMove(Action& out) const {
        int bestScore = -10000;
        for (const Action& a : legalActions(0)) {
            if (a.type != kMove || !piles_[static_cast<size_t>(a.args[2])].empty()) continue;
            const Pile& f = piles_[static_cast<size_t>(a.args[0])];
            const int count = a.args[1];
            if (count >= f.size()) continue;
            // Best: a whole run that turns up a card; worst: splitting a run.
            const bool splits = count < f.up() && isRun(a.args[0], count + 1, true);
            const int sc = -count + (count == f.up() ? 50 : 0) - (splits ? 100 : 0);
            if (sc > bestScore) out = a, bestScore = sc;
        }
        return bestScore > -10000;
    }

    int value(const Node& n) const {
        // Empty columns count only where they can't stop a deal.
        const bool emptyGood = piles_[kStockPile].empty() || setup_.opt(kOptDeal) == 1;
        int v = 1000 * n.runs - 4 * n.depth;
        for (const Col& c : n.col) {
            v -= 60 * c.down;
            if (c.up.empty() && c.down == 0) v += emptyGood ? 100 : -15; // else it must be filled again
            for (size_t i = 1; i < c.up.size(); ++i)
                if (link(c.up[i - 1], c.up[i])) v += 10;
        }
        return v;
    }

    static std::string key(const Node& n) {
        std::vector<std::string> cols;
        for (const Col& c : n.col) {
            std::string s(1, char(c.down));
            for (Card x : c.up) s += char(x < 0 ? 127 : x);
            cols.push_back(s);
        }
        std::sort(cols.begin(), cols.end());
        std::string k;
        for (const auto& s : cols) k += s, k += char(126);
        return k;
    }

    // Removes finished runs and turns up (unknown) cards.
    static void tidy(Node& n) {
        for (Col& c : n.col) {
            const size_t m = c.up.size();
            if (m >= 13 && c.up[m - 1] >= 0 && rk(c.up[m - 1]) == 1) {
                bool run = true;
                for (size_t i = m - 13; i + 1 < m && run; ++i) run = link(c.up[i], c.up[i + 1]);
                if (run) {
                    c.up.resize(m - 13);
                    ++n.runs;
                }
            }
            if (c.up.empty() && c.down > 0) {
                --c.down;
                c.up.push_back(kUnknown);
            }
        }
    }

    bool search(Action& out) const {
        std::vector<Node> nodes;
        std::unordered_set<std::string> seen;
        std::priority_queue<std::pair<int, int>> open;
        Node root;
        for (int c = 0; c < kColumns; ++c) {
            const Pile& p = piles_[static_cast<size_t>(kFirstColumn + c)];
            root.col.push_back({p.down, std::vector<Card>(p.cards.begin() + p.down, p.cards.end())});
        }
        root.value = value(root);
        seen.insert(key(root));
        nodes.push_back(root);
        open.push({root.value, 0});
        int best = 0;
        for (int expanded = 0; !open.empty() && expanded < kBudget; ++expanded) {
            const int ni = open.top().second;
            open.pop();
            const Node cur = nodes[static_cast<size_t>(ni)];
            for (int f = 0; f < kColumns; ++f) {
                const Col& fc = cur.col[static_cast<size_t>(f)];
                const int m = static_cast<int>(fc.up.size());
                if (m == 0 || fc.up.back() < 0) continue;
                int run = 1;
                while (run < m && link(fc.up[static_cast<size_t>(m - run - 1)], fc.up[static_cast<size_t>(m - run)])) ++run;
                bool toEmpty = false;
                for (int t = 0; t < kColumns; ++t) {
                    if (t == f) continue;
                    const Col& tc = cur.col[static_cast<size_t>(t)];
                    int k = run; // to an empty column: the whole run
                    if (tc.up.empty()) {
                        if (tc.down > 0 || toEmpty || (k == m && fc.down == 0)) continue;
                        toEmpty = true;
                    } else {
                        // Onto a card: only the part of the run starting one rank below it.
                        if (tc.up.back() < 0) continue;
                        k = rk(tc.up.back()) - rk(fc.up.back());
                        if (k < 1 || k > run) continue;
                    }
                    Node child = cur;
                    auto& src = child.col[static_cast<size_t>(f)].up;
                    auto& dst = child.col[static_cast<size_t>(t)].up;
                    dst.insert(dst.end(), src.end() - k, src.end());
                    src.erase(src.end() - k, src.end());
                    tidy(child);
                    if (!seen.insert(key(child)).second) continue;
                    child.depth = cur.depth + 1;
                    child.first = ni == 0 ? Action{kMove, 0, {kFirstColumn + f, k, kFirstColumn + t}} : cur.first;
                    child.value = value(child);
                    const int ci = static_cast<int>(nodes.size());
                    if (child.value > nodes[static_cast<size_t>(best)].value) best = ci;
                    open.push({child.value, ci});
                    nodes.push_back(std::move(child));
                }
            }
        }
        if (best == 0) return false;
        out = nodes[static_cast<size_t>(best)].first;
        return isLegal(out);
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Spider>(s); }

} // namespace

const GameInfo& spiderInfo() {
    static const GameInfo info{
        "spider",
        "Spider",
        "Solitaire",
        "Build runs from King to Ace in two packs.",
        1,
        1,
        1,
        true,
        {
            {"suits", "Suits", "How many suits the two packs' 104 cards are made of: fewer is easier.",
             {"Four", "Two", "One"}, 0},
            {"deal", "Dealing a new row", "Whether the stock may be dealt while a column is empty.",
             {"Only with no empty column", "Any time"}, 0},
            {"scoring", "Scoring", "Start at 500, lose 1 a move, gain 100 for each run finished.",
             {"None", "Score"}, 1},
        },
        &create,
        kTutorialSeed,
        {2, 0, 1}, // the tutorial: one suit, so it can be won
    };
    return info;
}

} // namespace ct
