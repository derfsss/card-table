// Forty Thieves rule checks (docs/rules/fortythieves.md), on positions set up by hand.
#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0 stock, 1 waste, 2-9 foundations, 10-19 columns.
constexpr int kStockP = 0, kWaste = 1, kF0 = 2, kCol = 10;

void fortyThievesTests() {
    const GameInfo& g = fortyThievesInfo();
    // The deal: two packs, ten columns of four face up, 64 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    for (int c = 0; c < 10; ++c) {
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == 4);
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].down == 0);
    }
    CHECK(s.piles()[kStockP].size() == 64 && s.piles()[kWaste].empty());
    CHECK(m->apply({kStock, 0, {}}));
    CHECK(s.piles()[kStockP].size() == 63 && s.piles()[kWaste].size() == 1);

    // Building down in suit, one card at a time; any card to an empty column.
    clearPiles(*m);
    s.testSetPile(kCol, {C(kSpades, 8)}, 0);
    s.testSetPile(kCol + 1, {C(kHearts, 9), C(kSpades, 7), C(kSpades, 6)}, 0);
    s.testSetPile(kCol + 2, {C(kHearts, 7)}, 0);
    s.testSetPile(kCol + 3, {C(kClubs, 1), C(kClubs, 1)}, 0); // two packs: two of each card
    CHECK(!m->isLegal(mv(kCol + 2, 1, kCol)));      // 7H on 8S: not in suit
    CHECK(!m->isLegal(mv(kCol + 1, 2, kCol)));      // the run 7S 6S doesn't move together
    CHECK(m->isLegal(mv(kCol + 1, 1, kCol + 4)));   // any card to an empty column
    CHECK(m->apply(mv(kCol + 1, 1, kCol + 4)));
    CHECK(m->apply(mv(kCol + 1, 1, kCol)));         // 7S on 8S
    CHECK(m->apply(mv(kCol + 4, 1, kCol)));         // then 6S on it
    CHECK(s.piles()[kCol].size() == 3);
    // Eight foundations: both Aces of Clubs start one each.
    CHECK(m->apply(mv(kCol + 3, 1, kF0)));
    CHECK(m->apply(mv(kCol + 3, 1, kF0 + 1)));
    CHECK(!m->isLegal(mv(kCol + 2, 1, kF0 + 2)));   // a 7 doesn't start one
    CHECK(!m->isLegal(mv(kF0, 1, kCol + 3)));       // nothing comes back down
    // The waste's top card plays.
    s.testSetPile(kWaste, {C(kHearts, 2), C(kClubs, 2)}, 0);
    CHECK(m->isLegal(mv(kWaste, 1, kF0)));
    CHECK(!m->isLegal(mv(kWaste, 2, kF0)));
    // One pass: an empty stock can't be turned over.
    s.testSetPile(kStockP, {}, 0);
    CHECK(!m->isLegal({kStock, 0, {}}));

    // Options: two passes; runs in suit move together.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {1, 1};
        auto o = createMatch(st);
        auto& os = sol(*o);
        for (int i = 0; i < 64; ++i) CHECK(o->apply({kStock, 0, {}}));
        CHECK(o->apply({kStock, 0, {}})); // the waste turned over
        CHECK(os.piles()[kStockP].size() == 64 && os.piles()[kWaste].empty());
        for (int i = 0; i < 64; ++i) CHECK(o->apply({kStock, 0, {}}));
        CHECK(!o->isLegal({kStock, 0, {}}));
        clearPiles(*o);
        os.testSetPile(kCol, {C(kSpades, 8)}, 0);
        os.testSetPile(kCol + 1, {C(kHearts, 9), C(kSpades, 7), C(kSpades, 6)}, 0);
        CHECK(o->isLegal(mv(kCol + 1, 2, kCol)));
        CHECK(!o->isLegal(mv(kCol + 1, 3, kCol + 2))); // 9H 7S 6S isn't a run
    }

    // Winning: the last King goes up, by clicking it twice.
    clearPiles(*m);
    for (int f = 0; f < 8; ++f) s.testSetPile(kF0 + f, suitUpTo(f % 4, f == 7 ? 12 : 13), 0);
    s.testSetPile(kCol + 5, {C(kSpades, 13)}, 0);
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCol + 5, 0, -1});
    r = m->pick(0, sel, {Pick::CardPick, kCol + 5, 0, -1});
    CHECK(r.act && r.action == mv(kCol + 5, 1, kF0 + 7));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText() == "You won!");

    // Giving up; the help names a move.
    auto q = createMatch(testSetup(g, 1, 5));
    auto& qs = sol(*q);
    clearPiles(*q);
    qs.testSetPile(kCol, {C(kDiamonds, 10)}, 0);
    qs.testSetPile(kCol + 1, {C(kClubs, 3), C(kDiamonds, 9)}, 0);
    CHECK(q->tutorialHelp(0).find("9 of Diamonds can go on the 10 of Diamonds (same suit, one lower)") !=
          std::string::npos);
    CHECK(q->apply({kGiveUp, 0, {}}));
    CHECK(q->over() && q->resultText() == "Game over: 0 of 104 cards on the foundations.");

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
        std::printf("  Forty Thieves computer player: won %d of %d, %d cards on the foundations on average\n", w, n,
                    cards);
}

} // namespace

REGISTER_GAME_TEST("Forty Thieves", fortyThievesTests);
