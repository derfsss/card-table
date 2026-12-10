// Pyramid (docs/rules/pyramid.md): 28 cards in a pyramid. Remove pairs of
// free cards that add up to 13 (Jack 11, Queen 12), and Kings on their own,
// using the card turned from the stock and the top of the waste as well.
#include <algorithm>

#include "families/patience/spread.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

using namespace patience;

enum Opt { kOptPasses, kOptDraw, kOptWin };
// Actions: {kPair, 0, {a, b}} with a < b, {kKing, 0, {a}}, {kTurn, 0}.
constexpr int kPair = 1, kKing = 2, kTurn = 3;
// Places: 0..27 the pyramid; the turned card; the waste top. Also the zone ids.
constexpr int kSlots = 28, kStockZone = 100, kDraw = 101, kWaste = 102;
constexpr int kRowsN = 7;
constexpr float kPitch = 88, kTop = 46, kStepY = 50, kBottomY = 470;
constexpr std::uint64_t kTutorialSeed = 14;

int value(Card c) { return patience::rk(c); }

class Pyramid : public Patience {
public:
    explicit Pyramid(const Setup& s) : Patience(s) {
        slots_.resize(kSlots);
        for (int r = 0; r < kRowsN; ++r)
            for (int i = 0; i <= r; ++i) {
                Slot& sl = slots_[static_cast<size_t>(r * (r + 1) / 2 + i)];
                sl.x = kScreenW / 2 - kCardW / 2 - static_cast<float>(r) * kPitch / 2 + static_cast<float>(i) * kPitch;
                sl.y = kTop + static_cast<float>(r) * kStepY;
                if (r + 1 < kRowsN) {
                    const int below = (r + 1) * (r + 2) / 2 + i;
                    sl.over = {below, below + 1};
                }
            }
        std::vector<Card> deck = makeDeck();
        rng_.shuffle(deck);
        for (Slot& sl : slots_) {
            sl.card = deck.back();
            deck.pop_back();
        }
        stock_ = deck;
    }

    std::unique_ptr<Match> clone() const override { return std::make_unique<Pyramid>(*this); }

    // Test only: the pyramid (28 places, empty for a card already gone),
    // then the waste (top last), the stock (top last) and the turned card.
    void testLayout(const std::vector<std::vector<Card>>& piles) override {
        for (size_t i = 0; i < slots_.size(); ++i) {
            const bool has = i < piles.size() && !piles[i].empty();
            slots_[i].gone = !has;
            slots_[i].card = has ? piles[i].back() : kNoCard;
        }
        auto part = [&](size_t i) { return piles.size() > i ? piles[i] : std::vector<Card>{}; };
        waste_ = part(kSlots);
        stock_ = part(kSlots + 1);
        const auto d = part(kSlots + 2);
        draw_ = d.empty() ? kNoCard : d.back();
        done_ = won_ = false;
        passes_ = 0;
    }

    std::string resultText() const override {
        if (won_) return relaxed() ? "You won! The pyramid is cleared." : "You won! Every card is paired off.";
        const int n = cardsLeft(slots_);
        if (n == 0) {
            const int rest = static_cast<int>(stock_.size() + waste_.size()) + (draw_ != kNoCard);
            return "Game over: the pyramid is cleared, but " + std::to_string(rest) + (rest == 1 ? " card is" : " cards are") +
                   " left in the stock and waste.";
        }
        return "Game over: " + std::to_string(n) + (n == 1 ? " card" : " cards") + " left in the pyramid.";
    }

