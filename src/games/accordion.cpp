// Accordion (docs/rules/accordion.md): the pack in a row; a pile may go
// onto the pile next to it on the left, or three to the left, when their
// top cards match in suit or rank. Win by squeezing the row into one pile.
#include <algorithm>
#include <unordered_map>

#include "families/patience/patience.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace patience;

enum Opt { kOptDeal };
constexpr int kMove = 1, kDeal = 2; // {kMove, 0, {pile, 1 or 3}}, {kDeal, 0}
constexpr int kStockZone = 100;
constexpr int kPerRow = 13;
// Low enough for the labels over the first row.
constexpr float kPitchX = 92, kPitchY = 136, kLeft = (kScreenW - (kPerRow - 1) * kPitchX - kCardW) / 2, kTop = 60;
constexpr std::uint64_t kTutorialSeed = 4;

bool matches(Card a, Card b) { return suitOf(a) == suitOf(b) || rankOf(a) == rankOf(b); }

class Accordion : public Patience {
public:
    explicit Accordion(const Setup& s) : Patience(s) {
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        if (oneAtATime()) {
            // The first card goes out; the rest wait in the stock (top last).
            stock_.assign(deck.rbegin(), deck.rend() - 1);
            row_.push_back({deck[0]});
        } else {
            for (Card c : deck) row_.push_back({c});
        }
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Accordion>(*this); }

    // Test only: the row's piles, left to right. When dealing one at a
    // time, the last entry is the stock instead (top card last).
    void testLayout(const std::vector<std::vector<Card>>& piles) override {
        row_.assign(piles.begin(), piles.end());
        stock_.clear();
        if (oneAtATime() && !row_.empty()) {
            stock_ = row_.back();
            row_.pop_back();
        }
        done_ = won_ = false;
        lastPile_ = -1;
    }

