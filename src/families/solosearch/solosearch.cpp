#include "families/solosearch/solosearch.hpp"

#include <algorithm>
#include <queue>
#include <unordered_set>

namespace ct::solosearch {

using solitaire::kGiveUp;
using solitaire::kMove;
using solitaire::kStock;
using solitaire::rk;
using solitaire::sameSuit;

bool Searching::fitsFoundation(Card c) const {
    for (const Pile& f : piles_) {
        if (f.kind != Kind::Foundation) continue;
        if (f.empty() ? rk(c) == 1 : sameSuit(c, f.top()) && rk(c) == rk(f.top()) + 1) return true;
    }
    return false;
}

bool Searching::safeUp(const Action& a) const {
    if (a.type != kMove) return false;
    const Pile& t = piles_[static_cast<size_t>(a.args[2])];
    return t.kind == Kind::Foundation && rk(piles_[static_cast<size_t>(a.args[0])].top()) <= 2;
}

int Searching::hiddenCards() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind != Kind::Stock) n += p.down;
    return n;
}

int Searching::stockSize() const {
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock) return p.size();
    return 0;
}

int Searching::stockPatience() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock || p.kind == Kind::Waste) n += p.size();
    return n + 2;
}

int Searching::value() const {
    int v = 100 * onFoundations();
    for (const Pile& p : piles_) {
        if (p.kind != Kind::Tableau) continue;
        if (p.empty()) {
            v += emptyWorth();
            continue;
        }
        // Face-down cards, and how well the face-up ones are built.
        v -= 30 * p.down;
        for (int i = p.down + 1; i < p.size(); ++i)
            v += builds(p.cards[static_cast<size_t>(i - 1)], p.cards[static_cast<size_t>(i)]) ? 5 : -1;
        // Cards that could go up now, buried under others.
        for (int i = p.down; i < p.size() - 1; ++i)
            if (fitsFoundation(p.cards[static_cast<size_t>(i)])) v -= 4 * (p.size() - 1 - i);
    }
    return v;
}

int Searching::advance() const {
    int n = 2 * onFoundations() - hiddenCards();
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock || p.kind == Kind::Waste) n -= p.size();
    return n;
}

void Searching::doApply(const Action& a) {
    Solitaire::doApply(a);
    const int n = advance();
    if (n > bestAdvance_) {
        bestAdvance_ = n;
        stale_ = 0;
    } else {
        ++stale_;
    }
}

void Searching::hideFrom(int seat, tabletop::Rng& rng) {
    if (!stockKnown()) {
        Solitaire::hideFrom(seat, rng);
        return;
    }
    // The stock's cards are known (seen on an earlier pass, or on show):
    // only the other face-down cards are shuffled.
    std::vector<Card*> slots;
    for (Pile& p : piles_)
        if (p.kind != Kind::Stock)
            for (int i = 0; i < p.down && i < p.size(); ++i) slots.push_back(&p.cards[static_cast<size_t>(i)]);
    shuffleSlots(slots, rng);
}

std::string Searching::key() const {
    std::string k;
    for (const Pile& p : piles_) {
        k += char(p.down);
        for (Card c : p.cards) k += char(c);
        k += char(127);
    }
    return k;
}

std::vector<Action> Searching::candidates(bool withStock) const {
    std::vector<Action> v;
    for (const Action& a : legalActions(0))
        if (a.type == kMove && piles_[static_cast<size_t>(a.args[0])].kind != Kind::Foundation) v.push_back(a);
    if (withStock && stockKnown() && stockLegal()) v.push_back({kStock, 0, {}});
    return v;
}

std::unique_ptr<Searching> Searching::lean() const {
    auto c = copy();
    c->log_.clear();
    c->history_.clear();
    return c;
}

Action Searching::aiAction(int seat, int level, tabletop::Rng& rng) const {
    if (done_ || seat != 0) return {};
    return choose(level, &rng);
}

