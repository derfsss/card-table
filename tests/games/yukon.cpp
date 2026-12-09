// Yukon rule checks (docs/rules/yukon.md), on positions set up by hand.
#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0-3 foundations, 4-10 columns.
constexpr int kF0 = 0, kCol = 4;

void yukonTests() {
    const GameInfo& g = yukonInfo();
    // The deal: columns of 1, 6, 7 ... 11 cards, 0..6 face down, no stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    int total = 0;
    for (int c = 0; c < 7; ++c) {
        const auto& p = s.piles()[static_cast<size_t>(kCol + c)];
        CHECK(p.size() == (c == 0 ? 1 : c + 5));
        CHECK(p.down == c);
        CHECK(p.up() == (c == 0 ? 1 : 5));
        total += p.size();
    }
    CHECK(total == 52);
    CHECK(!m->isLegal({kStock, 0, {}}));

    // Any face-up card moves with the cards on it, in any order; only it has to fit.
    clearPiles(*m);
    s.testSetPile(kCol + 0, {C(kClubs, 4), C(kSpades, 9), C(kHearts, 7), C(kClubs, 2), C(kDiamonds, 12)}, 1);
    s.testSetPile(kCol + 1, {C(kSpades, 8)}, 0);
    s.testSetPile(kCol + 2, {C(kHearts, 8)}, 0);
    s.testSetPile(kCol + 3, {C(kSpades, 13), C(kHearts, 5)}, 0);
    CHECK(m->isLegal(mv(kCol + 0, 3, kCol + 1)));  // the 7H (with 2C, QD on it) on the 8S
    CHECK(!m->isLegal(mv(kCol + 0, 3, kCol + 2))); // 7H on 8H: same colour
    CHECK(!m->isLegal(mv(kCol + 0, 5, kCol + 1))); // the face-down 4C can't move
    CHECK(!m->isLegal(mv(kCol + 0, 2, kCol + 1))); // the 2C doesn't fit
    CHECK(!m->isLegal(mv(kCol + 0, 1, kCol + 4))); // only a King to an empty column
    CHECK(m->isLegal(mv(kCol + 3, 2, kCol + 4)));  // the KS and the 5H on it
    CHECK(m->apply(mv(kCol + 0, 3, kCol + 1)));
    CHECK(s.piles()[kCol + 1].size() == 4 && s.piles()[kCol + 1].top() == C(kDiamonds, 12));
    CHECK(s.piles()[kCol + 0].top() == C(kSpades, 9) && s.piles()[kCol + 0].down == 1);
    // Moving the 9S off turns up the 4C.
    s.testSetPile(kCol + 5, {C(kDiamonds, 10)}, 0);
    CHECK(m->apply(mv(kCol + 0, 1, kCol + 5)));
    CHECK(s.piles()[kCol + 0].down == 0 && s.piles()[kCol + 0].top() == C(kClubs, 4));
    // Foundations: an Ace starts one, then up in suit, one card at a time.
    s.testSetPile(kCol + 6, {C(kClubs, 3), C(kClubs, 1)}, 0);
    CHECK(!m->isLegal(mv(kCol + 6, 2, kF0)));
    CHECK(m->apply(mv(kCol + 6, 1, kF0)));
    CHECK(!m->isLegal(mv(kCol + 6, 1, kF0))); // 3C on the Ace
    CHECK(!m->isLegal(mv(kF0, 1, kCol + 1)));  // nothing comes back down

    // Options: Russian Solitaire builds in suit; any card to an empty column.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {1, 1};
        auto r = createMatch(st);
        auto& rs = sol(*r);
        clearPiles(*r);
        rs.testSetPile(kCol, {C(kSpades, 8)}, 0);
        rs.testSetPile(kCol + 1, {C(kHearts, 7), C(kSpades, 7)}, 0);
        CHECK(!r->isLegal(mv(kCol + 1, 2, kCol))); // 7H on 8S: not in suit
        CHECK(r->isLegal(mv(kCol + 1, 1, kCol)));  // 7S on 8S
        CHECK(r->isLegal(mv(kCol + 1, 2, kCol + 2))); // any card to an empty column
    }

    // Winning: the last King goes up, by clicking it twice.
    clearPiles(*m);
    for (int su = 0; su < 4; ++su) s.testSetPile(kF0 + su, suitUpTo(su, su == kHearts ? 12 : 13), 0);
    s.testSetPile(kCol, {C(kHearts, 13)}, 0);
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(!r.act && sel.size() == 1);
    r = m->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(r.act && r.action == mv(kCol, 1, kF0 + kHearts));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText().rfind("You won!", 0) == 0);

    // Giving up.
    auto q = createMatch(testSetup(g, 1, 5));
    CHECK(q->apply({kGiveUp, 0, {}}));
    CHECK(q->over() && q->resultText() == "Game over: 0 of 52 cards on the foundations.");

    // Clicking a card in the middle of a column picks it up with the cards on it.
    auto c = createMatch(testSetup(g, 1, 6));
    auto& cs = sol(*c);
    clearPiles(*c);
    cs.testSetPile(kCol, {C(kSpades, 8)}, 0);
    cs.testSetPile(kCol + 1, {C(kClubs, 2), C(kHearts, 7), C(kClubs, 11)}, 1);
    sel.clear();
    r = c->pick(0, sel, {Pick::CardPick, kCol + 1, 1, -1});
    CHECK(!r.act && sel.size() == 1);
    r = c->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(r.act && r.action == mv(kCol + 1, 2, kCol));
    const std::string help = c->tutorialHelp(0);
    CHECK(help.find("7 of Hearts (and the card on it) can go on the 8 of Spades") != std::string::npos);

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
        std::printf("  Yukon computer player: won %d of %d, %d cards on the foundations on average\n", w, n, cards);
    std::vector<int> o = {1, 0};
    const int wr = soloWinRate(g, n, &o, &cards);
    if (std::getenv("SOLITAIRE_STATS"))
        std::printf("  Russian Solitaire computer player: won %d of %d, %d cards on the foundations on average\n", wr, n,
                    cards);
}

} // namespace

REGISTER_GAME_TEST("Yukon", yukonTests);
