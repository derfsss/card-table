#include "families/patience/spread.hpp"

#include <algorithm>

namespace ct::patience {

bool isFree(const std::vector<Slot>& s, int i) {
    const Slot& sl = s[static_cast<size_t>(i)];
    if (sl.gone) return false;
    for (int o : sl.over)
        if (!s[static_cast<size_t>(o)].gone) return false;
    return true;
}

int turnUpFree(std::vector<Slot>& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); ++i)
        if (!s[i].up && isFree(s, static_cast<int>(i))) {
            s[i].up = true;
            ++n;
        }
    return n;
}

int cardsLeft(const std::vector<Slot>& s) {
    int n = 0;
    for (const Slot& sl : s) n += !sl.gone;
    return n;
}

namespace {

int freeDown(const std::vector<Slot>& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); ++i) n += !s[i].up && isFree(s, static_cast<int>(i));
    return n;
}

std::string howFits(Card c, Card top) {
    const int d = rk(c) - rk(top);
    if (d == 12 || d == -12) return "Kings and Aces join";
    if (d == 1) return "one higher";
    return "one lower";
}

} // namespace

// ---- Golf and TriPeaks --------------------------------------------------------

void Chain::dealFrom(std::vector<Card>& deck) {
    for (Slot& sl : slots_) {
        sl.card = deck.back();
        deck.pop_back();
        sl.gone = false;
    }
    waste_.assign(1, deck.back());
    deck.pop_back();
    stock_ = deck;
    streak_ = 0;
    lastSlot_ = -1;
    turnUpFree(slots_);
}

bool Chain::dealDone() const {
    if (cardsLeft(slots_) == 0) return true;
    if (!stock_.empty()) return false;
    for (size_t i = 0; i < slots_.size(); ++i)
        if (slots_[i].up && isFree(slots_, static_cast<int>(i)) && fits(slots_[i].card)) return false;
    return true;
}

bool Chain::legal(const Action& a) const {
    if (a.type == kTurnStock) return a.args.empty() && !stock_.empty();
    if (a.type != kPlay || a.args.size() != 1) return false;
    const int i = a.args[0];
    if (i < 0 || i >= static_cast<int>(slots_.size())) return false;
    const Slot& sl = slots_[static_cast<size_t>(i)];
    return sl.up && isFree(slots_, i) && fits(sl.card);
}

std::vector<Action> Chain::moveList() const {
    std::vector<Action> v;
    for (int i = 0; i < static_cast<int>(slots_.size()); ++i)
        if (legal({kPlay, 0, {i}})) v.push_back({kPlay, 0, {i}});
    if (!stock_.empty()) v.push_back({kTurnStock, 0, {}});
    return v;
}

void Chain::play(const Action& a) {
    if (a.type == kTurnStock) {
        waste_.push_back(stock_.back());
        stock_.pop_back();
        streak_ = 0;
        lastSlot_ = -1;
        say("You turn the " + cardName(waste_.back()) + " from the stock.");
        onTurn();
    } else {
        const int i = a.args[0];
        Slot& sl = slots_[static_cast<size_t>(i)];
        const Card top = waste_.back();
        say("The " + cardName(sl.card) + " goes on the " + cardName(top) + " (" + howFits(sl.card, top) + ").");
        waste_.push_back(sl.card);
        sl.gone = true;
        ++streak_;
        lastSlot_ = i;
        onPlay(i, streak_);
        for (size_t k = 0; k < slots_.size(); ++k)
            if (!slots_[k].up && isFree(slots_, static_cast<int>(k))) {
                slots_[k].up = true;
                say("The " + cardName(slots_[k].card) + " is turned up.");
            }
    }
    if (dealDone()) dealOver(cardsLeft(slots_) == 0);
}

std::string Chain::resultText() const {
    if (won_) return "You won! Every card is off the table.";
    const int n = cardsLeft(slots_);
    return "You lost: " + countOf(n, "card") + " left on the table.";
}

