// Accordion rule checks (docs/rules/accordion.md), on rows set up by hand.
#include <cstdlib>

#include "families/patience/patience.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;

namespace {

constexpr int kMove = 1, kDeal = 2, kStockZone = 100;

Card C(int suit, int rank) { return makeCard(suit, rank == 1 ? kAce : rank); }
patience::Patience& pat(Match& m) { return dynamic_cast<patience::Patience&>(m); }
Action mv(int pile, int d) { return {kMove, 0, {pile, d}}; }

int piles(const Match& m) {
    int n = 0;
    for (const Zone& z : m.scene(0, {}).zones) n += z.id >= 0 && z.id < 52;
    return n;
}
Card topOf(const Match& m, int pile) {
    for (const Zone& z : m.scene(0, {}).zones)
        if (z.id == pile) return z.cards.back().card;
    return kNoCard;
}
int countOf(const Match& m, int pile) {
    for (const Zone& z : m.scene(0, {}).zones)
        if (z.id == pile) return z.count;
    return -1;
}

// Plays a deal at a level; returns the piles left.
int playOut(const GameInfo& g, std::uint64_t seed, int level, const std::vector<int>* opts = nullptr) {
    Setup s = testSetup(g, 1, seed, level);
    if (opts) s.options = *opts;
    auto m = createMatch(s);
    tabletop::Rng rng(seed);
    for (int guard = 0; !m->over() && guard < 200; ++guard) {
        auto h = m->hiddenCopy(0, rng);
        CHECK(m->apply(h->aiAction(0, level, rng)));
    }
    CHECK(m->over());
    return piles(*m);
}

void accordionTests() {
    const GameInfo& g = accordionInfo();
    // The deal: all 52 cards face up in a row.
    auto m = createMatch(testSetup(g, 1, 3));
    CHECK(piles(*m) == 52);

    // A row: 5S 9H 2S 6S 5H 7D
    pat(*m).testLayout({{C(kSpades, 5)}, {C(kHearts, 9)}, {C(kSpades, 2)}, {C(kSpades, 6)}, {C(kHearts, 5)},
                        {C(kDiamonds, 7)}});
    CHECK(!m->isLegal(mv(2, 3)));                  // nothing three to the left of the third pile
    CHECK(m->isLegal(mv(3, 1)));                   // 6S on 2S: same suit
    CHECK(m->isLegal(mv(3, 3)));                   // 6S on 5S, three to the left
    CHECK(!m->isLegal(mv(4, 1)));                  // 5H on 6S: no match
    CHECK(!m->isLegal(mv(4, 2)));                  // only one or three places
    CHECK(!m->isLegal(mv(5, 1)) && !m->isLegal(mv(5, 3))); // 7D matches nothing
    CHECK(!m->isLegal(mv(1, 1)));                  // 9H on 5S: no match
    CHECK(!m->isLegal({kDeal, 0, {}}));            // no stock when all are dealt
    // Three to the left of the 5H is the 9H: same suit.
    CHECK(m->isLegal(mv(4, 3)));
    // Moving closes the gap: 6S onto 5S; the row is now 6S 9H 2S 5H 7D.
    CHECK(m->apply(mv(3, 3)));
    CHECK(piles(*m) == 5 && topOf(*m, 0) == C(kSpades, 6) && countOf(*m, 0) == 2);
    CHECK(topOf(*m, 3) == C(kHearts, 5));
    // A whole pile moves as one: the 5S under the 3S goes along.
    pat(*m).testLayout({{C(kClubs, 3)}, {C(kSpades, 5), C(kSpades, 3)}});
    CHECK(m->isLegal(mv(1, 1)));                   // 3S on 3C: same rank
    CHECK(m->apply(mv(1, 1)));
    // One pile left: the game is won.
    CHECK(m->over() && pat(*m).won() && piles(*m) == 1 && countOf(*m, 0) == 3);
    CHECK(m->resultText() == "You won! All 52 cards are in one pile.");

    // The game ends by itself when nothing can move.
    auto e = createMatch(testSetup(g, 1, 4));
    pat(*e).testLayout({{C(kClubs, 3)}, {C(kHearts, 9)}, {C(kClubs, 4)}});
    CHECK(!e->apply(mv(2, 1)));                    // 4C on 9H: no
    CHECK(!e->apply(mv(2, 2)));                    // two places: never
    pat(*e).testLayout({{C(kClubs, 3)}, {C(kHearts, 9)}, {C(kHearts, 4)}, {C(kDiamonds, 8)}});
    CHECK(e->apply(mv(2, 1)));                     // 4H on 9H; then 8D matches nothing
    CHECK(e->over() && !pat(*e).won());
    CHECK(e->resultText() == "Game over: 3 piles left. Five or fewer is a good result.");

    // Clicks: pick a pile, then where it goes; clicking it again sends it to
    // its only place; piles that can't move are greyed.
    auto c = createMatch(testSetup(g, 1, 5));
    pat(*c).testLayout({{C(kSpades, 5)}, {C(kHearts, 9)}, {C(kSpades, 2)}, {C(kSpades, 6)}, {C(kHearts, 5)},
                        {C(kDiamonds, 7)}});
    {
        const Scene sc = c->scene(0, {});
        CHECK(sc.zones[5].cards[0].dim && !sc.zones[3].cards[0].dim);
    }
    std::vector<Pick> sel;
    PickResult r = c->pick(0, sel, {Pick::CardPick, 5, 0, -1});
    CHECK(!r.act && sel.empty());                  // 7D can't move
    r = c->pick(0, sel, {Pick::CardPick, 3, 0, -1});
    CHECK(!r.act && sel.size() == 1);
    {
        const Scene sc = c->scene(0, sel);
        CHECK(sc.zones[3].cards[0].sel && !sc.zones[0].cards[0].dim && !sc.zones[2].cards[0].dim);
        CHECK(sc.zones[1].cards[0].dim);
    }
    r = c->pick(0, sel, {Pick::CardPick, 3, 0, -1}); // two places: clicking again does nothing
    CHECK(!r.act && sel.empty());
    r = c->pick(0, sel, {Pick::CardPick, 3, 0, -1});
    r = c->pick(0, sel, {Pick::CardPick, 0, 0, -1});
    CHECK(r.act && r.action == mv(3, 3));
    r = c->pick(0, sel, {Pick::CardPick, 4, 0, -1});
    r = c->pick(0, sel, {Pick::CardPick, 4, 0, -1}); // 5H: only on the 9H
    CHECK(r.act && r.action == mv(4, 3));
    // The tutorial help names the moves.
    CHECK(c->tutorialHelp(0).find("The 6 of Spades can go on the 2 of Spades next to it (same suit).") == 0);

    // One at a time: a card may be dealt only when no pile can move.
    {
        Setup st = testSetup(g, 1, 6);
        st.options = {1};
        auto o = createMatch(st);
        CHECK(piles(*o) == 1);
        CHECK(o->isLegal({kDeal, 0, {}}));
        CHECK(o->apply({kDeal, 0, {}}));
        CHECK(piles(*o) == 2);
        pat(*o).testLayout({{C(kClubs, 3)}, {C(kClubs, 9)}, {C(kDiamonds, 4), C(kHearts, 8)}});
        CHECK(!o->isLegal({kDeal, 0, {}}));        // 9C can go on 3C first
        CHECK(o->apply(mv(1, 1)));
        CHECK(o->isLegal({kDeal, 0, {}}));
        std::vector<Pick> s2;
        const PickResult d = o->pick(0, s2, {Pick::ZonePick, kStockZone, -1, -1});
        CHECK(d.act && d.action.type == kDeal);
        CHECK(o->apply(d.action));
        CHECK(topOf(*o, 1) == C(kHearts, 8));
        // The stock is hidden from the computer: its copy shuffles it.
        pat(*o).testLayout({{C(kClubs, 3)}, makeDeck()});
        tabletop::Rng rng(1);
        auto h = o->hiddenCopy(0, rng);
        CHECK(h->scene(0, {}).zones.back().cards.size() == 52);
    }

    // The tutorial's deal offers several moves at once (Give up is one more).
    CHECK(createMatch(testSetup(g, 1, g.tutorialSeed))->legalActions(0).size() >= 5);

    // The computer players finish every deal, and the levels are in order.
    const int n = std::getenv("PATIENCE_STATS") ? 200 : 3;
    int total[4] = {0, 0, 0, 0}, wins[4] = {0, 0, 0, 0};
    for (int level = 1; level <= 3; ++level)
        for (int k = 0; k < n; ++k) {
            const int left = playOut(g, 7000 + static_cast<std::uint64_t>(k), level);
            total[level] += left;
            wins[level] += left == 1;
        }
    if (std::getenv("PATIENCE_STATS"))
        for (int level = 1; level <= 3; ++level)
            std::printf("  Accordion level %d: %.1f piles left on average, %d of %d won\n", level,
                        double(total[level]) / n, wins[level], n);
    CHECK(total[1] >= total[2] && total[2] >= total[3]);
}

} // namespace

REGISTER_GAME_TEST("Accordion", accordionTests);
