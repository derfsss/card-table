// Spider rule checks (docs/rules/spider.md), on positions set up by hand.
#include <algorithm>

#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0 stock, 1-8 foundations, 9-18 columns.
constexpr int kStockP = 0, kF0 = 1, kCol = 9;

std::vector<Card> run(int suit, int from, int to) { // from > to, descending
    std::vector<Card> v;
    for (int r = from; r >= to; --r) v.push_back(C(suit, r));
    return v;
}

void spiderTests() {
    const GameInfo& g = spiderInfo();
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    // The deal: 6,6,6,6,5,5,5,5,5,5, top card face up; 50 in the stock.
    for (int c = 0; c < 10; ++c) {
        const auto& p = s.piles()[static_cast<size_t>(kCol + c)];
        CHECK(p.size() == (c < 4 ? 6 : 5) && p.down == p.size() - 1);
    }
    CHECK(s.piles()[kStockP].size() == 50);
    // Dealing puts one face-up card on every column.
    CHECK(m->apply({kStock, 0, {}}));
    CHECK(s.piles()[kStockP].size() == 40 && s.piles()[kCol].size() == 7 && s.piles()[kCol].up() == 2);

    clearPiles(*m);
    s.testSetPile(kStockP, run(kClubs, 13, 4), 10);
    s.testSetPile(kCol + 0, {C(kSpades, 8)}, 0);
    s.testSetPile(kCol + 1, {C(kDiamonds, 5), C(kHearts, 7)}, 1);
    s.testSetPile(kCol + 2, {C(kSpades, 9)}, 0);
    s.testSetPile(kCol + 3, {C(kSpades, 8), C(kHearts, 7)}, 0);
    s.testSetPile(kCol + 4, {C(kSpades, 8), C(kSpades, 7)}, 0);
    for (int c = 5; c < 10; ++c) s.testSetPile(kCol + c, {C(kClubs, 2)}, 0);
    CHECK(m->isLegal(mv(kCol + 1, 1, kCol + 0)));  // any suit, one lower
    CHECK(!m->isLegal(mv(kCol + 1, 1, kCol + 2))); // 7 on 9
    CHECK(!m->isLegal(mv(kCol + 3, 2, kCol + 2))); // 8S 7H: two suits, can't move together
    CHECK(m->isLegal(mv(kCol + 4, 2, kCol + 2)));  // 8S 7S: one suit
    CHECK(m->isLegal({kStock, 0, {}}));            // no column is empty
    // Moving the 7H turns up the 5D.
    CHECK(m->apply(mv(kCol + 1, 1, kCol + 0)));
    CHECK(s.piles()[kCol + 1].down == 0 && s.piles()[kCol + 1].top() == C(kDiamonds, 5));
    // An empty column takes any card, and stops the deal.
    CHECK(!m->apply(mv(kCol + 1, 1, kCol + 5))); // 5 on 2: no
    s.testSetPile(kCol + 5, {}, 0);
    CHECK(m->isLegal(mv(kCol + 1, 1, kCol + 5)));
    CHECK(!m->isLegal({kStock, 0, {}}));
    CHECK(m->scene(0, {}).prompt.find("Fill the empty columns before dealing") != std::string::npos);
    {
        Setup st = testSetup(g, 1, 3);
        st.options = {0, 1, 1}; // Relaxed: deal any time
        auto r = createMatch(st);
        sol(*r).testSetPile(kCol, {}, 0);
        CHECK(r->isLegal({kStock, 0, {}}));
    }

    // A finished run goes off to a foundation by itself.
    clearPiles(*m);
    s.testSetPile(kCol, run(kHearts, 13, 2), 0);
    s.testSetPile(kCol + 1, {C(kSpades, 9), C(kHearts, 1)}, 1);
    CHECK(m->apply(mv(kCol + 1, 1, kCol)));
    CHECK(s.piles()[kCol].empty() && s.piles()[kF0].size() == 13 && s.onFoundations() == 13);
    CHECK(s.piles()[kF0].top() == C(kHearts, 13));
    CHECK(s.piles()[kCol + 1].up() == 1); // the 9S turned up

    // Winning: the eighth run.
    clearPiles(*m);
    for (int f = 0; f < 7; ++f) {
        std::vector<Card> v = run(kSpades, 13, 1);
        std::reverse(v.begin(), v.end());
        s.testSetPile(kF0 + f, v, 0);
    }
    s.testSetPile(kCol, run(kSpades, 13, 2), 0);
    s.testSetPile(kCol + 1, {C(kSpades, 1)}, 0);
    // Clicking the Ace twice moves it to the best place: onto the 2S.
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCol + 1, 0, -1});
    r = m->pick(0, sel, {Pick::CardPick, kCol + 1, 0, -1});
    CHECK(r.act && r.action == mv(kCol + 1, 1, kCol));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText().rfind("You won!", 0) == 0);

    // Give up.
    auto q = createMatch(testSetup(g, 1, 5));
    CHECK(q->apply({kGiveUp, 0, {}}));
    CHECK(q->over() && q->resultText() == "Game over: 0 of 104 cards on the foundations. Score: 500." &&
          q->waitingOn().empty());

    // One suit: every card a spade; two suits: spades and hearts.
    for (int suits = 1; suits <= 2; ++suits) {
        Setup st = testSetup(g, 1, 9);
        st.options = {suits, 0, 1};
        auto o = createMatch(st);
        int spades = 0, hearts = 0;
        for (const auto& p : sol(*o).piles())
            for (Card c : p.cards) spades += suitOf(c) == kSpades, hearts += suitOf(c) == kHearts;
        CHECK(spades == (suits == 2 ? 104 : 52) && hearts == (suits == 2 ? 0 : 52));
    }

    // Clicking the stock deals; clicking a run then a card moves it.
    auto c = createMatch(testSetup(g, 1, 6));
    sel.clear();
    r = c->pick(0, sel, {Pick::CardPick, kStockP, 0, -1});
    CHECK(r.act && r.action.type == kStock);
    clearPiles(*c);
    sol(*c).testSetPile(kCol, run(kSpades, 8, 6), 0);
    sol(*c).testSetPile(kCol + 1, {C(kHearts, 9)}, 0);
    r = c->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(!r.act && sel.size() == 1);
    r = c->pick(0, sel, {Pick::CardPick, kCol + 1, 0, -1});
    CHECK(r.act && r.action == mv(kCol, 3, kCol + 1));
    CHECK(c->tutorialHelp(0).find("can go on the 9 of Hearts (any suit, one lower)") != std::string::npos);

    const int n = statsGames(40);
    int cards = 0;
    const char* names[] = {"four suits", "two suits", "one suit"};
    for (int suits = 0; suits < 3; ++suits) {
        std::vector<int> o = {suits, 0, 1};
        const int w = soloWinRate(g, n, &o, &cards);
        if (std::getenv("SOLITAIRE_STATS")) std::printf("  Spider computer player (%s): won %d of %d, %d cards on the foundations on average\n",
                    names[suits], w, n, cards);
    }
}

} // namespace

REGISTER_GAME_TEST("Spider", spiderTests);
