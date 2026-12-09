// Canfield rule checks (docs/rules/canfield.md), on positions set up by hand.
#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0 stock, 1 waste, 2 reserve, 3-6 foundations, 7-10 columns.
constexpr int kStockP = 0, kWaste = 1, kRes = 2, kF0 = 3, kCol = 7;

// A match whose foundations start at 7 (seed found by looking): checked below.
Setup sevens(const GameInfo& g, std::vector<int> opts = {}) {
    for (std::uint64_t seed = 1;; ++seed) {
        Setup st = testSetup(g, 1, seed);
        if (!opts.empty()) st.options = opts;
        auto m = createMatch(st);
        if (rankOf(sol(*m).piles()[kF0].top()) == 7) return st;
    }
}

void canfieldTests() {
    const GameInfo& g = canfieldInfo();
    // The deal: a reserve of 13 (top face up), one foundation card, four columns of one, 34 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    CHECK(s.piles()[kRes].size() == 13 && s.piles()[kRes].down == 12);
    CHECK(s.piles()[kF0].size() == 1);
    for (int f = 1; f < 4; ++f) CHECK(s.piles()[static_cast<size_t>(kF0 + f)].empty());
    for (int c = 0; c < 4; ++c) CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == 1);
    CHECK(s.piles()[kStockP].size() == 34 && s.piles()[kWaste].empty());
    // Three cards a turn by default.
    CHECK(m->apply({kStock, 0, {}}));
    CHECK(s.piles()[kWaste].size() == 3 && s.piles()[kStockP].size() == 31);

    // Foundations start at the base rank (7 here) and wrap from King to Ace.
    auto b = createMatch(sevens(g));
    auto& bs = sol(*b);
    clearPiles(*b);
    bs.testSetPile(kF0, {C(kSpades, 7), C(kSpades, 8)}, 0);
    bs.testSetPile(kF0 + 1, {C(kHearts, 7), C(kHearts, 8), C(kHearts, 9), C(kHearts, 10), C(kHearts, 11),
                             C(kHearts, 12), C(kHearts, 13)}, 0);
    bs.testSetPile(kCol, {C(kHearts, 1)}, 0);
    bs.testSetPile(kCol + 1, {C(kDiamonds, 7)}, 0);
    bs.testSetPile(kCol + 2, {C(kClubs, 1)}, 0);
    bs.testSetPile(kCol + 3, {C(kSpades, 9)}, 0);
    bs.testSetPile(kRes, {C(kClubs, 5), C(kClubs, 2)}, 1);
    CHECK(b->isLegal(mv(kCol, 1, kF0 + 1)));       // AH on KH: the wrap
    CHECK(b->isLegal(mv(kCol + 1, 1, kF0 + 2)));   // a 7 starts a foundation
    CHECK(!b->isLegal(mv(kCol + 2, 1, kF0 + 2)));  // an Ace doesn't
    CHECK(b->isLegal(mv(kCol + 3, 1, kF0)));       // 9S on 8S
    // Columns: down in alternating colours, the King on the Ace.
    bs.testSetPile(kWaste, {C(kClubs, 13)}, 0);
    CHECK(b->isLegal(mv(kWaste, 1, kCol)));         // KC on AH
    CHECK(!b->isLegal(mv(kWaste, 1, kCol + 2)));    // KC on AC: same colour
    CHECK(b->isLegal(mv(kRes, 1, kCol)) == false);  // 2C on AH: wrong way
    // The reserve's top card plays; the next one turns up.
    bs.testSetPile(kCol + 3, {C(kHearts, 3)}, 0);
    CHECK(b->apply(mv(kRes, 1, kCol + 3)));         // 2C on 3H
    CHECK(bs.piles()[kRes].size() == 1 && bs.piles()[kRes].down == 0);
    // Moving a whole column: its gap is filled from the reserve at once.
    CHECK(b->apply(mv(kCol + 3, 1, kF0 + 2)) == false); // 2C can't go up
    bs.testSetPile(kCol + 2, {C(kSpades, 4)}, 0);
    CHECK(b->isLegal(mv(kCol + 3, 2, kCol + 2)));   // 3H 2C (the whole column) on 4S
    CHECK(!b->isLegal(mv(kCol + 3, 1, kCol + 2)));  // 2C on 4S: wrong rank
    CHECK(b->apply(mv(kCol + 3, 2, kCol + 2)));
    CHECK(bs.piles()[kCol + 3].size() == 1 && bs.piles()[kCol + 3].top() == C(kClubs, 5));
    CHECK(bs.piles()[kRes].empty());
    // Part of a column can't move: only its top card or all of it.
    bs.testSetPile(kCol + 1, {C(kDiamonds, 5)}, 0);
    bs.testSetPile(kCol + 2, {C(kSpades, 6), C(kHearts, 5), C(kClubs, 4), C(kHearts, 3)}, 0);
    bs.testSetPile(kCol + 3, {C(kSpades, 4)}, 0);
    CHECK(b->isLegal(mv(kCol + 2, 1, kCol + 3)));   // 3H on 4S
    CHECK(!b->isLegal(mv(kCol + 2, 3, kCol + 1)) && !b->isLegal(mv(kCol + 2, 2, kCol + 1)));
    // With the reserve gone, a gap stays empty until filled from the waste.
    bs.testSetPile(kCol, {}, 0);
    CHECK(b->isLegal(mv(kWaste, 1, kCol)));
    CHECK(!b->isLegal(mv(kCol + 2, 4, kCol)));
    CHECK(!b->isLegal(mv(kCol + 2, 1, kCol)));

    // Options: one card a turn, a single pass.
    {
        auto o = createMatch(sevens(g, {1, 2, 0}));
        auto& os = sol(*o);
        CHECK(o->apply({kStock, 0, {}}));
        CHECK(os.piles()[kWaste].size() == 1);
        for (int i = 0; i < 33; ++i) CHECK(o->apply({kStock, 0, {}}));
        CHECK(os.piles()[kStockP].empty());
        CHECK(!o->isLegal({kStock, 0, {}}));
        CHECK(o->apply({kGiveUp, 0, {}}));
        CHECK(o->resultText().find("Score") == std::string::npos);
    }

    // Winning, and the casino score: -$52 + $5 a card.
    {
        auto w = createMatch(sevens(g));
        auto& ws = sol(*w);
        clearPiles(*w);
        for (int su = 0; su < 4; ++su) {
            std::vector<Card> f;
            for (int k = 0; k < 13; ++k) f.push_back(C(su, (7 + k - 1) % 13 + 1));
            if (su == kHearts) f.pop_back(); // the 6 of Hearts is still out
            ws.testSetPile(kF0 + su, f, 0);
        }
        ws.testSetPile(kCol, {C(kHearts, 6)}, 0);
        std::vector<Pick> sel;
        PickResult r = w->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
        r = w->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
        CHECK(r.act && r.action == mv(kCol, 1, kF0 + kHearts));
        CHECK(w->apply(r.action));
        CHECK(w->over() && ws.won() && w->resultText() == "You won! Score: $208.");
    }

    // The tutorial help names a move from the reserve.
    {
        auto t = createMatch(sevens(g));
        auto& ts = sol(*t);
        clearPiles(*t);
        ts.testSetPile(kRes, {C(kClubs, 2), C(kSpades, 9)}, 1);
        ts.testSetPile(kCol, {C(kHearts, 10)}, 0);
        ts.testSetPile(kCol + 1, {C(kHearts, 4)}, 0);
        ts.testSetPile(kCol + 2, {C(kHearts, 5)}, 0);
        ts.testSetPile(kCol + 3, {C(kHearts, 8)}, 0);
        CHECK(t->tutorialHelp(0).find("9 of Spades can go on the 10 of Hearts") != std::string::npos);
    }

    // Every level finishes its games.
    for (int level = 1; level <= 3; ++level) {
        tabletop::Rng rng(level);
        auto k = createMatch(testSetup(g, 1, 40 + static_cast<std::uint64_t>(level), level));
        int guard = 0;
        while (!k->over() && ++guard < 5000) CHECK(k->apply(k->hiddenCopy(0, rng)->aiAction(0, level, rng)));
        CHECK(k->over());
    }

    const int n = statsGames(200);
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    if (std::getenv("SOLITAIRE_STATS"))
        std::printf("  Canfield computer player (three a turn): won %d of %d, %d cards on the foundations on average\n",
                    w, n, cards);
}

} // namespace

REGISTER_GAME_TEST("Canfield", canfieldTests);
