// Clock rule checks (docs/rules/clock.md). The game has no choices, so the
// checks play whole deals and follow every card through the scene.
#include "families/patience/patience.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;

namespace {

constexpr int kCentre = 12;

struct Seen {
    int up[13] = {}, down[13] = {};
    int raisedPile = -1;
    Card glow = kNoCard;
    int glowPile = -1;
};

Seen look(const Match& m) {
    Seen s;
    for (const Zone& z : m.scene(0, {}).zones) {
        if (z.id < 0 || z.id > 12) continue;
        for (const SceneCard& c : z.cards) {
            if (c.up) ++s.up[z.id];
            else ++s.down[z.id];
            if (c.sel) s.raisedPile = z.id;
            if (c.glow) s.glow = c.card, s.glowPile = z.id;
        }
    }
    return s;
}

int homeOf(Card c) { return rankOf(c) == kKing ? kCentre : lowRank(c) - 1; }

void clockTests() {
    const GameInfo& g = clockInfo();
    int wins = 0;
    for (std::uint64_t seed = 1; seed <= 60; ++seed) {
        auto m = createMatch(testSetup(g, 1, seed));
        // The deal: thirteen piles of four, face down; play starts in the middle.
        Seen s = look(*m);
        for (int p = 0; p < 13; ++p) CHECK(s.down[p] == 4 && s.up[p] == 0);
        CHECK(s.raisedPile == kCentre);
        CHECK(m->legalActions(0).size() == 1);      // only Turn: no Give up in Clock
        CHECK(!m->isLegal({patience::kGiveUp, 0, {}}));
        int turns = 0, kings = 0;
        while (!m->over() && turns < 60) {
            const int from = s.raisedPile;
            // Clicking the raised card turns it, as does the Turn button.
            std::vector<Pick> sel;
            const PickResult r = turns % 2 ? m->pick(0, sel, {Pick::ButtonPick, -1, -1, 1})
                                           : m->pick(0, sel, {Pick::CardPick, from, 0, -1});
            CHECK(r.act);
            CHECK(m->apply(r.action));
            ++turns;
            const Seen t = look(*m);
            // The turned card is face up under the pile of its own hour.
            CHECK(t.glow != kNoCard && t.glowPile == homeOf(t.glow));
            CHECK(t.down[from] == s.down[from] - 1);
            CHECK(t.up[t.glowPile] == s.up[t.glowPile] + 1);
            if (rankOf(t.glow) == kKing) ++kings;
            // The next card comes from that pile.
            if (!m->over()) CHECK(t.raisedPile == t.glowPile);
            s = t;
        }
        // The game ends exactly when the fourth King comes out.
        CHECK(m->over() && kings == 4);
        int down = 0;
        for (int p = 0; p < 13; ++p) down += s.down[p];
        CHECK(turns == 52 - down);
        const bool won = dynamic_cast<const patience::Patience&>(*m).won();
        CHECK(won == (down == 0));
        CHECK(m->resultText() == (won ? "You won! Every card is face up."
                                      : "The fourth King came up with " + std::to_string(down) +
                                            (down == 1 ? " card" : " cards") + " still face down."));
        wins += won;
    }
    // About one deal in thirteen comes out.
    CHECK(wins >= 1 && wins <= 15);
    // The tutorial's deal is a winning one.
    auto t = createMatch(testSetup(g, 1, g.tutorialSeed));
    while (!t->over()) CHECK(t->apply({1, 0, {}}));
    CHECK(dynamic_cast<const patience::Patience&>(*t).won());
}

} // namespace

REGISTER_GAME_TEST("Clock", clockTests);
