#include "families/patience/patience.hpp"

#include <algorithm>
#include <queue>
#include <unordered_set>

namespace ct::patience {

using solitaire::kGiveUp;
using solitaire::kMove;
using solitaire::kStock;
using solitaire::rk;
using solitaire::sameSuit;

bool Patience::fitsFoundation(Card c) const {
    for (const Pile& f : piles_) {
        if (f.kind != Kind::Foundation) continue;
        if (f.empty() ? rk(c) == 1 : sameSuit(c, f.top()) && rk(c) == rk(f.top()) + 1) return true;
    }
    return false;
}

bool Patience::safeUp(const Action& a) const {
    if (a.type != kMove) return false;
    const Pile& t = piles_[static_cast<size_t>(a.args[2])];
    return t.kind == Kind::Foundation && rk(piles_[static_cast<size_t>(a.args[0])].top()) <= 2;
}

int Patience::hiddenCards() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind != Kind::Stock) n += p.down;
    return n;
}

int Patience::stockSize() const {
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock) return p.size();
    return 0;
}

int Patience::stockPatience() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock || p.kind == Kind::Waste) n += p.size();
    return n + 2;
}

int Patience::value() const {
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

int Patience::advance() const {
    int n = 2 * onFoundations() - hiddenCards();
    for (const Pile& p : piles_)
        if (p.kind == Kind::Stock || p.kind == Kind::Waste) n -= p.size();
    return n;
}

void Patience::doApply(const Action& a) {
    Solitaire::doApply(a);
    const int n = advance();
    if (n > bestAdvance_) {
        bestAdvance_ = n;
        stale_ = 0;
    } else {
        ++stale_;
    }
}

std::string Patience::key() const {
    std::string k;
    for (const Pile& p : piles_) {
        k += char(p.down);
        for (Card c : p.cards) k += char(c);
        k += char(127);
    }
    return k;
}

std::vector<Action> Patience::candidates() const {
    std::vector<Action> v;
    for (const Action& a : legalActions(0))
        if (a.type == kMove && piles_[static_cast<size_t>(a.args[0])].kind != Kind::Foundation) v.push_back(a);
    return v;
}

std::unique_ptr<Patience> Patience::lean() const {
    auto c = copy();
    c->log_.clear();
    c->history_.clear();
    return c;
}

Action Patience::aiAction(int seat, int level, tabletop::Rng& rng) const {
    if (done_ || seat != 0) return {};
    return choose(level, &rng);
}

Action Patience::choose(int level, tabletop::Rng* rng) const {
    const Action giveUp{kGiveUp, 0, {}};
    if (stale_ > 400) return giveUp;
    const auto moves = candidates();
    if (level >= 2)
        for (const Action& a : moves)
            if (safeUp(a)) return a;
    const int now = value();
    Action out;
    if (level >= 2 && search(now, level >= 3 ? searchBudget() : searchBudget() / 10, out)) return out;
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
        if (level <= 1 && rng && rng->below(2) == 0) return better[static_cast<size_t>(rng->below(static_cast<int>(better.size())))].second;
        size_t best = 0;
        for (size_t i = 1; i < better.size(); ++i)
            if (better[i].first > better[best].first) best = i;
        return better[best].second;
    }
    if (stockLegal() && stale_ <= stockPatience()) return {kStock, 0, {}};
    return giveUp;
}

bool Patience::search(int now, int budget, Action& out) const {
    struct Node {
        std::unique_ptr<Patience> g;
        int value = 0, depth = 0;
        Action first;
    };
    std::vector<Node> nodes;
    std::unordered_set<std::string> seen;
    std::priority_queue<std::pair<int, int>> open;
    nodes.push_back({lean(), now, 0, {}});
    seen.insert(nodes[0].g->key());
    open.push({now, 0});
    int best = -1, bestValue = now;
    for (int expanded = 0; !open.empty() && expanded < budget; ++expanded) {
        const int ni = open.top().second;
        open.pop();
        const Patience& cur = *nodes[static_cast<size_t>(ni)].g;
        for (const Action& a : cur.candidates()) {
            auto c = cur.copy();
            c->apply(a);
            c->log_.clear();
            c->history_.clear();
            if (!seen.insert(c->key()).second) continue;
            const Action first = ni == 0 ? a : nodes[static_cast<size_t>(ni)].first;
            if (c->won()) {
                out = first;
                return true;
            }
            const int depth = nodes[static_cast<size_t>(ni)].depth + 1;
            const int v = c->value() - depth;
            const int idx = static_cast<int>(nodes.size());
            if (v > bestValue) best = idx, bestValue = v;
            nodes.push_back({std::move(c), v, depth, first});
            open.push({v, idx});
        }
    }
    if (best < 0) return false;
    out = nodes[static_cast<size_t>(best)].first;
    return isLegal(out);
}

} // namespace ct::patience