    Scene scene(int viewer, const std::vector<Pick>& sel) const override {
        Scene sc;
        const bool live = !done_ && viewer == 0;
        const int chosen = live ? selected(sel) : -1;
        addSlotZones(
            sc, slots_, [&](int i) { return i == chosen; },
            [&](int i) { return !live || playable(i, chosen); }, -1);
        const float x0 = kScreenW / 2 - kCardW / 2 - (drawSpot() ? 110 : 55);
        Zone st;
        st.id = kStockZone;
        st.lay = Lay::Pile;
        st.x = x0;
        st.y = kBottomY;
        st.label = passesLeft() > 0 ? "Stock (" + std::to_string(passesLeft()) + " more)" : "Stock";
        st.showEmpty = true;
        st.target = live && turnLegal();
        for (size_t i = 0; i < stock_.size(); ++i) {
            SceneCard c;
            c.up = false;
            st.cards.push_back(c);
        }
        sc.zones.push_back(st);
        float x = x0 + 110;
        if (drawSpot()) {
            Zone d;
            d.id = kDraw;
            d.lay = Lay::Pile;
            d.x = x;
            d.y = kBottomY;
            d.label = "Turned";
            d.showEmpty = true;
            if (draw_ != kNoCard) {
                SceneCard c;
                c.card = draw_;
                c.sel = chosen == kDraw;
                c.dim = live && !playable(kDraw, chosen);
                d.cards.push_back(c);
            }
            sc.zones.push_back(d);
            x += 110;
        }
        Zone w;
        w.id = kWaste;
        w.lay = Lay::Pile;
        w.x = x;
        w.y = kBottomY;
        w.label = "Waste";
        w.showEmpty = true;
        w.count = static_cast<int>(waste_.size());
        if (!waste_.empty()) {
            SceneCard c;
            c.card = waste_.back();
            c.sel = chosen == kWaste;
            c.dim = live && !playable(kWaste, chosen);
            w.cards.push_back(c);
        }
        sc.zones.push_back(w);
        addGiveUp(sc, sel);
        sc.prompt = standardPrompt(viewer, sel);
        if (sc.prompt.empty()) {
            if (chosen >= 0)
                sc.prompt = "Click a card that makes 13 with the " + cardName(cardAt(chosen)) + ", or click it again to put it back.";
            else if (anyPair())
                sc.prompt = "Click two free cards that add up to 13, or a King on its own." +
                            std::string(turnLegal() ? " Or click the stock to turn a card." : "");
            else if (turnLegal())
                sc.prompt = stock_.empty() ? "No pair: click the empty stock to turn the waste over." : "No pair: click the stock to turn a card.";
        }
        sc.sidebar.push_back("Moves: " + std::to_string(moves_));
        sc.sidebar.push_back("Cards left in the pyramid: " + std::to_string(cardsLeft(slots_)));
        sc.sidebar.push_back("Stock: " + std::to_string(stock_.size()) + ", waste: " + std::to_string(waste_.size()));
        sc.sidebar.push_back("Passes left after this one: " + std::to_string(passesLeft()));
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
            act({kTurn, 0, {}});
            return r;
        }
        const int place = p.kind == Pick::CardPick ? p.zone : -1;
        if (place < 0 || !available(place)) {
            sel.clear();
            return r;
        }
        if (value(cardAt(place)) == 13) {
            act({kKing, 0, {place}});
            return r;
        }
        const int chosen = selected(sel);
        if (chosen == place) {
            sel.clear();
            return r;
        }
        if (chosen >= 0 && value(cardAt(chosen)) + value(cardAt(place)) == 13) {
            act({kPair, 0, {std::min(chosen, place), std::max(chosen, place)}});
            return r;
        }
        sel = {{Pick::CardPick, place, 0, -1}};
        return r;
    }

    std::vector<TutorialNote> tutorialTour(int /*viewer*/) const override {
        std::vector<TutorialNote> t = {
            {std::string("Welcome to Pyramid. The aim is to clear the pyramid by taking away pairs of cards that add "
                         "up to 13. ") +
                 (relaxed() ? "Clearing the pyramid wins." : "To win, the stock and waste must be cleared too."),
             kPointNothing},
            {"Cards count their number: an Ace is 1, a Jack 11, a Queen 12. So a 6 pairs with a 7, an Ace with a "
             "Queen, a 2 with a Jack. A King counts 13 and goes on its own.",
             kSlots - 4},
            {"Only free cards may be used: cards that no card below them overlaps. At the start that is the bottom "
             "row. Taking away a pair frees the cards above it.",
             kSlots - 7},
            {std::string("Click the stock to turn a card.") +
                 (drawSpot() ? " The turned card and the top card of the waste may be used too, with the pyramid "
                               "or with each other. When you turn the next card, the last one goes on the waste."
                             : " It goes on the waste, whose top card may be paired with the pyramid."),
             kStockZone},
            {passesLeft() > 0 ? "When the stock runs out, click its empty place to turn the waste over and go "
                                "through it again (" + std::to_string(passesLeft()) + " more times)."
                              : "You go through the stock only once.",
             kWaste},
            {"Click one card, then the card it pairs with; click a King to take it away. Give up ends the game; "
             "Undo takes moves back.",
             kPointButtons},
        };
        return t;
    }

    std::string tutorialHelp(int seat) const override {
        if (done_ || seat != 0) return resultText();
        const auto moves = moveList();
        std::string s;
        int shown = 0;
        for (const Action& a : moves) {
            if (a.type == kKing) {
                s += (shown ? " Or the " : "The ") + cardName(cardAt(a.args[0])) + " can go on its own.";
            } else if (a.type == kPair) {
                s += (shown ? " Or the " : "The ") + cardName(cardAt(a.args[0])) + " and the " + cardName(cardAt(a.args[1])) +
                     " make 13.";
            } else {
                continue;
            }
            if (++shown == 2) break;
        }
        if (shown == 0) {
            if (!turnLegal()) return "No pair can be made.";
            s = stock_.empty() ? "No pair can be made: turn the waste over to go through the stock again."
                               : "No pair can be made: turn a card from the stock.";
        }
        return s + " Tip: use pairs that free cards high in the pyramid, and don't waste a card the pyramid needs.";
    }

