// Black Maria rule checks (docs/rules/blackmaria.md), worked out by hand.
#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kPass = 0, kPlay = 1 };
enum { kOptScoring = 0, kOptPassing = 1, kOptLength = 2 };

// Plays the first legal card until the hand (or game) ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

int handSize(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) return static_cast<int>(z.cards.size());
    return -1;
}

// Three players, no passing, dealer seat 2 so seat 0 leads. The first legal
// card each time: seat 0 leads the Ace of Hearts; seats 1 and 2 have no
// hearts and throw the Queen and King of Spades: seat 0 takes 1 + 13 + 10.
// Then seat 0 leads the 2 of Clubs, seat 1 throws the Ace of Spades and
// seat 2 wins with the 3 of Clubs: 7 points.
classic::Rig twoTricks(std::vector<int> scores) {
    classic::Rig r;
    r.dealer = 2;
    r.hands = {{makeCard(kHearts, kAce), makeCard(kClubs, 2)},
               {makeCard(kSpades, kQueen), makeCard(kSpades, kAce)},
               {makeCard(kSpades, kKing), makeCard(kClubs, 3)}};
    r.scores = std::move(scores);
    return r;
}

std::vector<int> scoreTwoTricks(int scheme, std::vector<int> start, bool* over = nullptr) {
    Setup s = testSetup(blackMariaInfo(), 3, 7);
    s.options[kOptScoring] = scheme;
    s.options[kOptPassing] = 2;
    auto m = classic::rigBlackMaria(s, twoTricks(std::move(start)));
    CHECK(m->waitingOn() == std::vector<int>{0});
    playOut(*m);
    if (over) *over = m->over();
    return classic::blackMariaScores(*m);
}

void blackMariaTests() {
    const GameInfo& g = blackMariaInfo();

    // Cards each: 17 with three (the 2 of Clubs out), 13, 10, 8, 7.
    for (int n = 3; n <= 7; ++n) {
        auto m = createMatch(testSetup(g, n, 30 + static_cast<std::uint64_t>(n)));
        static const int size[] = {0, 0, 0, 17, 13, 10, 8, 7};
        for (int s = 0; s < n; ++s) CHECK(handSize(*m, s) == size[n]);
        CHECK(static_cast<int>(m->waitingOn().size()) == n); // everyone passes at once
    }

    // Passing: three different cards, to the right (seat 0 to seat 2).
    {
        auto m = createMatch(testSetup(g, 3, 11));
        const auto legal = m->legalActions(0);
        CHECK(legal.size() == 680); // 17 choose 3
        Action bad = legal[0];
        bad.args[1] = bad.args[0];
        CHECK(!m->isLegal(bad));
        const Action mine = legal[0];
        CHECK(m->apply(mine));
        CHECK(!m->isLegal(legal[1])); // already passed
        CHECK(m->apply(m->legalActions(1)[0]));
        CHECK(m->apply(m->legalActions(2)[0]));
        CHECK(m->waitingOn().size() == 1);
        // Seat 2 now holds what seat 0 passed: seat 2's own scene shows them.
        int found = 0;
        for (const Zone& z : m->scene(2, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards)
                    for (int x : mine.args) found += c.card == x;
        CHECK(found == 3);
    }
    // Passing left as an option: seat 0's cards go to seat 1.
    {
        Setup s = testSetup(g, 3, 11);
        s.options[kOptPassing] = 1;
        auto m = createMatch(s);
        const Action mine = m->legalActions(0)[0];
        CHECK(m->apply(mine));
        CHECK(m->apply(m->legalActions(1)[0]));
        CHECK(m->apply(m->legalActions(2)[0]));
        int found = 0;
        for (const Zone& z : m->scene(1, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards)
                    for (int x : mine.args) found += c.card == x;
        CHECK(found == 3);
    }

    // Hearts may be led at once, and the dealer's left leads.
    {
        classic::Rig r = twoTricks({});
        Setup s = testSetup(g, 3, 7);
        s.options[kOptPassing] = 2;
        auto m = classic::rigBlackMaria(s, r);
        CHECK(m->isLegal({kPlay, 0, {makeCard(kHearts, kAce)}}));
        CHECK(!m->isLegal({kPlay, 1, {makeCard(kSpades, kQueen)}})); // not seat 1's turn
        CHECK(m->apply({kPlay, 0, {makeCard(kClubs, 2)}}));
        // Seat 2 holds a club and must follow; seat 1 has none.
        CHECK(m->apply({kPlay, 1, {makeCard(kSpades, kQueen)}}));
        CHECK(!m->isLegal({kPlay, 2, {makeCard(kSpades, kKing)}}));
        CHECK(m->legalActions(2).size() == 1);
    }

    // Scoring, as traced above.
    CHECK(scoreTwoTricks(0, {}) == (std::vector<int>{24, 0, 7}));
    CHECK(scoreTwoTricks(1, {}) == (std::vector<int>{14, 0, 0}));
    CHECK(scoreTwoTricks(2, {}) == (std::vector<int>{40, 0, 0})); // spot hearts: Ace 15, Queen 25

    // Game end at 100: lowest wins; a tie for lowest plays another hand.
    {
        bool over = false;
        CHECK(scoreTwoTricks(0, {90, 0, 0}, &over) == (std::vector<int>{114, 0, 7}));
        CHECK(over);
        Setup s = testSetup(g, 3, 7);
        s.options[kOptPassing] = 2;
        auto m = classic::rigBlackMaria(s, twoTricks({90, 0, 0}));
        playOut(*m);
        CHECK(m->standings() == (std::vector<int>{1, 2, 0}));
        CHECK(m->resultText() == "B wins: A reached 100.");
        CHECK(m->resultLines().front().score == "0 points");
        CHECK(scoreTwoTricks(0, {90, 7, 0}, &over) == (std::vector<int>{114, 7, 7}));
        CHECK(!over);
    }
    // Spot hearts play to 500, not 100.
    {
        bool over = true;
        scoreTwoTricks(2, {90, 0, 0}, &over);
        CHECK(!over);
    }

    // Clicking: three cards then Pass cards; a card in play.
    {
        auto m = createMatch(testSetup(g, 3, 12));
        std::vector<Pick> sel;
        for (int i = 0; i < 3; ++i) CHECK(!m->pick(0, sel, {Pick::CardPick, kZoneHand, i, -1}).act);
        CHECK(sel.size() == 3);
        const PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 1});
        CHECK(r.act && r.action.type == kPass && m->isLegal(r.action));
        CHECK(!m->tutorialHelp(0).empty());
    }

    if (const int n = duelGames("blackmaria")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1}, {2, 3, 2}, {1, 3, 1}}) printDuel("blackmaria", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Black Maria", blackMariaTests);