void Chain::hideFrom(int /*seat*/, tabletop::Rng& rng) {
    // The stock and the face-down cards could be in any of those places.
    std::vector<Card*> slots;
    for (Card& c : stock_) slots.push_back(&c);
    for (Slot& sl : slots_)
        if (!sl.up && !sl.gone) slots.push_back(&sl.card);
    shuffleSlots(slots, rng);
}

void Chain::testLayout(const std::vector<std::vector<Card>>& piles) {
    const size_t n = slots_.size();
    for (size_t i = 0; i < n; ++i) {
        const bool has = i < piles.size() && !piles[i].empty();
        slots_[i].gone = !has;
        slots_[i].card = has ? piles[i].back() : kNoCard;
    }
    waste_ = piles.size() > n ? piles[n] : std::vector<Card>{};
    stock_ = piles.size() > n + 1 ? piles[n + 1] : std::vector<Card>{};
    for (size_t i = 0; i < n; ++i)
        if (isFree(slots_, static_cast<int>(i))) slots_[i].up = true;
    done_ = won_ = false;
    streak_ = 0;
    lastSlot_ = -1;
}

// ---- Computer players -----------------------------------------------------------

int Chain::normalScore(const std::vector<Slot>& s, int i) const {
    // Cards it frees, and cards that could follow it.
    std::vector<Slot> t = s;
    const int before = freeDown(t);
    t[static_cast<size_t>(i)].gone = true;
    int sc = 3 * (freeDown(t) - before);
    const Card c = t[static_cast<size_t>(i)].card;
    if (takes(c))
        for (size_t k = 0; k < t.size(); ++k)
            if (t[k].up && isFree(t, static_cast<int>(k)) && nextTo(t[k].card, c, wrap())) sc += 2;
    return sc;
}

int Chain::rollout(std::vector<Slot>& s, std::vector<Card>& stock, Card top) const {
    for (;;) {
        int best = -1, bestScore = -1;
        if (takes(top))
            for (size_t i = 0; i < s.size(); ++i)
                if (s[i].up && isFree(s, static_cast<int>(i)) && nextTo(s[i].card, top, wrap())) {
                    const int sc = normalScore(s, static_cast<int>(i));
                    if (sc > bestScore) best = static_cast<int>(i), bestScore = sc;
                }
        if (best >= 0) {
            s[static_cast<size_t>(best)].gone = true;
            top = s[static_cast<size_t>(best)].card;
            turnUpFree(s);
            if (cardsLeft(s) == 0) return 10 * static_cast<int>(s.size()) + 200 + 5 * static_cast<int>(stock.size());
        } else if (!stock.empty()) {
            top = stock.back();
            stock.pop_back();
        } else {
            return 10 * (static_cast<int>(s.size()) - cardsLeft(s));
        }
    }
}

Action Chain::think(int level, tabletop::Rng& rng) const {
    std::vector<Action> plays;
    for (const Action& a : moveList())
        if (a.type == kPlay) plays.push_back(a);
    if (plays.empty()) return stock_.empty() ? Action{kGiveUp, 0, {}} : Action{kTurnStock, 0, {}};
    if (level <= 1) {
        // The Beginner sometimes misses a play and turns the stock instead.
        if (!stock_.empty() && rng.below(4) == 0) return {kTurnStock, 0, {}};
        return anyOf(plays, rng);
    }
    if (plays.size() == 1) return plays[0];
    Action best = plays[0];
    int bestScore = -1 << 30;
    for (const Action& a : plays) {
        int sc = 0;
        if (level == 2) {
            // The play that frees the most cards and leaves the most to follow it.
            sc = normalScore(slots_, a.args[0]);
        } else {
            // The Expert plays each choice out several times to the end, with
            // the unknown cards (the stock and the face-down cards) shuffled
            // differently each time, and takes the best on average.
            for (int k = 0; k < kRollouts; ++k) {
                std::vector<Slot> s = slots_;
                std::vector<Card> stock = stock_;
                std::vector<Card*> unknown;
                for (Card& c : stock) unknown.push_back(&c);
                for (Slot& sl : s)
                    if (!sl.up && !sl.gone) unknown.push_back(&sl.card);
                shuffleSlots(unknown, rng);
                Slot& played = s[static_cast<size_t>(a.args[0])];
                played.gone = true;
                turnUpFree(s);
                sc += cardsLeft(s) == 0 ? 1000000 : rollout(s, stock, played.card);
            }
        }
        if (sc > bestScore) best = a, bestScore = sc;
    }
    return best;
}

