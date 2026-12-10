// Pyramid rule checks (docs/rules/pyramid.md), on layouts set up by hand.
#include <cstdlib>

#include "families/patience/spread.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;

namespace {

constexpr int kPair = 1, kKing = 2, kTurn = 3;
constexpr int kStockZone = 100, kDraw = 101, kWaste = 102;

Card C(int suit, int rank) { return makeCard(suit, rank == 1 ? kAce : rank); }
patience::Patience& pat(Match& m) { return dynamic_cast<patience::Patience&>(m); }
Action pair(int a, int b) { return {kPair, 0, {a, b}}; }

// A layout: pyramid places (others empty), the waste, the stock (tops last) and the turned card.
void lay(Match& m, const std::vector<std::pair<int, Card>>& cards, std::vector<Card> waste, std::vector<Card> stock,
         Card draw = kNoCard) {
    std::vector<std::vector<Card>> p(28);
    for (const auto& [slot, c] : cards) p[static_cast<size_t>(slot)] = {c};
    p.push_back(std::move(waste));
    p.push_back(std::move(stock));
    p.push_back(draw == kNoCard ? std::vector<Card>{} : std::vector<Card>{draw});
    pat(m).testLayout(p);
}

const Zone* zone(const Scene& sc, int id) {
    for (const Zone& z : sc.zones)
        if (z.id == id) return &z;
    return nullptr;
}
Card topOf(const Match& m, int id) {
    const Scene sc = m.scene(0, {});
    const Zone* z = zone(sc, id);
    return z && !z->cards.empty() ? z->cards.back().card : kNoCard;
}
int pyramidLeft(const Match& m) {
    int n = 0;
    for (const Zone& z : m.scene(-1, {}).zones) n += z.id < 28;
    return n;
}

int playOut(const GameInfo& g, std::uint64_t seed, int level) {
    auto m = createMatch(testSetup(g, 1, seed, level));
    tabletop::Rng rng(seed);
    for (int guard = 0; !m->over() && guard < 2000; ++guard) {
        auto h = m->hiddenCopy(0, rng);
        CHECK(m->apply(h->aiAction(0, level, rng)));
    }
    CHECK(m->over());
    return pyramidLeft(*m);
}

void pyramidTests() {
    const GameInfo& g = pyramidInfo();
    // The deal: 28 cards in seven rows, all face up; 24 in the stock.
    auto m = createMatch(testSetup(g, 1, 3));
    CHECK(pyramidLeft(*m) == 28);
    {
        const Scene sc = m->scene(0, {});
        const Zone* st = zone(sc, kStockZone);
        CHECK(st && st->cards.size() == 24 && !st->cards[0].up && st->cards[0].card == kNoCard);
        for (const Zone& z : sc.zones)
            if (z.id < 28) CHECK(z.cards[0].up && (z.id >= 21 || z.cards[0].dim)); // covered cards are greyed
    }

    // Bottom row: 6H 7C KD QS at places 21-24; above them AH (15, over 21 and 22) and 5C (16, over 22 and 23).
    lay(*m, {{21, C(kHearts, 6)}, {22, C(kClubs, 7)}, {23, C(kDiamonds, 13)}, {24, C(kSpades, 12)}, {15, C(kHearts, 1)},
             {16, C(kClubs, 5)}},
        {C(kClubs, 9), C(kDiamonds, 4)}, {C(kSpades, 3), C(kClubs, 8)}, C(kSpades, 9));
    CHECK(m->isLegal(pair(21, 22)));               // 6 + 7
    CHECK(!m->isLegal(pair(22, 21)));              // listed low place first
    CHECK(!m->isLegal(pair(21, 24)));              // 6 + 12
    CHECK(!m->isLegal(pair(15, 24)));              // the Ace is covered
    CHECK(m->isLegal({kKing, 0, {23}}));           // a King on its own
    CHECK(!m->isLegal({kKing, 0, {24}}));
    CHECK(m->isLegal(pair(kDraw, kWaste)));        // the turned 9 and the waste's 4
    CHECK(m->apply(pair(21, 22)));
    CHECK(m->isLegal(pair(15, 24)));               // Ace + Queen, now the Ace is free
    CHECK(m->apply({kKing, 0, {23}}));
    CHECK(m->apply(pair(kDraw, kWaste)));
    CHECK(topOf(*m, kDraw) == kNoCard && topOf(*m, kWaste) == C(kClubs, 9));
    // Turning: the next card is turned; the last one would go on the waste.
    CHECK(m->apply({kTurn, 0, {}}));
    CHECK(topOf(*m, kDraw) == C(kClubs, 8));
    CHECK(m->isLegal(pair(16, kDraw)));            // 5 + 8
    // Clicks: a card, then its partner; a King goes at one click.
    std::vector<Pick> sel;
    PickResult r = m->pick(0, sel, {Pick::CardPick, 24, 0, -1});
    CHECK(!r.act && sel.size() == 1);
    {
        const Scene sc = m->scene(0, sel);
        CHECK(zone(sc, 24)->cards[0].sel && !zone(sc, 15)->cards[0].dim && zone(sc, 16)->cards[0].dim);
    }
    r = m->pick(0, sel, {Pick::CardPick, 15, 0, -1});
    CHECK(r.act && r.action == pair(15, 24));
    CHECK(m->apply(r.action));
    CHECK(m->tutorialHelp(0).find("The 5 of Clubs and the 8 of Clubs make 13.") == 0);
    CHECK(m->apply(pair(16, kDraw)));
    // The pyramid is clear, but the stock and waste are not: play goes on.
    CHECK(!m->over() && pyramidLeft(*m) == 0);
    CHECK(m->apply({kTurn, 0, {}}));               // the 3S; 3 + 9 isn't 13, and there is one pass only
    CHECK(m->over() && !pat(*m).won());
    CHECK(m->resultText() == "Game over: the pyramid is cleared, but 2 cards are left in the stock and waste.");

    // Every card paired off wins.
    auto w = createMatch(testSetup(g, 1, 4));
    lay(*w, {{27, C(kHearts, 6)}}, {}, {}, C(kClubs, 7));
    sel.clear();
    r = w->pick(0, sel, {Pick::CardPick, kDraw, 0, -1});
    r = w->pick(0, sel, {Pick::CardPick, 27, 0, -1});
    CHECK(r.act && r.action == pair(27, kDraw));
    CHECK(w->apply(r.action));
    CHECK(w->over() && pat(*w).won() && w->resultText() == "You won! Every card is paired off.");
    // A King is taken at one click.
    auto k = createMatch(testSetup(g, 1, 5));
    lay(*k, {{27, C(kHearts, 13)}, {26, C(kHearts, 2)}}, {}, {C(kClubs, 5)});
    sel.clear();
    r = k->pick(0, sel, {Pick::CardPick, 27, 0, -1});
    CHECK(r.act && r.action == Action({kKing, 0, {27}}));
    r = k->pick(0, sel, {Pick::ZonePick, kStockZone, -1, -1});
    CHECK(r.act && r.action.type == kTurn);

    // Options: three passes; the turned card straight on the waste; clearing the pyramid wins.
    {
        Setup st = testSetup(g, 1, 6);
        st.options = {1, 1, 1};
        auto o = createMatch(st);
        lay(*o, {{27, C(kHearts, 8)}, {26, C(kHearts, 2)}}, {}, {C(kClubs, 4), C(kClubs, 5)});
        CHECK(o->apply({kTurn, 0, {}}));
        CHECK(topOf(*o, kWaste) == C(kClubs, 5) && zone(o->scene(0, {}), kDraw) == nullptr);
        CHECK(o->isLegal(pair(27, kWaste)));       // 8 + 5
        CHECK(o->apply({kTurn, 0, {}}));           // the 4C covers the 5C
        CHECK(!o->isLegal(pair(27, kWaste)));
        CHECK(o->apply({kTurn, 0, {}}));           // the waste turned over: a second pass
        CHECK(topOf(*o, kWaste) == kNoCard);
        CHECK(o->apply({kTurn, 0, {}}));
        CHECK(topOf(*o, kWaste) == C(kClubs, 5));  // the same order as before
        CHECK(o->apply(pair(27, kWaste)));
        CHECK(!o->over());
        CHECK(o->apply({kTurn, 0, {}}));           // the 4C
        CHECK(o->isLegal({kTurn, 0, {}}));         // a third pass is still to come
        lay(*o, {{27, C(kHearts, 8)}}, {C(kClubs, 5)}, {C(kClubs, 4)});
        CHECK(o->apply(pair(27, kWaste)));         // the pyramid is clear: a win in the relaxed game
        CHECK(o->over() && pat(*o).won() && o->resultText() == "You won! The pyramid is cleared.");
    }

    // The tutorial's deal shows the main moves at once: pairs from the first move.
    {
        auto firstPlays = [&](std::uint64_t seed) {
            auto t = createMatch(testSetup(g, 1, seed, 1));
            tabletop::Rng rng(1);
            int plays = 0;
            for (int i = 0; i < 6 && !t->over(); ++i) {
                const Action a = t->hiddenCopy(0, rng)->aiAction(0, 2, rng);
                plays += a.type == kPair || a.type == kKing;
                if (i == 0 && !(a.type == kPair || a.type == kKing)) plays -= 10;
                CHECK(t->apply(a));
            }
            return plays;
        };
        if (std::getenv("PATIENCE_SEEDS"))
            for (std::uint64_t s = 1; s <= 40; ++s) std::printf("  Pyramid seed %d: %d\n", int(s), firstPlays(s));
        CHECK(firstPlays(g.tutorialSeed) >= 3);
    }

    // The computer players: Beginner, Normal and Expert, worst to best.
    const bool stats = std::getenv("PATIENCE_STATS") != nullptr;
    const int games = stats ? 300 : 20;
    int total[4] = {0, 0, 0, 0}, wins[4] = {0, 0, 0, 0};
    for (int level = 1; level <= 3; ++level)
        for (int i = 0; i < games; ++i) {
            const int left = playOut(g, 9000 + static_cast<std::uint64_t>(i), level);
            total[level] += left;
            wins[level] += left == 0;
        }
    if (stats)
        for (int level = 1; level <= 3; ++level)
            std::printf("  Pyramid level %d: %.1f cards left in the pyramid on average, %d of %d cleared it\n", level,
                        double(total[level]) / games, wins[level], games);
    CHECK(total[1] > total[2] && total[2] >= total[3]);
}

} // namespace

REGISTER_GAME_TEST("Pyramid", pyramidTests);
