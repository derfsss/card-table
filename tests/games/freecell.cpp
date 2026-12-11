// FreeCell rule checks (docs/rules/freecell.md), on positions set up by hand.
#include <algorithm>

#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;

namespace {

// Pile numbers: 0-3 foundations, 4-11 columns, 12.. free cells.
constexpr int kF0 = 0, kCol = 4, kCell = 12;

// Columns 0..7 each get one filler card (no empty columns), except those in `empty`.
void fill(Match& m, std::vector<int> empty) {
    const Card filler[8] = {C(kClubs, 2), C(kClubs, 3), C(kClubs, 4), C(kClubs, 5),
                            C(kClubs, 6), C(kDiamonds, 2), C(kDiamonds, 3), C(kDiamonds, 4)};
    for (int c = 0; c < 8; ++c)
        if (std::find(empty.begin(), empty.end(), c) == empty.end()) sol(m).testSetPile(kCol + c, {filler[c]}, 0);
}

void freecellTests() {
    const GameInfo& g = freecellInfo();
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    // The deal: 7,7,7,7,6,6,6,6 all face up; four empty cells.
    for (int c = 0; c < 8; ++c) {
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == (c < 4 ? 7 : 6));
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].down == 0);
    }
    CHECK(s.piles().size() == 16);

    // The run KH QS JH 10S 9H 8S 7H in column 0; the KD in column 1.
    const std::vector<Card> run = {C(kHearts, 13), C(kSpades, 12), C(kHearts, 11), C(kSpades, 10),
                                   C(kHearts, 9),  C(kSpades, 8),  C(kHearts, 7)};
    clearPiles(*m);
    fill(*m, {});
    s.testSetPile(kCol, run, 0);
    s.testSetPile(kCol + 1, {C(kDiamonds, 13)}, 0);
    // Six cards (QS..7H) onto the KD: 4 free cells, no empty column: at most 5.
    CHECK(!m->isLegal(mv(kCol, 6, kCol + 1)));
    CHECK(!m->isLegal(mv(kCol, 6, kCol + 2)));             // and not onto a 3 of clubs
    // One empty column: (4+1) * 2 = 10.
    s.testSetPile(kCol + 7, {}, 0);
    CHECK(m->isLegal(mv(kCol, 6, kCol + 1)));
    // To the empty column itself: (4+1) * 1 = 5.
    CHECK(m->isLegal(mv(kCol, 5, kCol + 7)));
    CHECK(!m->isLegal(mv(kCol, 6, kCol + 7)));
    // Two empty columns: 5 * 4 = 20 onto a card, 10 to an empty column.
    s.testSetPile(kCol + 6, {}, 0);
    CHECK(m->isLegal(mv(kCol, 7, kCol + 7)));
    // Three cells full, no empty column: (1+1) = 2.
    fill(*m, {});
    s.testSetPile(kCol, run, 0);
    s.testSetPile(kCol + 1, {C(kDiamonds, 9)}, 0);
    for (int i = 0; i < 3; ++i) s.testSetPile(kCell + i, {C(kClubs, 7 + i)}, 0);
    CHECK(m->isLegal(mv(kCol, 2, kCol + 1)));  // 8S 7H on 9D
    CHECK(!m->isLegal(mv(kCol, 3, kCol + 2))); // not a fit, and three is too many anyway
    s.testSetPile(kCol + 1, {C(kSpades, 11)}, 0);
    CHECK(!m->isLegal(mv(kCol, 4, kCol + 1))); // 10S..7H can't go on a black J
    s.testSetPile(kCol + 1, {C(kDiamonds, 11)}, 0);
    CHECK(!m->isLegal(mv(kCol, 4, kCol + 1))); // four cards with one free cell: 2 at most
    // A broken run can't move together.
    s.testSetPile(kCol + 2, {C(kSpades, 9), C(kClubs, 8)}, 0);
    s.testSetPile(kCol + 3, {C(kHearts, 10)}, 0);
    CHECK(!m->isLegal(mv(kCol + 2, 2, kCol + 3)));
    // Cells: one card into an empty cell, never two, never into a full one.
    CHECK(m->isLegal(mv(kCol, 1, kCell + 3)));
    CHECK(!m->isLegal(mv(kCol, 2, kCell + 3)));
    CHECK(!m->isLegal(mv(kCol, 1, kCell)));
    // From a cell onto a column: the 9C on the red 10.
    CHECK(m->isLegal(mv(kCell + 2, 1, kCol + 3)));
    // Any card to an empty column.
    s.testSetPile(kCol + 5, {}, 0);
    CHECK(m->isLegal(mv(kCell, 1, kCol + 5)));
    // Foundations: Aces first, in suit, and never back down.
    s.testSetPile(kCol + 6, {C(kSpades, 1)}, 0);
    s.testSetPile(kCol + 7, {C(kSpades, 2)}, 0);
    CHECK(!m->isLegal(mv(kCol + 7, 1, kF0)));
    CHECK(m->apply(mv(kCol + 6, 1, kF0)));
    CHECK(m->isLegal(mv(kCol + 7, 1, kF0)));
    CHECK(!m->isLegal(mv(kF0, 1, kCol + 6)));

    // Options: 2 cells; same suit (Baker's Game); one card at a time.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {2, 1, 1};
        auto b = createMatch(st);
        CHECK(sol(*b).piles().size() == 14);
        clearPiles(*b);
        fill(*b, {7});
        sol(*b).testSetPile(kCol, run, 0);
        sol(*b).testSetPile(kCol + 1, {C(kSpades, 8)}, 0);
        sol(*b).testSetPile(kCol + 2, {C(kHearts, 8)}, 0);
        CHECK(!b->isLegal(mv(kCol, 1, kCol + 1))); // 7H on 8S: not the same suit
        CHECK(b->isLegal(mv(kCol, 1, kCol + 2)));  // 7H on 8H
        CHECK(!b->isLegal(mv(kCol, 2, kCol + 7))); // one card at a time
    }

    // Winning, by clicking the last King twice.
    clearPiles(*m);
    for (int su = 0; su < 4; ++su) s.testSetPile(kF0 + su, suitUpTo(su, su == kClubs ? 12 : 13), 0);
    s.testSetPile(kCell + 1, {C(kClubs, 13)}, 0);
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCell + 1, 0, -1});
    CHECK(!r.act);
    r = m->pick(0, sel, {Pick::CardPick, kCell + 1, 0, -1});
    CHECK(r.act && r.action == mv(kCell + 1, 1, kF0 + kClubs));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText() == "You won!");

    // The top row's labels; the cards that can move at once never more
    // than the cards still to play.
    {
        auto lb = createMatch(testSetup(g, 1, 5));
        int cells = 0, founds = 0;
        for (const Zone& z : lb->scene(0, {}).zones) {
            cells += z.label == "Free cells";
            founds += z.label == "Foundations";
        }
        CHECK(cells == 1 && founds == 1);
        clearPiles(*lb);
        sol(*lb).testSetPile(kCol, {C(kHearts, 13)}, 0);
        const auto side = lb->scene(0, {}).sidebar;
        CHECK(std::find(side.begin(), side.end(), "Cards you can move at once: 1") != side.end());
    }

    // Give up.
    auto q = createMatch(testSetup(g, 1, 5));
    CHECK(q->apply({kGiveUp, 0, {}}));
    CHECK(q->over() && q->resultText().rfind("You lost: ", 0) == 0 && q->standings() == std::vector<int>{0});

    // Click a run, then the card it goes on.
    auto c = createMatch(testSetup(g, 1, 6));
    clearPiles(*c);
    fill(*c, {});
    sol(*c).testSetPile(kCol, run, 0);
    sol(*c).testSetPile(kCol + 1, {C(kClubs, 10)}, 0);
    sel.clear();
    r = c->pick(0, sel, {Pick::CardPick, kCol, 4, -1}); // the 9H with 8S 7H on it
    CHECK(!r.act && sel.size() == 1);
    r = c->pick(0, sel, {Pick::CardPick, kCol + 1, 0, -1});
    CHECK(r.act && r.action == mv(kCol, 3, kCol + 1));
    CHECK(c->tutorialHelp(0).find(" can go ") != std::string::npos);

    const int n = statsGames(200);
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    if (std::getenv("SOLITAIRE_STATS")) std::printf("  FreeCell computer player: won %d of %d, %d cards on the foundations on average\n", w, n, cards);
}

} // namespace

REGISTER_GAME_TEST("FreeCell", freecellTests);