// ---- Screen ---------------------------------------------------------------------

Scene Chain::scene(int viewer, const std::vector<Pick>& sel) const {
    Scene sc;
    const bool live = !done_ && viewer == 0;
    addSlotZones(
        sc, slots_, [](int) { return false; },
        [&](int i) { return !live || fits(slots_[static_cast<size_t>(i)].card); }, -1);
    Zone st;
    st.id = kStockZone;
    st.lay = Lay::Pile;
    st.x = stockX_;
    st.y = stockY_;
    st.label = "Stock";
    st.showEmpty = true;
    st.target = live && !stock_.empty();
    for (size_t i = 0; i < stock_.size(); ++i) {
        SceneCard c;
        c.up = false;
        st.cards.push_back(c);
    }
    sc.zones.push_back(st);
    Zone w;
    w.id = kWasteZone;
    w.lay = Lay::Pile;
    w.x = stockX_ + 110;
    w.y = stockY_;
    w.label = "Waste"; // the score is in the side panel
    w.showEmpty = true;
    w.count = static_cast<int>(waste_.size());
    if (!waste_.empty()) {
        SceneCard c;
        c.card = waste_.back();
        c.glow = lastSlot_ >= 0;
        w.cards.push_back(c);
    }
    sc.zones.push_back(w);
    addGiveUp(sc, sel);
    sc.prompt = standardPrompt(viewer, sel);
    if (sc.prompt.empty()) {
        bool any = false;
        for (size_t i = 0; i < slots_.size(); ++i) any = any || legal({kPlay, 0, {static_cast<int>(i)}});
        if (any)
            sc.prompt = "Click a card one higher or lower than the " + cardName(waste_.back()) + " to play it" +
                        (stock_.empty() ? "." : ", or the stock to turn a new card.");
        else
            sc.prompt = "Nothing goes on the " + cardName(waste_.back()) + ": click the stock to turn a new card.";
    }
    sc.sidebar.push_back("Moves: " + std::to_string(moves_));
    sc.sidebar.push_back("Cards left on the table: " + std::to_string(cardsLeft(slots_)));
    sc.sidebar.push_back("Cards left in the stock: " + std::to_string(stock_.size()));
    if (!scoreLine().empty()) sc.sidebar.push_back(scoreLine());
    return sc;
}

PickResult Chain::pick(int viewer, std::vector<Pick>& sel, const Pick& p) const {
    PickResult r;
    if (done_ || viewer != 0) return r;
    if (pickGiveUp(sel, p, r)) return r;
    sel.clear();
    Action a{-1, 0, {}};
    if (p.zone == kStockZone) a = {kTurnStock, 0, {}};
    else if (p.kind == Pick::CardPick && p.zone >= 0 && p.zone < static_cast<int>(slots_.size())) a = {kPlay, 0, {p.zone}};
    if (a.type >= 0 && isLegal(a)) {
        r.act = true;
        r.action = a;
    }
    return r;
}

std::string Chain::tutorialHelp(int seat) const {
    if (done_ || seat != 0) return resultText();
    const Card top = waste_.back();
    std::string s;
    int shown = 0;
    for (size_t i = 0; i < slots_.size() && shown < 2; ++i) {
        if (!legal({kPlay, 0, {static_cast<int>(i)}})) continue;
        const Card c = slots_[i].card;
        s += shown ? " Or the " : "The ";
        s += cardName(c) + " can go on the " + cardName(top) + " (" + howFits(c, top) + ").";
        ++shown;
    }
    if (shown == 0) {
        if (!takes(top)) s = "Nothing may go on a King: turn a new card from the stock.";
        else s = "Nothing on the table is one higher or lower than the " + cardName(top) +
                 ": turn a new card from the stock.";
    } else if (shown == 2) {
        s += " Choose the one that lets you carry on the longest.";
    }
    return s + " " + tip();
}

} // namespace ct::patience
