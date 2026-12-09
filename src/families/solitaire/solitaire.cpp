#include "families/solitaire/solitaire.hpp"

#include <algorithm>

namespace ct::solitaire {

std::vector<int> Solitaire::waitingOn() const {
    if (done_) return {};
    return {0};
}

bool Solitaire::isLegal(const Action& a) const {
    if (done_ || a.seat != 0) return false;
    switch (a.type) {
    case kGiveUp: return a.args.empty();
    case kStock: return a.args.empty() && stockLegal();
    case kMove: {
        if (a.args.size() != 3) return false;
        const int from = a.args[0], count = a.args[1], to = a.args[2];
        const int n = static_cast<int>(piles_.size());
        if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(to)];
        if (f.kind == Kind::Stock || t.kind == Kind::Stock || t.kind == Kind::Waste) return false;
        if (count < 1 || count > f.up()) return false;
        return canLift(from, count) && canMove(from, count, to);
    }
    }
    return false;
}

std::string Solitaire::resultText() const {
    std::string s = won_ ? "You won!"
                         : "Game over: " + std::to_string(onFoundations()) + " of " + std::to_string(totalCards()) +
                               " cards on the foundations.";
    const std::string extra = extraResult();
    if (!extra.empty()) s += " " + extra;
    return s;
}

Action Solitaire::aiAction(int seat, int /*level*/, tabletop::Rng& /*rng*/) const {
    if (done_ || seat != 0) return {};
    return think();
}

std::vector<Action> Solitaire::legalActions(int seat) const {
    std::vector<Action> v;
    if (done_ || seat != 0) return v;
    v.push_back({kGiveUp, 0, {}});
    if (stockLegal()) v.push_back({kStock, 0, {}});
    const int n = static_cast<int>(piles_.size());
    for (int from = 0; from < n; ++from) {
        const Pile& f = piles_[static_cast<size_t>(from)];
        if (f.kind == Kind::Stock) continue;
        for (int count = 1; count <= f.up(); ++count) {
            if (!canLift(from, count)) break; // a longer run can't be lifted either
            for (int to = 0; to < n; ++to) {
                const Action a{kMove, 0, {from, count, to}};
                if (isLegal(a)) v.push_back(a);
            }
        }
    }
    return v;
}

bool Solitaire::legalIn(const std::vector<Action>& v, const Action& a) {
    return std::find(v.begin(), v.end(), a) != v.end();
}

int Solitaire::pileIndex(Kind k, int nth) const {
    for (size_t i = 0; i < piles_.size(); ++i)
        if (piles_[i].kind == k && nth-- == 0) return static_cast<int>(i);
    return -1;
}

int Solitaire::onFoundations() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind == Kind::Foundation) n += p.size();
    return n;
}

int Solitaire::tableauDown() const {
    int n = 0;
    for (const Pile& p : piles_)
        if (p.kind == Kind::Tableau) n += p.down;
    return n;
}

int Solitaire::progress() const {
    int p = 2 * onFoundations() - tableauDown();
    for (const Pile& q : piles_)
        if (q.kind == Kind::Stock || q.kind == Kind::Waste) p -= q.size();
    return p;
}

void Solitaire::testSetPile(int pile, const std::vector<Card>& cards, int down) {
    Pile& p = piles_[static_cast<size_t>(pile)];
    p.cards = cards;
    p.down = std::clamp(down, 0, p.size());
    if (p.kind == Kind::Stock) p.down = p.size();
    done_ = won_ = false;
    bestProgress_ = progress();
    idle_ = 0;
}

void Solitaire::finishDeal() {
    for (Pile& p : piles_)
        if (p.kind == Kind::Stock) p.down = p.size();
    bestProgress_ = progress();
    idle_ = 0;
}

bool Solitaire::isRun(int p, int count, bool bySuit) const {
    const Pile& pile = piles_[static_cast<size_t>(p)];
    if (count < 1 || count > pile.up()) return false;
    for (int i = 0; i + 1 < count; ++i) {
        const Card upper = pile.fromTop(i), lower = pile.fromTop(i + 1);
        if (rk(lower) != rk(upper) + 1) return false;
        if (bySuit ? !sameSuit(lower, upper) : !otherColour(lower, upper)) return false;
    }
    return true;
}

int Solitaire::firstShown(int p) const {
    // A column shows every card; a pile only its top card (with a count).
    const Pile& q = piles_[static_cast<size_t>(p)];
    return q.kind == Kind::Tableau ? 0 : std::max(0, q.size() - 1);
}

int Solitaire::autoTarget(int from, int count) const {
    for (size_t f = 0; f < piles_.size(); ++f)
        if (piles_[f].kind == Kind::Foundation && isLegal({kMove, 0, {from, count, static_cast<int>(f)}}))
            return static_cast<int>(f);
    return -1;
}

void Solitaire::turnUpTops(int& turned) {
    for (Pile& p : piles_) {
        if (p.kind == Kind::Stock) {
            p.down = p.size();
            continue;
        }
        if (p.kind != Kind::Tableau) {
            p.down = std::min(p.down, p.size());
            continue;
        }
        if (!p.empty() && p.down >= p.size()) {
            p.down = p.size() - 1;
            ++turned;
        }
    }
}

