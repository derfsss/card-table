// Klondike rule checks (docs/rules/klondike.md), on positions set up by hand.
#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;
using solitaire::kGiveUp;
using solitaire::kStock;

namespace {

// Pile numbers: 0 stock, 1 waste, 2-5 foundations, 6-12 columns.
constexpr int kStockP = 0, kWaste = 1, kF0 = 2, kCol = 6;

void klondikeTests() {
    const GameInfo& g = klondikeInfo();
    // The deal: columns of 1..7 with only the top card face up; 24 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& s = sol(*m);
    for (int c = 0; c < 7; ++c) {
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].size() == c + 1);
        CHECK(s.piles()[static_cast<size_t>(kCol + c)].down == c);
    }
    CHECK(s.piles()[kStockP].size() == 24 && s.piles()[kWaste].empty());
    CHECK(m->waitingOn() == std::vector<int>{0});
    // Turning one card from the stock.
    CHECK(m->apply({kStock, 0, {}}));
    CHECK(s.piles()[kStockP].size() == 23 && s.piles()[kWaste].size() == 1);

    // A position: 8S | (2C face down) 7H | 7C | KD | empty | 8D | 9C
    clearPiles(*m);
    s.testSetPile(kCol + 0, {C(kSpades, 8)}, 0);
    s.testSetPile(kCol + 1, {C(kClubs, 2), C(kHearts, 7)}, 1);
    s.testSetPile(kCol + 2, {C(kClubs, 7)}, 0);
    s.testSetPile(kCol + 3, {C(kDiamonds, 13)}, 0);
    s.testSetPile(kCol + 5, {C(kDiamonds, 8)}, 0);
    s.testSetPile(kCol + 6, {C(kClubs, 9), C(kHearts, 8), C(kSpades, 7)}, 0);
    s.testSetPile(kWaste, {C(kSpades, 1)}, 0);
    s.testSetPile(kStockP, {C(kSpades, 2), C(kHearts, 1)}, 2);
    CHECK(m->isLegal(mv(kCol + 1, 1, kCol + 0)));  // red 7 on black 8
    CHECK(!m->isLegal(mv(kCol + 2, 1, kCol + 0))); // black 7 on black 8
    CHECK(m->isLegal(mv(kCol + 2, 1, kCol + 5)));  // black 7 on red 8
    CHECK(!m->isLegal(mv(kCol + 1, 1, kCol + 4))); // only a King to an empty column
    CHECK(m->isLegal(mv(kCol + 3, 1, kCol + 4)));
    CHECK(!m->isLegal(mv(kCol + 1, 2, kCol + 0))); // a face-down card can't move
    CHECK(!m->isLegal(mv(kCol + 6, 2, kCol + 0)));         // the run 8H 7S on the 8S: wrong rank
    CHECK(m->isLegal(mv(kCol + 6, 1, kCol + 5)));          // the 7S on the 8D
    CHECK(m->isLegal(mv(kCol + 6, 2, kCol + 5)) == false); // 8H on 8D
    CHECK(!m->isLegal(mv(kCol + 6, 3, kCol + 4)));         // a 9 to an empty column
    CHECK(!m->isLegal(mv(kWaste, 1, kCol + 4)));
    CHECK(m->isLegal(mv(kWaste, 1, kF0)));          // an Ace starts a foundation
    CHECK(!m->isLegal(mv(kCol + 2, 1, kF0)));       // a 7 does not
    // Moving the red 7 turns up the card under it.
    CHECK(m->apply(mv(kCol + 1, 1, kCol + 0)));
    CHECK(s.piles()[kCol + 1].down == 0 && s.piles()[kCol + 1].top() == C(kClubs, 2));
    // A run moves together: 8S 7H can't go on the 8D (wrong rank), but 7S can come off 9C 8H.
    CHECK(!m->isLegal(mv(kCol + 0, 2, kCol + 5)));
    // Foundations build up in suit.
    CHECK(m->apply(mv(kWaste, 1, kF0)));
    CHECK(!m->isLegal(mv(kCol + 1, 1, kF0)));       // 2C on AS
    CHECK(m->apply({kStock, 0, {}}));               // turns the AH (top of the stock)
    CHECK(s.piles()[kWaste].top() == C(kHearts, 1));
    CHECK(m->apply({kStock, 0, {}}));               // then the 2S
    CHECK(m->isLegal(mv(kWaste, 1, kF0)));          // 2S on AS
    CHECK(m->apply(mv(kWaste, 1, kF0)));
    // Back from a foundation (allowed by default): the 2S onto a red 3.
    s.testSetPile(kCol + 4, {C(kHearts, 3)}, 0);
    CHECK(m->isLegal(mv(kF0, 1, kCol + 4)));
    // Stock empty: with unlimited passes the waste turns over.
    CHECK(s.piles()[kStockP].empty());
    CHECK(m->isLegal({kStock, 0, {}}) == !s.piles()[kWaste].empty());

    // Options: not back from the foundations; one pass; draw three.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {1, 2, 0, 1};
        auto k = createMatch(st);
        auto& ks = sol(*k);
        CHECK(k->apply({kStock, 0, {}}));
        CHECK(ks.piles()[kWaste].size() == 3);
        for (int i = 0; i < 7; ++i) CHECK(k->apply({kStock, 0, {}}));
        CHECK(ks.piles()[kStockP].empty());
        CHECK(!k->isLegal({kStock, 0, {}})); // one pass only
        clearPiles(*k);
        ks.testSetPile(kF0, {C(kSpades, 1), C(kSpades, 2)}, 0);
        ks.testSetPile(kCol, {C(kHearts, 3)}, 0);
        CHECK(!k->isLegal(mv(kF0, 1, kCol)));
    }

    // Winning: the last King goes up.
    clearPiles(*m);
    for (int su = 0; su < 4; ++su) s.testSetPile(kF0 + su, suitUpTo(su, su == kHearts ? 12 : 13), 0);
    s.testSetPile(kCol, {C(kHearts, 13)}, 0);
    CHECK(!m->over());
    // Clicking the King twice sends it to its foundation.
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(!r.act && sel.size() == 1);
    r = m->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(r.act && r.action == mv(kCol, 1, kF0 + kHearts));
    CHECK(m->apply(r.action));
    CHECK(m->over() && s.won() && m->resultText().rfind("You won!", 0) == 0);
    CHECK(m->standings() == std::vector<int>{0});
    CHECK(m->waitingOn().empty());

    // Giving up ends the game, after a second click to confirm.
    auto q = createMatch(testSetup(g, 1, 5));
    sel.clear();
    r = q->pick(0, sel, {Pick::ButtonPick, -1, -1, solitaire::kBtnGiveUp});
    CHECK(!r.act);
    r = q->pick(0, sel, {Pick::ButtonPick, -1, -1, solitaire::kBtnGiveUp});
    CHECK(r.act && r.action.type == kGiveUp);
    CHECK(q->apply(r.action));
    CHECK(q->over() && q->resultText() == "Game over: 0 of 52 cards on the foundations. Score: 0.");

    // Click a card, then click where it goes; clicking the stock turns a card.
    auto c = createMatch(testSetup(g, 1, 6));
    auto& cs = sol(*c);
    clearPiles(*c);
    cs.testSetPile(kCol, {C(kSpades, 8)}, 0);
    cs.testSetPile(kCol + 1, {C(kClubs, 2), C(kHearts, 7)}, 1);
    cs.testSetPile(kStockP, {C(kClubs, 5)}, 1);
    sel.clear();
    r = c->pick(0, sel, {Pick::CardPick, kCol + 1, 1, -1});
    CHECK(!r.act && sel.size() == 1);
    const Scene sc = c->scene(0, sel);
    for (const Zone& z : sc.zones) {
        if (z.id == kCol + 1) CHECK(z.cards[1].sel && !z.cards[0].up && z.cards[0].card == kNoCard);
    }
    r = c->pick(0, sel, {Pick::CardPick, kCol, 0, -1});
    CHECK(r.act && r.action == mv(kCol + 1, 1, kCol) && sel.empty());
    r = c->pick(0, sel, {Pick::CardPick, kCol + 1, 0, -1}); // a face-down card: nothing
    CHECK(!r.act && sel.empty());
    r = c->pick(0, sel, {Pick::CardPick, kStockP, 0, -1});
    CHECK(r.act && r.action.type == kStock);

    // The tutorial: the help names a move and why.
    const std::string help = c->tutorialHelp(0);
    CHECK(help.find("7 of Hearts can go on the 8 of Spades (red on black") != std::string::npos);

    const int n = statsGames(200);
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    if (std::getenv("SOLITAIRE_STATS")) std::printf("  Klondike computer player (draw 1): won %d of %d, %d cards on the foundations on average\n", w, n,
                cards);
    std::vector<int> o = {1, 0, 1, 0};
    const int w3 = soloWinRate(g, n, &o, &cards);
    if (std::getenv("SOLITAIRE_STATS")) std::printf("  Klondike computer player (draw 3): won %d of %d, %d cards on the foundations on average\n", w3, n,
                cards);
}

} // namespace

REGISTER_GAME_TEST("Klondike", klondikeTests);