protected:
    bool legal(const Action& a) const override {
        switch (a.type) {
        case kTurn: return a.args.empty() && turnLegal();
        case kKing:
            return a.args.size() == 1 && available(a.args[0]) && value(cardAt(a.args[0])) == 13;
        case kPair:
            return a.args.size() == 2 && a.args[0] < a.args[1] && available(a.args[0]) && available(a.args[1]) &&
                   value(cardAt(a.args[0])) + value(cardAt(a.args[1])) == 13;
        }
        return false;
    }

    std::vector<Action> moveList() const override {
        std::vector<Action> v;
        const auto av = availableList();
        for (size_t i = 0; i < av.size(); ++i) {
            if (value(cardAt(av[i])) == 13) v.push_back({kKing, 0, {av[i]}});
            for (size_t j = i + 1; j < av.size(); ++j)
                if (value(cardAt(av[i])) + value(cardAt(av[j])) == 13) v.push_back({kPair, 0, {av[i], av[j]}});
        }
        if (turnLegal()) v.push_back({kTurn, 0, {}});
        return v;
    }

    void play(const Action& a) override {
        if (a.type == kTurn) {
            if (stock_.empty()) {
                if (draw_ != kNoCard) waste_.push_back(draw_);
                draw_ = kNoCard;
                stock_.assign(waste_.rbegin(), waste_.rend());
                waste_.clear();
                ++passes_;
                say("You turn the waste over to go through the stock again.");
            } else {
                const Card c = stock_.back();
                stock_.pop_back();
                if (drawSpot()) {
                    if (draw_ != kNoCard) waste_.push_back(draw_);
                    draw_ = c;
                } else {
                    waste_.push_back(c);
                }
                say("You turn the " + cardName(c) + " from the stock.");
            }
        } else if (a.type == kKing) {
            say("The " + cardName(cardAt(a.args[0])) + " goes on its own.");
            take(a.args[0]);
        } else {
            say("The " + cardName(cardAt(a.args[0])) + " and the " + cardName(cardAt(a.args[1])) + " make 13.");
            take(a.args[1]);
            take(a.args[0]);
        }
        const bool pyramidClear = cardsLeft(slots_) == 0;
        if (pyramidClear && (relaxed() || (stock_.empty() && waste_.empty() && draw_ == kNoCard))) finish(true);
        else if (moveList().empty()) finish(false);
    }

    // ---- Computer players -------------------------------------------------------
    // Every level takes Kings at once. Beginner: any pair, and sometimes turns
    // the stock instead. Normal: the pair that takes the most pyramid cards
    // and frees the most. Expert: searches the pairs it can see ahead.
    Action think(int level, tabletop::Rng& rng) const override {
        const auto moves = moveList();
        std::vector<Action> pairs;
        for (const Action& a : moves) {
            if (a.type == kKing) return a;
            if (a.type == kPair) pairs.push_back(a);
        }
        if (pairs.empty()) return turnLegal() ? Action{kTurn, 0, {}} : Action{kGiveUp, 0, {}};
        if (level <= 1) {
            if (turnLegal() && rng.below(4) == 0) return {kTurn, 0, {}};
            return anyOf(pairs, rng);
        }
        const Seen now = seen();
        Action best = pairs[0];
        int bestScore = -1 << 30;
        for (const Action& a : pairs) {
            int sc = 0;
            if (level == 2) {
                sc = gain(now, without(without(now, a.args[1]), a.args[0]));
            } else {
                // The Expert plays each pair out several times to the end, the
                // Normal way, with the stock shuffled differently each time.
                for (int k = 0; k < kRollouts; ++k) {
                    Sim m = sim();
                    std::vector<Card*> unknown;
                    for (Card& c : m.stock) unknown.push_back(&c);
                    shuffleSlots(unknown, rng);
                    m.take(a.args[1]);
                    m.take(a.args[0]);
                    sc += rollout(m);
                }
            }
            if (sc > bestScore) best = a, bestScore = sc;
        }
        return best;
    }

    void hideFrom(int /*seat*/, tabletop::Rng& rng) override {
        std::vector<Card*> slots;
        for (Card& c : stock_) slots.push_back(&c);
        shuffleSlots(slots, rng);
    }