std::string Solitaire::moveText(const Action& a, bool log) const {
    const int from = a.args[0], count = a.args[1], to = a.args[2];
    const Pile& f = piles_[static_cast<size_t>(from)];
    const Pile& t = piles_[static_cast<size_t>(to)];
    const Card base = f.fromTop(count - 1);
    std::string s = "the " + cardName(base);
    if (count == 2) s += " (and the card on it)";
    if (count > 2) s += " (and the " + std::to_string(count - 1) + " cards on it)";
    s += log ? " goes " : " can go ";
    switch (t.kind) {
    case Kind::Foundation: s += "up to a foundation"; break;
    case Kind::Cell: s += "to a free cell"; break;
    default:
        if (t.empty()) s += "to the empty column";
        else s += "on the " + cardName(t.top()) + (log ? "" : " (" + buildReason(base, t.top()) + ")");
        break;
    }
    if (!log && f.kind == Kind::Tableau && count == f.up() && f.down > 0) s += ", turning up a card";
    if (!log && f.kind == Kind::Tableau && count == f.size()) s += ", emptying its column";
    return s;
}

std::string Solitaire::tutorialHelp(int seat) const {
    if (done_ || seat != 0) return resultText();
    // The moves worth mentioning, best first.
    std::vector<std::pair<int, Action>> ranked;
    for (const Action& a : legalActions(0)) {
        if (a.type != kMove) continue;
        const int from = a.args[0], count = a.args[1];
        const Pile& f = piles_[static_cast<size_t>(from)];
        const Pile& t = piles_[static_cast<size_t>(a.args[2])];
        if (f.kind == Kind::Foundation) continue;
        // A run already on the next card up gains nothing by moving elsewhere,
        // unless that turns up a card or empties a column.
        const bool reveals = f.kind == Kind::Tableau && count == f.up() && f.down > 0;
        const bool empties = f.kind == Kind::Tableau && count == f.size();
        const bool settled = f.kind == Kind::Tableau && count < f.up() && rk(f.fromTop(count)) == rk(f.fromTop(count - 1)) + 1;
        int score = 0;
        if (t.kind == Kind::Foundation) score = 50;
        else if (reveals && !t.empty()) score = 40;
        else if (f.kind == Kind::Waste || f.kind == Kind::Cell) score = t.empty() ? 15 : 30;
        else if (t.kind == Kind::Cell) score = 0;
        else if (settled) score = 0;
        else if (t.empty()) score = reveals ? 20 : 0;
        else score = empties ? 25 : 10;
        if (score > 0) ranked.push_back({score, a});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    std::string s;
    if (ranked.empty()) {
        const std::string st = stockHelp();
        s = st.empty() ? "Nothing useful can move now. Undo a few moves to try another way, or press Give up." : st;
    } else {
        std::string first = moveText(ranked[0].second, false);
        first[0] = static_cast<char>(first[0] - 'a' + 'A');
        s = first + ".";
        for (size_t i = 1; i < ranked.size(); ++i) {
            const Action& b = ranked[i].second;
            if (b.args[0] == ranked[0].second.args[0] && b.args[1] == ranked[0].second.args[1]) continue;
            s += " Or " + moveText(b, false) + ".";
            break;
        }
    }
    return s + " " + tip();
}

void Solitaire::doApply(const Action& a) {
    int turned = 0;
    switch (a.type) {
    case kGiveUp:
        done_ = true;
        say("You give up. " + resultText());
        return;
    case kStock:
        say(stockLog());
        doStock();
        ++moves_;
        settle();
        turnUpTops(turned);
        break;
    case kMove: {
        const int from = a.args[0], count = a.args[1], to = a.args[2];
        std::string text = moveText(a, true);
        text[0] = static_cast<char>(text[0] - 'a' + 'A');
        say(text + ".");
        auto& src = piles_[static_cast<size_t>(from)].cards;
        auto& dst = piles_[static_cast<size_t>(to)].cards;
        dst.insert(dst.end(), src.end() - count, src.end());
        src.erase(src.end() - count, src.end());
        ++moves_;
        settle();
        turnUpTops(turned);
        afterMove(from, count, to, turned);
        break;
    }
    }
    if (onFoundations() == totalCards()) {
        done_ = won_ = true;
        say("You won!");
    }
    const int p = progress();
    if (p > bestProgress_) {
        bestProgress_ = p;
        idle_ = 0;
    } else {
        ++idle_;
    }
}

void Solitaire::hideFrom(int /*seat*/, tabletop::Rng& rng) {
    // Every face-down card could be in any face-down place.
    std::vector<Card*> slots;
    for (Pile& p : piles_)
        for (int i = 0; i < p.down && i < p.size(); ++i) slots.push_back(&p.cards[static_cast<size_t>(i)]);
    shuffleSlots(slots, rng);
}

// ---- Screen -------------------------------------------------------------------

namespace {

bool givingUp(const std::vector<Pick>& sel) { return sel.size() == 1 && sel[0].kind == Pick::ButtonPick; }

} // namespace

Scene Solitaire::scene(int viewer, const std::vector<Pick>& sel) const {
    Scene sc;
    int selPile = -1, selIdx = -1;
    if (sel.size() == 1 && sel[0].kind == Pick::CardPick && sel[0].zone >= 0 &&
        sel[0].zone < static_cast<int>(piles_.size())) {
        selPile = sel[0].zone;
        selIdx = sel[0].index + firstShown(selPile);
    }
    for (size_t i = 0; i < piles_.size(); ++i) {
        const Pile& p = piles_[i];
        const int pi = static_cast<int>(i);
        Zone z;
        z.id = pi;
        z.x = p.x;
        z.y = p.y;
        z.showEmpty = true;
        if (p.kind == Kind::Tableau) {
            z.lay = Lay::Column;
            z.h = 715 - p.y;
        } else {
            z.lay = Lay::Pile;
        }
        const int first = firstShown(pi);
        if (fanned(pi)) {
            z.lay = Lay::Fan;
            z.w = kCardW + 2 * kCardW * 0.45f;
        }
        for (int c = first; c < p.size(); ++c) {
            SceneCard s;
            s.up = c >= p.down;
            s.card = s.up ? p.cards[static_cast<size_t>(c)] : kNoCard;
            s.down = !s.up;
            s.sel = pi == selPile && c >= selIdx;
            // Cards that can't be picked up now are greyed: face down, or
            // face up under cards that don't make a run with them.
            s.dim = p.kind == Kind::Tableau && (!s.up || !canLift(pi, p.size() - c));
            z.cards.push_back(s);
        }
        if (z.lay == Lay::Pile) z.count = p.size();
        if (p.kind == Kind::Stock) {
            z.target = stockLegal();
        } else if (p.kind != Kind::Waste) {
            z.target = p.empty();
        }
        sc.zones.push_back(z);
    }

    if (!done_) sc.buttons.push_back({kBtnGiveUp, givingUp(sel) ? "Really give up?" : "Give up", true});

    if (done_) {
        sc.prompt = resultText();
    } else if (viewer != 0) {
        sc.prompt = "Watching.";
    } else if (givingUp(sel)) {
        sc.prompt = "Click \"Really give up?\" to end this game, or anywhere else to carry on.";
    } else if (selPile >= 0 && selIdx >= 0 && selIdx < piles_[static_cast<size_t>(selPile)].size()) {
        const Pile& p = piles_[static_cast<size_t>(selPile)];
        sc.prompt = "Click where the " + cardName(p.cards[static_cast<size_t>(selIdx)]) +
                    (selIdx + 1 < p.size() ? " and the cards on it" : "") +
                    " should go, or click it again to play it automatically.";
    } else {
        sc.prompt = "Click a card to pick it up, then click where it goes." + stockHint();
    }

    sc.sidebar.push_back("Moves: " + std::to_string(moves_));
    sc.sidebar.push_back("On the foundations: " + std::to_string(onFoundations()) + " of " +
                         std::to_string(totalCards()));
    addSidebar(sc.sidebar);
    return sc;
}

PickResult Solitaire::pick(int viewer, std::vector<Pick>& sel, const Pick& p) const {
    PickResult r;
    if (done_ || viewer != 0) return r;
    auto act = [&](const Action& a) {
        sel.clear();
        if (!isLegal(a)) return;
        r.act = true;
        r.action = a;
    };
    if (p.kind == Pick::ButtonPick) {
        if (p.button != kBtnGiveUp) return r;
        if (givingUp(sel)) act({kGiveUp, 0, {}});
        else sel = {p};
        return r;
    }
    const int np = static_cast<int>(piles_.size());
    if (p.zone < 0 || p.zone >= np) {
        sel.clear();
        return r;
    }
    const int z = p.zone;
    const Pile& pile = piles_[static_cast<size_t>(z)];
    if (pile.kind == Kind::Stock) {
        act({kStock, 0, {}});
        return r;
    }
    const int idx = p.kind == Pick::CardPick ? p.index + firstShown(z) : -1;

    // A card already picked up: this click says where it goes.
    if (sel.size() == 1 && sel[0].kind == Pick::CardPick && sel[0].zone >= 0 && sel[0].zone < np) {
        const int sp = sel[0].zone;
        const Pile& s = piles_[static_cast<size_t>(sp)];
        const int si = sel[0].index + firstShown(sp);
        if (si >= s.down && si < s.size()) {
            const int count = s.size() - si;
            if (sp == z && idx == si) {
                const int t = autoTarget(sp, count);
                if (t >= 0) act({kMove, 0, {sp, count, t}});
                else sel.clear();
                return r;
            }
            if (sp != z) {
                const Action m{kMove, 0, {sp, count, z}};
                if (isLegal(m)) {
                    act(m);
                    return r;
                }
            }
        }
    }
    // Otherwise pick up the clicked card (with the cards on it), if it can move.
    sel.clear();
    if (idx >= pile.down && idx < pile.size() && canLift(z, pile.size() - idx)) sel = {p};
    return r;
}

} // namespace ct::solitaire
