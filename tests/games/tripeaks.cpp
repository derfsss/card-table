// TriPeaks rule checks (docs/rules/tripeaks.md), on layouts set up by hand.
#include <cstdlib>

#include "families/patience/spread.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using patience::kPlay;
using patience::kTurnStock;

namespace {

constexpr int kBottom = 18;

Card C(int suit, int rank) { return makeCard(suit, rank == 1 ? kAce : rank); }
patience::Chain& chain(Match& m) { return dynamic_cast<patience::Chain&>(m); }
Action play(int slot) { return {kPlay, 0, {slot}}; }

void lay(Match& m, const std::vector<std::pair<int, Card>>& cards, std::vector<Card> waste, std::vector<Card> stock) {
    std::vector<std::vector<Card>> p(28);
    for (const auto& [slot, c] : cards) p[static_cast<size_t>(slot)] = {c};
    p.push_back(std::move(waste));
    p.push_back(std::move(stock));
    chain(m).testLayout(p);
}

std::string sidebarScore(const Match& m) {
    for (const std::string& s : m.scene(0, {}).sidebar)
        if (s.rfind("Score: ", 0) == 0) return s;
    return "";
}

int playOut(const GameInfo& g, std::uint64_t seed, int level) {
    auto m = createMatch(testSetup(g, 1, seed, level));
    tabletop::Rng rng(seed);
    for (int guard = 0; !m->over() && guard < 2000; ++guard) {
        auto h = m->hiddenCopy(0, rng);
        CHECK(m->apply(h->aiAction(0, level, rng)));
    }
    CHECK(m->over());
    return patience::cardsLeft(chain(*m).slots());
}

void tripeaksTests() {
    const GameInfo& g = triPeaksInfo();
    // The deal: 28 cards in three peaks, only the bottom ten face up; one on the waste, 23 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    auto& ch = chain(*m);
    CHECK(ch.slots().size() == 28 && ch.stockLeft() == 23 && ch.wasteTop() != kNoCard);
    for (int i = 0; i < 28; ++i) CHECK(ch.slots()[static_cast<size_t>(i)].up == (i >= kBottom));
    // Face-down cards never reach the scene, nor the computer's copy in their places.
    for (const Zone& z : m->scene(0, {}).zones)
        if (z.id < kBottom) CHECK(z.cards[0].card == kNoCard);

    // Peak 0 cut down: its top (0) over 3 and 4; 3 over 9 and 10; 4 over 10 and 11; bottom 18..21.
    lay(*m,
        {{0, C(kSpades, 1)}, {3, C(kHearts, 13)}, {4, C(kClubs, 4)}, {9, C(kDiamonds, 9)}, {10, C(kDiamonds, 6)},
         {11, C(kClubs, 3)}, {kBottom + 0, C(kSpades, 10)}, {kBottom + 1, C(kHearts, 8)}, {kBottom + 2, C(kClubs, 5)},
         {kBottom + 3, C(kDiamonds, 2)}},
        {C(kHearts, 7)}, {C(kClubs, 12), C(kSpades, 2)});
    CHECK(!ch.slots()[10].up);                     // still covered by two bottom cards
    CHECK(m->isLegal(play(kBottom + 1)));          // 8 on 7
    CHECK(!m->isLegal(play(kBottom + 0)));         // 10 on 7: no
    CHECK(!m->isLegal(play(10)));                  // covered
    CHECK(m->apply(play(kBottom + 1)));            // 8H; scores 1 (run of 1)
    CHECK(!ch.slots()[9].up && !ch.slots()[10].up); // each is still overlapped by one card
    CHECK(sidebarScore(*m) == "Score: 1");
    CHECK(!m->isLegal(play(kBottom + 0)));         // 10 on 8: no
    // Turning the stock breaks the run and costs 5.
    CHECK(m->apply({kTurnStock, 0, {}}));          // the 2S
    CHECK(sidebarScore(*m) == "Score: -4");
    CHECK(m->isLegal(play(kBottom + 3)) == false); // 2 on 2: no
    CHECK(m->apply({kTurnStock, 0, {}}));          // the QC; the stock is empty
    // Nothing fits the Queen, and the stock is gone: the game is over.
    CHECK(m->over() && !chain(*m).won());
    CHECK(m->resultText() == "You lost: 9 cards left on the peaks. Score: -9.");

    // Wrapping round the corner (the default): K on Q, A on K, 2 on A. Each card in a run
    // scores one more than the last; a peak cleared scores 15.
    auto w = createMatch(testSetup(g, 1, 4));
    auto& wc = chain(*w);
    lay(*w, {{0, C(kSpades, 2)}, {3, C(kHearts, 13)}, {4, C(kClubs, 1)}, {kBottom, C(kHearts, 12)}},
        {C(kDiamonds, 11)}, {C(kClubs, 5)});
    // 3 and 4 have nothing left over them, so they are face up; the peak top is not.
    CHECK(wc.slots()[3].up && wc.slots()[4].up && !wc.slots()[0].up);
    CHECK(!w->isLegal(play(4)));                   // Ace on Jack: no
    CHECK(w->apply(play(kBottom)));                // Q on J: 1
    CHECK(w->apply(play(3)));                      // K on Q: 2
    CHECK(w->isLegal(play(4)));                    // Ace on King, round the corner
    CHECK(w->tutorialHelp(0).find("The Ace of Clubs can go on the King of Hearts (Kings and Aces join).") == 0);
    CHECK(w->apply(play(4)));                      // 3
    CHECK(wc.slots()[0].up);                       // the peak top turns up
    CHECK(sidebarScore(*w) == "Score: 6, run of 3");
    std::vector<Pick> sel;
    const PickResult r = w->pick(0, sel, {Pick::CardPick, 0, 0, -1});
    CHECK(r.act && r.action == play(0));
    CHECK(w->apply(r.action));                     // 4, and 15 for the peak
    CHECK(w->over() && wc.won());
    CHECK(w->resultText() == "You won! All three peaks are cleared. Score: 25.");

    // No wrapping, no scoring.
    {
        Setup st = testSetup(g, 1, 5);
        st.options = {1, 1};
        auto n = createMatch(st);
        lay(*n, {{kBottom, C(kHearts, 1)}, {kBottom + 1, C(kHearts, 12)}}, {C(kSpades, 13)}, {C(kClubs, 5)});
        CHECK(!n->isLegal(play(kBottom)) && n->isLegal(play(kBottom + 1)));
        CHECK(sidebarScore(*n).empty());
        CHECK(n->apply(play(kBottom + 1)));
        CHECK(n->apply({kTurnStock, 0, {}}));
        CHECK(n->over() && n->resultText() == "You lost: 1 card left on the peaks.");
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
            for (std::uint64_t s = 1; s <= 40; ++s) std::printf("  TriPeaks seed %d: %d\n", int(s), firstPlays(s));
        CHECK(firstPlays(g.tutorialSeed) >= 4);
    }

    // The computer players: Beginner, Normal and Expert, worst to best.
    const bool stats = std::getenv("PATIENCE_STATS") != nullptr;
    const int games = stats ? 300 : 20;
    int total[4] = {0, 0, 0, 0}, wins[4] = {0, 0, 0, 0};
    for (int level = 1; level <= 3; ++level)
        for (int k = 0; k < games; ++k) {
            const int left = playOut(g, 9000 + static_cast<std::uint64_t>(k), level);
            total[level] += left;
            wins[level] += left == 0;
        }
    if (stats)
        for (int level = 1; level <= 3; ++level)
            std::printf("  TriPeaks level %d: %.1f cards left on average, %d of %d cleared\n", level,
                        double(total[level]) / games, wins[level], games);
    CHECK(total[1] > total[2] && total[2] >= total[3]);
}

} // namespace

REGISTER_GAME_TEST("TriPeaks", tripeaksTests);