private:
    std::vector<Slot> slots_;
    std::vector<Card> stock_, waste_; // top cards last
    Card draw_ = kNoCard;             // the card turned from the stock
    int passes_ = 0;                  // times the waste has been turned over

    static constexpr int kRollouts = 10;

    bool drawSpot() const { return setup_.opt(kOptDraw) == 0; }
    bool relaxed() const { return setup_.opt(kOptWin) == 1; }
    int maxRedeals() const { return setup_.opt(kOptPasses) == 1 ? 2 : 0; }
    int passesLeft() const { return std::max(0, maxRedeals() - passes_); }
    bool turnLegal() const {
        if (!stock_.empty()) return true;
        return passesLeft() > 0 && (!waste_.empty() || draw_ != kNoCard);
    }

    Card cardAt(int place) const {
        if (place >= 0 && place < kSlots) return slots_[static_cast<size_t>(place)].card;
        if (place == kDraw) return draw_;
        if (place == kWaste) return waste_.empty() ? kNoCard : waste_.back();
        return kNoCard;
    }
    bool available(int place) const {
        if (place >= 0 && place < kSlots) return isFree(slots_, place);
        if (place == kDraw) return drawSpot() && draw_ != kNoCard;
        if (place == kWaste) return !waste_.empty();
        return false;
    }
    std::vector<int> availableList() const {
        std::vector<int> v;
        for (int i = 0; i < kSlots; ++i)
            if (available(i)) v.push_back(i);
        if (available(kDraw)) v.push_back(kDraw);
        if (available(kWaste)) v.push_back(kWaste);
        return v;
    }
    bool anyPair() const {
        for (const Action& a : moveList())
            if (a.type != kTurn) return true;
        return false;
    }
    // A card may be clicked now: with nothing chosen, any free card that
    // pairs (or a King); with a card chosen, it or a partner for it.
    bool playable(int place, int chosen) const {
        if (!available(place)) return false;
        const int v = value(cardAt(place));
        if (chosen >= 0) return place == chosen || v + value(cardAt(chosen)) == 13;
        if (v == 13) return true;
        for (int o : availableList())
            if (o != place && v + value(cardAt(o)) == 13) return true;
        return false;
    }
    int selected(const std::vector<Pick>& sel) const {
        if (sel.size() != 1 || sel[0].kind != Pick::CardPick) return -1;
        return available(sel[0].zone) ? sel[0].zone : -1;
    }
    void take(int place) {
        if (place >= 0 && place < kSlots) slots_[static_cast<size_t>(place)].gone = true;
        else if (place == kDraw) draw_ = kNoCard;
        else if (place == kWaste) waste_.pop_back();
    }

    // ---- The computer's view: what is gone, as cheap to copy as can be -----------
    struct Seen {
        std::uint32_t gone = 0; // pyramid places gone
        int waste = 0;          // waste cards still there (from the bottom)
        bool draw = false;      // the turned card is still there
    };
    Seen seen() const {
        Seen s;
        for (int i = 0; i < kSlots; ++i)
            if (slots_[static_cast<size_t>(i)].gone) s.gone |= 1u << i;
        s.waste = static_cast<int>(waste_.size());
        s.draw = available(kDraw);
        return s;
    }
    bool freeIn(const Seen& s, int i) const {
        if (s.gone >> i & 1u) return false;
        for (int o : slots_[static_cast<size_t>(i)].over)
            if (!(s.gone >> o & 1u)) return false;
        return true;
    }
    std::vector<std::pair<int, Card>> availIn(const Seen& s, const std::vector<Card>& waste, Card draw) const {
        std::vector<std::pair<int, Card>> v;
        for (int i = 0; i < kSlots; ++i)
            if (freeIn(s, i)) v.push_back({i, slots_[static_cast<size_t>(i)].card});
        if (s.draw) v.push_back({kDraw, draw});
        if (s.waste > 0) v.push_back({kWaste, waste[static_cast<size_t>(s.waste - 1)]});
        return v;
    }
    static Seen without(Seen s, int place) {
        if (place >= 0 && place < kSlots) s.gone |= 1u << place;
        else if (place == kDraw) s.draw = false;
        else if (place == kWaste) --s.waste;
        return s;
    }
    static int pyramidLeft(const Seen& s) {
        int n = kSlots;
        for (int i = 0; i < kSlots; ++i) n -= static_cast<int>(s.gone >> i & 1u);
        return n;
    }
    // How good a move is: pyramid cards taken count most, then the free
    // cards it leaves (more for those high in the pyramid).
    int gain(const Seen& before, const Seen& after) const {
        int v = 20 * (pyramidLeft(before) - pyramidLeft(after));
        for (int i = 0; i < kSlots; ++i)
            if (freeIn(after, i)) v += i < 10 ? 2 : 1;
        return v;
    }
    // ---- The Expert's play-outs -----------------------------------------------------
    struct Sim {
        Seen seen;
        std::vector<Card> stock, waste;
        Card draw = kNoCard;
        int passes = 0;
        void take(int place) {
            if (place == kWaste) waste.pop_back();
            seen = without(seen, place);
            if (place == kDraw) draw = kNoCard;
        }
    };
    Sim sim() const {
        Sim m;
        m.seen = seen();
        m.stock = stock_;
        m.waste = waste_;
        m.draw = drawSpot() ? draw_ : kNoCard;
        m.passes = passes_;
        return m;
    }
    // Plays to the end: Kings, then the pair Normal likes best, else the
    // stock. Worth: pyramid cards taken, and more for a clear pyramid or a win.
    int rollout(Sim& m) const {
        for (int guard = 0; guard < 400; ++guard) {
            m.seen.waste = static_cast<int>(m.waste.size());
            m.seen.draw = m.draw != kNoCard;
            const auto av = availIn(m.seen, m.waste, m.draw);
            int bi = -1, bj = -1, bestScore = -1 << 30;
            for (size_t i = 0; i < av.size(); ++i) {
                const int vi = value(av[i].second);
                if (vi == 13) {
                    bi = av[i].first, bj = -1, bestScore = 1 << 20;
                    break;
                }
                for (size_t j = i + 1; j < av.size(); ++j) {
                    if (vi + value(av[j].second) != 13) continue;
                    const int sc = gain(m.seen, without(without(m.seen, av[j].first), av[i].first));
                    if (sc > bestScore) bi = av[i].first, bj = av[j].first, bestScore = sc;
                }
            }
            if (bi >= 0) {
                if (bj >= 0) m.take(bj);
                m.take(bi);
                continue;
            }
            if (!m.stock.empty()) {
                const Card c = m.stock.back();
                m.stock.pop_back();
                if (drawSpot()) {
                    if (m.draw != kNoCard) m.waste.push_back(m.draw);
                    m.draw = c;
                } else {
                    m.waste.push_back(c);
                }
            } else if (m.passes < maxRedeals() && (!m.waste.empty() || m.draw != kNoCard)) {
                if (m.draw != kNoCard) m.waste.push_back(m.draw);
                m.draw = kNoCard;
                m.stock.assign(m.waste.rbegin(), m.waste.rend());
                m.waste.clear();
                ++m.passes;
            } else {
                break;
            }
        }
        const int left = pyramidLeft(m.seen);
        int v = 10 * (kSlots - left);
        if (left == 0) v += 100;
        if (left == 0 && m.stock.empty() && m.waste.empty() && m.draw == kNoCard) v += 200;
        return v;
    }
};

std::unique_ptr<Match> create(const Setup& s) { return std::make_unique<Pyramid>(s); }

} // namespace

const GameInfo& pyramidInfo() {
    static const GameInfo info{
        "pyramid",
        "Pyramid",
        "Solitaire",
        "Pair cards that add up to thirteen.",
        1,
        1,
        1,
        true,
        {
            {"passes", "Passes through the stock", "How many times you may go through the stock.", {"One", "Three"}, 0},
            {"draw", "The turned card", "Standard: the card turned from the stock may pair with the waste's top card. "
             "The variant puts it straight on the waste.",
             {"Pairs with the waste", "Goes on the waste"}, 0},
            {"win", "Winning", "Standard: every card must be paired off. Relaxed: clearing the pyramid is enough.",
             {"Every card", "The pyramid"}, 0},
        },
        &create,
        kTutorialSeed,
    };
    return info;
}

} // namespace ct