    std::string resultText() const override {
        if (won_) return "You won! All 52 cards are in one pile.";
        const int n = static_cast<int>(row_.size()) + (stock_.empty() ? 0 : 1);
        std::string s = "You lost: " + countOf(static_cast<int>(row_.size()), "pile") + " left";
        if (!stock_.empty()) s += " and " + countOf(static_cast<int>(stock_.size()), "card") + " not dealt";
        s += ".";
        if (n <= 5 && stock_.empty()) s += " Five or fewer is a good result.";
        return s;
    }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const int chosen = viewer == 0 ? selected(sel) : -1;
        for (size_t i = 0; i < row_.size(); ++i) {
            const int p = static_cast<int>(i);
            Zone z;
            z.id = p;
            z.lay = Lay::Pile;
            z.x = kLeft + static_cast<float>(p % kPerRow) * kPitchX;
            z.y = kTop + static_cast<float>(p / kPerRow) * kPitchY;
            z.count = static_cast<int>(row_[i].size());
            SceneCard c;
            c.card = row_[i].back();
            c.sel = p == chosen;
            if (!done_ && viewer == 0) {
                if (chosen >= 0) c.dim = p != chosen && !isLegal({kMove, 0, {chosen, chosen - p}});
                else c.dim = !canMove(p);
            }
            c.glow = p == lastPile_ && chosen < 0;
            z.cards.push_back(c);
            // The row is one line wrapped round: number the ends of each
            // line, with arrows where it runs on to the next.
            const int n = static_cast<int>(row_.size());
            const bool rowStart = p % kPerRow == 0, rowEnd = p % kPerRow == kPerRow - 1 || p == n - 1;
            const std::string num = std::to_string(p + 1);
            if (rowStart && p > 0) z.label = "-> " + num;
            else if (rowEnd && p < n - 1) z.label = num + " ->";
            else if (rowStart || rowEnd) z.label = num;
            sc.zones.push_back(z);
        }
        if (oneAtATime()) {
            Zone z;
            z.id = kStockZone;
            z.lay = Lay::Pile;
            z.x = kLeft;
            z.y = kTop + 4 * kPitchY + 12;
            z.label = "Stock";
            z.showEmpty = true;
            z.target = !done_ && isLegal({kDeal, 0, {}});
            for (size_t i = 0; i < stock_.size(); ++i) {
                SceneCard c;
                c.up = false;
                z.cards.push_back(c);
            }
            sc.zones.push_back(z);
        }
        addGiveUp(sc, sel);
        sc.prompt = standardPrompt(viewer, sel);
        if (sc.prompt.empty()) {
            if (chosen >= 0)
                sc.prompt = "Click the pile the " + cardName(row_[static_cast<size_t>(chosen)].back()) +
                            " should go on: the next one to its left, or three to its left.";
            else if (isLegal({kDeal, 0, {}}))
                sc.prompt = "No pile can move: click the stock to deal the next card.";
            else
                sc.prompt = "Click a pile to move it onto a matching pile one or three places to its left.";
        }
        sc.sidebar.push_back("Moves: " + std::to_string(moves_));
        sc.sidebar.push_back("Piles: " + std::to_string(row_.size()));
        if (oneAtATime()) sc.sidebar.push_back("Cards still to deal: " + std::to_string(stock_.size()));
        return sc;
    }

    PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const override {
        PickResult r;
        if (done_ || viewer != 0) return r;
        if (pickGiveUp(sel, p, r)) return r;
        auto act = [&](const Action& a) {
            sel.clear();
            if (!isLegal(a)) return;
            r.act = true;
            r.action = a;
        };
        if (p.zone == kStockZone) {
            act({kDeal, 0, {}});
            return r;
        }
        const int n = static_cast<int>(row_.size());
        if (p.kind == Pick::ButtonPick || p.zone < 0 || p.zone >= n) {
            sel.clear();
            return r;
        }
        const int chosen = selected(sel);
        if (chosen >= 0) {
            if (p.zone == chosen) {
                // Clicked again: goes where it can if there is only one place.
                const bool one = isLegal({kMove, 0, {chosen, 1}}), three = isLegal({kMove, 0, {chosen, 3}});
                if (one != three) act({kMove, 0, {chosen, one ? 1 : 3}});
                else sel.clear();
                return r;
            }
            const Action m{kMove, 0, {chosen, chosen - p.zone}};
            if (isLegal(m)) {
                act(m);
                return r;
            }
        }
        sel.clear();
        if (canMove(p.zone)) sel = {{Pick::CardPick, p.zone, 0, -1}};
        return r;
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        std::vector<TutorialNote> t = {
            {"Welcome to Accordion. The pack is laid out in a row, read like a book: left to right, then on to "
             "the next line. The aim is to squeeze the whole row into a single pile.",
             kPointNothing},
            {"A pile may go on top of the pile next to it on the left, or the pile three places to its left, "
             "when their top cards are the same suit or the same rank.",
             oneAtATime() ? 0 : 1},
            {"The whole pile moves, and the gap closes up, so the piles after it shift along. That makes new "
             "matches: often a better move appears further along the row.",
             oneAtATime() ? kPointNothing : 3},
        };
        if (oneAtATime())
            t.push_back({"Here the cards are dealt one at a time from the stock. You may deal the next card only "
                         "when no pile can move.",
                         kStockZone});
        t.push_back({"Click a pile, then the pile it goes on. Piles that can't move now are greyed. Give up ends "
                     "the game; Undo takes moves back.",
                     kPointButtons});
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (done_ || seat != 0) return resultText();
        const auto moves = moveList();
        std::string s;
        int shown = 0;
        for (const Action& a : moves) {
            if (a.type != kMove) continue;
            const int from = a.args[0], d = a.args[1];
            const Card c = row_[static_cast<size_t>(from)].back(), t = row_[static_cast<size_t>(from - d)].back();
            s += shown == 0 ? "The " : " Or the ";
            s += cardName(c) + " can go on the " + cardName(t) + (d == 1 ? " next to it" : ", three to its left") +
                 " (" + (rankOf(c) == rankOf(t) ? "same rank" : "same suit") + ").";
            if (++shown == 2) break;
        }
        if (shown == 0) {
            if (isLegal({kDeal, 0, {}})) return "No pile can move: deal the next card from the stock.";
            return "No pile can move.";
        }
        if (moves.size() > 2) s += " There are " + std::to_string(moves.size()) + " moves in all.";
        return s + " Tip: look at what each move would make possible next; moves at the right end of the row disturb less.";
    }