Action Searching::choose(int level, tabletop::Rng* rng) const {
    const Action giveUp{kGiveUp, 0, {}};
    if (stale_ > 400) return giveUp;
    const auto moves = candidates(false);
    if (level >= 2)
        for (const Action& a : moves)
            if (safeUp(a)) return a;
    const int now = value();
    Action out;
    if (level == 2 && search(now, searchBudget() / 10, false, out)) return out;
    if (level >= 3 && (splitRoot() ? searchEach(now, searchBudget(), out) : search(now, searchBudget(), true, out)))
        return out;
    // One move ahead: the moves that make the position better.
    std::vector<std::pair<int, Action>> better;
    const auto base = lean();
    for (const Action& a : moves) {
        auto c = base->copy();
        c->apply(a);
        if (c->won()) return a;
        const int v = c->value();
        if (v > now) better.push_back({v, a});
    }
    if (!better.empty()) {
        if (level <= 1 && rng && rng->below(2) == 0)
            return better[static_cast<size_t>(rng->below(static_cast<int>(better.size())))].second;
        size_t best = 0;
        for (size_t i = 1; i < better.size(); ++i)
            if (better[i].first > better[best].first) best = i;
        return better[best].second;
    }
    // Cards still in the stock are always worth turning; going through it again only after progress.
    if (stockLegal() && (stockSize() > 0 || stale_ <= stockPatience())) return {kStock, 0, {}};
    return giveUp;
}

int Searching::explore(const Searching& root, int budget, bool withStock, Action* first) {
    constexpr int kWin = 1 << 28;
    struct Node {
        std::unique_ptr<Searching> g;
        int depth = 0;
        Action first;
    };
    std::vector<Node> nodes;
    std::unordered_set<std::string> seen;
    std::priority_queue<std::pair<int, int>> open;
    const int rootValue = root.value();
    nodes.push_back({root.copy(), 0, {}});
    seen.insert(root.key());
    open.push({rootValue, 0});
    int bestValue = rootValue;
    for (int expanded = 0; !open.empty() && expanded < budget; ++expanded) {
        const int ni = open.top().second;
        open.pop();
        const Searching& cur = *nodes[static_cast<size_t>(ni)].g;
        for (const Action& a : cur.candidates(withStock)) {
            auto c = cur.copy();
            c->apply(a);
            c->log_.clear();
            c->history_.clear();
            if (!seen.insert(c->key()).second) continue;
            const Action toward = ni == 0 ? a : nodes[static_cast<size_t>(ni)].first;
            const int depth = nodes[static_cast<size_t>(ni)].depth + 1;
            if (c->won()) {
                if (first) *first = toward;
                return kWin - depth;
            }
            const int v = c->value() - depth;
            if (v > bestValue) {
                bestValue = v;
                if (first) *first = toward;
            }
            const int idx = static_cast<int>(nodes.size());
            nodes.push_back({std::move(c), depth, toward});
            open.push({v, idx});
        }
    }
    return bestValue;
}

bool Searching::search(int now, int budget, bool withStock, Action& out) const {
    Action first{-1, 0, {}};
    const int v = explore(*lean(), budget, withStock, &first);
    if (v <= now || first.type < 0) return false;
    out = first;
    return isLegal(out);
}

bool Searching::searchEach(int now, int budget, Action& out) const {
    const auto base = lean();
    const auto moves = base->candidates(true);
    if (moves.empty()) return false;
    const int each = std::max(8, budget / static_cast<int>(moves.size()));
    int bestValue = now;
    bool found = false;
    for (const Action& a : moves) {
        auto c = base->copy();
        c->apply(a);
        c->log_.clear();
        c->history_.clear();
        if (c->won()) {
            out = a;
            return true;
        }
        const int v = explore(*c, each, true, nullptr) - 1;
        if (v > bestValue) {
            bestValue = v;
            out = a;
            found = true;
        }
    }
    return found && isLegal(out);
}

} // namespace ct::solosearch
