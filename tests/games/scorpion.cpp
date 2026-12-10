// Scorpion rule checks (docs/rules/scorpion.md), on positions set up by hand.
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0 the spare cards (stock), 1-7 columns.
constexpr int kStockP = 0, kCol = 1;

// A whole suit, King at the bottom.
std::vector<Card> suitDown(int suit) {
    std::vector<Card> v;
    for (int r = 13; r >= 1; --r) v.push_back(C(suit, r));
    return v;
}

void scorpionTests() {
    const GameInfo& g = scorpionInfo();
    // The deal: seven columns of seven, three face down in the first four; three spare cards.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    for (int c = 0; c < 7; ++c) {
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == 7);
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].down == (c < 4 ? 3 : 0));
    }
    CHECK(s.piles()[kStockP].size() == 3);
    // Dealing the spares puts one on each of the first three columns, face up; only once.
    CHECK(m->apply({kStock, 0, {}}));
    for (int c = 0; c < 7; ++c) CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == (c < 3 ? 8 : 7));
    CHECK(s.piles()[kCol].up() == 5);
    CHECK(!m->isLegal({kStock, 0, {}}));

    // Any face-up card moves with the cards on it, onto the next card up of its suit.
    clearPiles(*m);
    s.testSetPile(kCol, {C(kHearts, 4), C(kSpades, 9), C(kHearts, 7), C(kClubs, 2), C(kDiamonds, 12)}, 1);
    s.testSetPile(kCol + 1, {C(kHearts, 8)}, 0);
    s.testSetPile(kCol + 2, {C(kSpades, 8)}, 0);
    s.testSetPile(kCol + 3, {C(kSpades, 13), C(kClubs, 1)}, 0);
    CHECK(m->isLegal(mv(kCol, 3, kCol + 1)));       // 7H (with 2C, QD) on 8H
    CHECK(!m->isLegal(mv(kCol, 3, kCol + 2)));      // 7H on 8S: not in suit
    CHECK(!m->isLegal(mv(kCol, 1, kCol + 4)));      // only a King to an empty column
    CHECK(m->isLegal(mv(kCol + 3, 2, kCol + 4)));   // the KS and the AC on it
    CHECK(!m->isLegal(mv(kCol, 5, kCol + 1)));      // a face-down card doesn't move
    CHECK(m->apply(mv(kCol, 3, kCol + 1)));
    s.testSetPile(kCol + 5, {C(kSpades, 10)}, 0);
    CHECK(m->apply(mv(kCol, 1, kCol + 5)));         // 9S on 10S turns up the 4H
    CHECK(s.piles()[kCol].down == 0 && s.piles()[kCol].top() == C(kHearts, 4));
    // Nothing goes on an Ace.
    s.testSetPile(kCol + 6, {C(kClubs, 2)}, 0);
    CHECK(!m->isLegal(mv(kCol + 6, 1, kCol + 3)));

    // Wasp: any card to an empty column. The spare cards on show.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {1, 1, 1};
        auto w = createMatch(st);
        auto& ws = sol(*w);
        CHECK(ws.piles()[kCol + 3].down == 0 && ws.piles()[kCol + 2].down == 3); // Scorpion II
        const Scene sc = w->scene(0, {});
        for (const Zone& z : sc.zones)
            if (z.id == kStockP) {
                CHECK(z.cards.size() == 3);
                for (size_t i = 0; i < z.cards.size(); ++i)
                    CHECK(z.cards[i].up && z.cards[i].card == ws.piles()[kStockP].cards[i]);
            }
        clearPiles(*w);
        ws.testSetPile(kCol, {C(kHearts, 4), C(kClubs, 6)}, 0);
        CHECK(w->isLegal(mv(kCol, 1, kCol + 1)));
    }

    // Winning: the fourth suit is finished in its column; finished suits stay put.
    clearPiles(*m);
    for (int su = 0; su < 3; ++su) s.testSetPile(kCol + su, suitDown(su), 0);
    auto spades = suitDown(kSpades);
    spades.pop_back(); // the Ace of Spades is elsewhere
    s.testSetPile(kCol + 3, spades, 0);
    s.testSetPile(kCol + 4, {C(kSpades, 1)}, 0);
    CHECK(!m->over());
    CHECK(m->scene(0, {}).sidebar[1] == "Suits finished: 3 of 4");
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCol + 4, 0, -1});
    r = m->pick(0, sel, {Pick::CardPick, kCol + 4, 0, -1});
    CHECK(r.act && r.action == mv(kCol + 4, 1, kCol + 3));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText() == "You won!");

    // Giving up; the help names a move.
    auto q = createMatch(testSetup(g, 1, 5));
    auto& qs = sol(*q);
    clearPiles(*q);
    qs.testSetPile(kCol, {C(kDiamonds, 10)}, 0);
    qs.testSetPile(kCol + 1, {C(kClubs, 3), C(kClubs, 3), C(kDiamonds, 9), C(kHearts, 5)}, 2);
    CHECK(q->tutorialHelp(0).find("9 of Diamonds (and the card on it) can go on the 10 of Diamonds") !=
          std::string::npos);
    CHECK(q->apply({kGiveUp, 0, {}}));
    CHECK(q->over() && q->resultText() == "Game over: 0 of 4 suits finished.");

    // Every level finishes its games.
    for (int level = 1; level <= 3; ++level) {
        tabletop::Rng rng(level);
        auto k = createMatch(testSetup(g, 1, 40 + static_cast<std::uint64_t>(level), level));
        int guard = 0;
        while (!k->over() && ++guard < 5000) CHECK(k->apply(k->hiddenCopy(0, rng)->aiAction(0, level, rng)));
        CHECK(k->over());
    }

    const int n = statsGames(200);
    const int w = soloWinRate(g, n);
    if (std::getenv("SOLITAIRE_STATS")) std::printf("  Scorpion computer player: won %d of %d\n", w, n);
}

} // namespace

REGISTER_GAME_TEST("Scorpion", scorpionTests);