protected:
    bool legal(const Action& a) const override {
        if (a.type == kDeal) return a.args.empty() && !stock_.empty() && !anyMove();
        if (a.type != kMove || a.args.size() != 2) return false;
        const int from = a.args[0], d = a.args[1];
        if (d != 1 && d != 3) return false;
        if (from - d < 0 || from >= static_cast<int>(row_.size())) return false;
        return matches(row_[static_cast<size_t>(from)].back(), row_[static_cast<size_t>(from - d)].back());
    }

    std::vector<Action> moveList() const override {
        std::vector<Action> v;
        for (int p = 0; p < static_cast<int>(row_.size()); ++p)
            for (int d : {1, 3})
                if (legal({kMove, 0, {p, d}})) v.push_back({kMove, 0, {p, d}});
        if (v.empty() && !stock_.empty()) v.push_back({kDeal, 0, {}});
        return v;
    }

    void play(const Action& a) override {
        if (a.type == kDeal) {
            row_.push_back({stock_.back()});
            stock_.pop_back();
            say("You deal the " + cardName(row_.back().back()) + ".");
            lastPile_ = static_cast<int>(row_.size()) - 1;
        } else {
            const int from = a.args[0], d = a.args[1];
            auto& src = row_[static_cast<size_t>(from)];
            auto& dst = row_[static_cast<size_t>(from - d)];
            const Card c = src.back(), t = dst.back();
            say("The " + cardName(c) + (src.size() > 1 ? " (a pile of " + std::to_string(src.size()) + ")" : "") +
                " goes on the " + cardName(t) + (d == 1 ? " next to it." : ", three to its left."));
            dst.insert(dst.end(), src.begin(), src.end());
            row_.erase(row_.begin() + from);
            lastPile_ = from - d;
        }
        if (row_.size() == 1 && stock_.empty()) finish(true);
        else if (moveList().empty()) finish(false);
    }

    // ---- Computer players -------------------------------------------------------
    // Beginner: any move. Normal: the move that leaves the most moves open,
    // preferring the right end. Expert: searches ahead (depth first, a few
    // thousand positions) for the line that leaves the fewest piles.
    Action think(int level, tabletop::Rng& rng) const override {
        const auto moves = moveList();
        if (moves.empty()) return {kGiveUp, 0, {}};
        if (moves.size() == 1 || level <= 1) return anyOf(moves, rng);
        if (level == 2) {
            Action best = moves[0];
            int bestScore = -1;
            for (const Action& a : moves) {
                if (a.type != kMove) continue;
                Accordion c(*this);
                c.applyMove(a.args[0], a.args[1]);
                const int sc = 10 * static_cast<int>(c.moveList().size()) + a.args[0] / 4 + (a.args[1] == 3 ? 2 : 0);
                if (sc > bestScore) best = a, bestScore = sc;
            }
            return best;
        }
        return search(moves);
    }

    void hideFrom(int /*seat*/, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<std::vector<Card>> row_; // left to right; each pile's top card last
    std::vector<Card> stock_;            // one at a time: cards still to deal, top last
    int lastPile_ = -1;

    bool oneAtATime() const { return setup_.opt(kOptDeal) == 1; }

    int selected(const std::vector<Pick>& sel) const {
        if (sel.size() != 1 || sel[0].kind != Pick::CardPick) return -1;
        const int z = sel[0].zone;
        return z >= 0 && z < static_cast<int>(row_.size()) ? z : -1;
    }
    bool canMove(int p) const { return legal({kMove, 0, {p, 1}}) || legal({kMove, 0, {p, 3}}); }
    bool anyMove() const {
        for (int p = 1; p < static_cast<int>(row_.size()); ++p)
            if (canMove(p)) return true;
        return false;
    }
    void applyMove(int from, int d) {
        auto& src = row_[static_cast<size_t>(from)];
        auto& dst = row_[static_cast<size_t>(from - d)];
        dst.insert(dst.end(), src.begin(), src.end());
        row_.erase(row_.begin() + from);
    }

    // The search works on the top cards only (what is under them never matters).
    struct Searcher {
        std::unordered_map<std::string, int> seen; // position -> fewest piles found from it
        int budget = 0;
        int best(std::string& tops) {
            const int n = static_cast<int>(tops.size());
            if (n == 1 || budget <= 0) return n;
            auto it = seen.find(tops);
            if (it != seen.end()) return it->second;
            --budget;
            int bestN = n;
            for (int p = n - 1; p >= 1 && bestN > 1; --p)
                for (int d : {1, 3}) {
                    if (p - d < 0) continue;
                    const Card a = static_cast<unsigned char>(tops[static_cast<size_t>(p)]);
                    const Card b = static_cast<unsigned char>(tops[static_cast<size_t>(p - d)]);
                    if (!matches(a, b)) continue;
                    std::string next = tops;
                    next[static_cast<size_t>(p - d)] = next[static_cast<size_t>(p)];
                    next.erase(static_cast<size_t>(p), 1);
                    bestN = std::min(bestN, best(next));
                }
            seen[tops] = bestN;
            return bestN;
        }
    };

    Action search(const std::vector<Action>& moves) const {
        std::string tops;
        for (const auto& p : row_) tops += static_cast<char>(p.back());
        Searcher s;
        s.budget = kBudget;
        Action bestA = moves[0];
        int bestN = 1 << 20;
        for (const Action& a : moves) {
            if (a.type != kMove) continue;
            const int p = a.args[0], d = a.args[1];
            std::string next = tops;
            next[static_cast<size_t>(p - d)] = next[static_cast<size_t>(p)];
            next.erase(static_cast<size_t>(p), 1);
            s.budget = std::max(s.budget, kBudget / 8); // every first move gets a look
            const int n = s.best(next);
            if (n < bestN) bestA = a, bestN = n;
        }
        return bestA;
    }

    static constexpr int kBudget = 6000;
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Accordion>(s); }

} // namespace

const GameInfo& accordionInfo() {
    static const GameInfo info{
        "accordion",
        "Accordion",
        "Solitaire",
        "Squeeze the whole pack into one pile.",
        1,
        1,
        1,
        true,
        {
            {"deal", "Dealing", "All at once (the usual rules), or one card at a time, dealing only when no pile can move.",
             {"All at once", "One at a time"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
