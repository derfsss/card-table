// Golf rule checks (docs/rules/golf.md), on layouts set up by hand.
#include <cstdlib>

#include "families/patience/spread.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using patience::kPlay;
using patience::kTurnStock;

namespace {

constexpr int kRows = 5;

Card C(int suit, int rank) { return makeCard(suit, rank == 1 ? kAce : rank); }
patience::Chain& chain(Match& m) { return dynamic_cast<patience::Chain&>(m); }
Action play(int slot) { return {kPlay, 0, {slot}}; }
int at(int col, int row) { return col * kRows + row; }

// A layout: the given places (others empty), then the waste and the stock.
void lay(Match& m, const std::vector<std::pair<int, Card>>& cards, std::vector<Card> waste, std::vector<Card> stock) {
    std::vector<std::vector<Card>> p(35);
    for (const auto& [slot, c] : cards) p[static_cast<size_t>(slot)] = {c};
    p.push_back(std::move(waste));
    p.push_back(std::move(stock));
    chain(m).testLayout(p);
}

// Plays a deal at a level; returns the cards left on the table.
int playOut(const GameInfo& g, std::uint64_t seed, int level, const std::vector<int>* opts = nullptr) {
    Setup s = testSetup(g, 1, seed, level);
    if (opts) s.options = *opts;
    auto m = createMatch(s);
    tabletop::Rng rng(seed);
    for (int guard = 0; !m->over() && guard < 2000; ++guard) {
        auto h = m->hiddenCopy(0, rng);
        CHECK(m->apply(h->aiAction(0, level, rng)));
    }
    CHECK(m->over());
    return patience::cardsLeft(chain(*m).slots());
}

void golfTests() {
    const GameInfo& g = golfInfo();
    // The deal: seven columns of five face up, one card on the waste, 16 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& ch = chain(*m);
    CHECK(ch.slots().size() == 35 && ch.stockLeft() == 16 && ch.wasteTop() != kNoCard);
    for (const auto& sl : ch.slots()) CHECK(sl.up && !sl.gone);

    // Columns: 9C over the KS; 7D; 10S. Waste: 8H.
    lay(*m, {{at(0, 3), C(kSpades, 13)}, {at(0, 4), C(kClubs, 9)}, {at(1, 4), C(kDiamonds, 7)}, {at(2, 4), C(kSpades, 10)}},
        {C(kHearts, 8)}, {C(kClubs, 2), C(kDiamonds, 5)});
    CHECK(m->isLegal(play(at(0, 4))));             // 9 on 8, any suit
    CHECK(m->isLegal(play(at(1, 4))));             // 7 on 8
    CHECK(!m->isLegal(play(at(2, 4))));            // 10 on 8: no
    CHECK(!m->isLegal(play(at(0, 3))));            // the King is under the 9
    CHECK(!m->isLegal(play(at(3, 4))));            // an empty place
    CHECK(m->apply(play(at(0, 4))));
    CHECK(ch.wasteTop() == C(kClubs, 9));
    CHECK(m->isLegal(play(at(2, 4))));             // now 10 on 9
    CHECK(!m->isLegal(play(at(0, 3))));            // King on 9: no
    // Turning the stock puts its top card on the waste.
    CHECK(m->apply({kTurnStock, 0, {}}));
    CHECK(ch.wasteTop() == C(kDiamonds, 5) && ch.stockLeft() == 1);

    // Nothing goes on a King; no Ace on a King; no wrap.
    lay(*m, {{at(0, 4), C(kSpades, 12)}, {at(1, 4), C(kClubs, 1)}, {at(2, 4), C(kHearts, 13)}},
        {C(kHearts, 13)}, {C(kClubs, 2)});
    CHECK(!m->isLegal(play(at(0, 4))) && !m->isLegal(play(at(1, 4))));
    lay(*m, {{at(0, 4), C(kSpades, 13)}, {at(1, 4), C(kClubs, 2)}}, {C(kHearts, 1)}, {C(kClubs, 3)});
    CHECK(!m->isLegal(play(at(0, 4))) && m->isLegal(play(at(1, 4))));
    CHECK(m->tutorialHelp(0).find("The 2 of Clubs can go on the Ace of Hearts (one higher).") == 0);
    // The options: a Queen on a King; turning the corner.
    {
        Setup st = testSetup(g, 1, 4);
        st.options = {1, 0, 0};
        auto q = createMatch(st);
        lay(*q, {{at(0, 4), C(kSpades, 12)}, {at(1, 4), C(kClubs, 1)}}, {C(kHearts, 13)}, {C(kClubs, 2)});
        CHECK(q->isLegal(play(at(0, 4))) && !q->isLegal(play(at(1, 4))));
        st.options = {0, 1, 0};
        auto w = createMatch(st);
        lay(*w, {{at(0, 4), C(kSpades, 12)}, {at(1, 4), C(kClubs, 1)}}, {C(kHearts, 13)}, {C(kClubs, 2)});
        CHECK(w->isLegal(play(at(0, 4))) && w->isLegal(play(at(1, 4))));
    }

    // Clearing the table wins; cards left in the stock score below zero.
    lay(*m, {{at(3, 4), C(kClubs, 7)}}, {C(kClubs, 8)}, {C(kClubs, 2), C(kClubs, 3)});
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, at(3, 4), 0, -1}); // one click plays a card
    CHECK(r.act && r.action == play(at(3, 4)));
    CHECK(m->apply(r.action));
    CHECK(m->over() && chain(*m).won());
    CHECK(m->resultText() == "You won! Every card is off the table, with 2 cards left in the stock: a score of -2.");

    // The deal ends by itself when the stock is gone and nothing fits.
    auto e = createMatch(testSetup(g, 1, 5));
    lay(*e, {{at(0, 4), C(kClubs, 9)}, {at(1, 4), C(kHearts, 5)}}, {C(kDiamonds, 4)}, {});
    sel.clear();
    r = e->pick(0, sel, {Pick::CardPick, at(0, 4), 0, -1});
    CHECK(!r.act);                                 // 9 on 4: nothing happens
    CHECK(e->apply(play(at(1, 4))));
    CHECK(e->over() && !chain(*e).won());
    CHECK(e->resultText() == "You lost: 1 card left on the table: a score of 1.");
    // Clicking the stock turns a card.
    auto t = createMatch(testSetup(g, 1, 6));
    sel.clear();
    r = t->pick(0, sel, {Pick::CardPick, patience::kStockZone, 0, -1});
    CHECK(r.act && r.action.type == kTurnStock);

    // Nine holes: nine deals, a pause after each, the scores added up.
    {
        Setup st = testSetup(g, 1, 8, 3);
        st.options = {0, 0, 1};
        auto h = createMatch(st);
        h->keepTables(true);
        tabletop::Rng rng(2);
        // The first end-of-hole box: a heading and the scorecard; the table
        // behind it still shows the hole just played, and its waste is labelled.
        for (int guard = 0; h->pauseId() == 0 && guard < 500; ++guard) CHECK(h->apply(h->hiddenCopy(0, rng)->aiAction(0, 3, rng)));
        CHECK(h->pauseText().rfind("Hole 1 of 9 finished\n", 0) == 0 && h->pauseText().find("\nHole 1: ") != std::string::npos);
        CHECK(h->pauseTable() != nullptr);
        if (h->pauseTable()) {
            const Scene behind = h->pauseTable()->scene(0, {});
            CHECK(!behind.sidebar.empty() && behind.sidebar.back().rfind("Hole 1 of 9 finished, total ", 0) == 0);
            bool waste = false;
            for (const Zone& z : behind.zones) waste = waste || (z.id == patience::kWasteZone && z.label == "Waste");
            CHECK(waste);
        }
        for (int guard = 0; !h->over() && guard < 5000; ++guard) CHECK(h->apply(h->hiddenCopy(0, rng)->aiAction(0, 3, rng)));
        CHECK(h->over() && h->pauseId() == 9);
        CHECK(h->resultText().find("ine holes in ") != std::string::npos);
        CHECK(h->resultText().find("Holes: ") != std::string::npos);
    }

    // The tutorial's deal shows the main moves at once: plays from the first move.
    {
        auto firstPlays = [&](std::uint64_t seed) {
            auto t = createMatch(testSetup(g, 1, seed, 1));
            tabletop::Rng rng(1);
            int plays = 0;
            for (int i = 0; i < 6 && !t->over(); ++i) {
                const Action a = t->hiddenCopy(0, rng)->aiAction(0, 2, rng);
                plays += a.type == kPlay;
                if (i == 0 && !(a.type == kPlay)) plays -= 10;
                CHECK(t->apply(a));
            }
            return plays;
        };
        if (std::getenv("PATIENCE_SEEDS"))
            for (std::uint64_t s = 1; s <= 40; ++s) std::printf("  Golf seed %d: %d\n", int(s), firstPlays(s));
        CHECK(firstPlays(g.tutorialSeed) >= 4);
    }

    // The computer players: Beginner, Normal and Expert, worst to best.
    const bool stats = std::getenv("PATIENCE_STATS") != nullptr;
    const int n = stats ? 300 : 20;
    int total[4] = {0, 0, 0, 0}, wins[4] = {0, 0, 0, 0};
    for (int level = 1; level <= 3; ++level)
        for (int k = 0; k < n; ++k) {
            const int left = playOut(g, 9000 + static_cast<std::uint64_t>(k), level);
            total[level] += left;
            wins[level] += left == 0;
        }
    if (stats)
        for (int level = 1; level <= 3; ++level)
            std::printf("  Golf level %d: %.1f cards left on average, %d of %d cleared\n", level,
                        double(total[level]) / n, wins[level], n);
    CHECK(total[1] > total[2] && total[2] >= total[3]);
}

} // namespace

REGISTER_GAME_TEST("Golf", golfTests);
