// Hearts rule checks, driven through the public interface.
#include "cards/table.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;

namespace {

// Plays computer moves until the game is waiting for a play (not a pass).
void playUntilPlaying(Match& m, tabletop::Rng& rng) {
    for (int guard = 0; guard < 50; ++guard) {
        const auto w = m.waitingOn();
        if (w.size() == 1) return; // playing
        for (int s : w) {
            auto h = m.hiddenCopy(s, rng);
            m.apply(h->aiAction(s, 2, rng));
        }
    }
}

void heartsTests() {
    const GameInfo& g = heartsInfo();
    tabletop::Rng rng(5);

    // Four players: everyone passes first, all at once.
    auto m = createMatch(testSetup(g, 4, 11));
    CHECK(m->waitingOn().size() == 4);
    // A pass must be three different cards from the hand.
    const auto legal = m->legalActions(0);
    CHECK(legal.size() == 286); // 13 choose 3
    Action bad = legal[0];
    bad.args[1] = bad.args[0];
    CHECK(!m->isLegal(bad));
    CHECK(m->apply(legal[0]));
    CHECK(m->waitingOn().size() == 3);
    CHECK(!m->isLegal(legal[1])); // already passed
    playUntilPlaying(*m, rng);
    // The first lead must be the 2 of Clubs.
    const int leader = m->waitingOn()[0];
    const auto plays = m->legalActions(leader);
    CHECK(plays.size() == 1 && plays[0].args[0] == makeCard(kClubs, 2));

    // Five players: the 2 of Clubs is out, the 3 leads; 10 cards each.
    auto five = createMatch(testSetup(g, 5, 12));
    playUntilPlaying(*five, rng);
    const auto p5 = five->legalActions(five->waitingOn()[0]);
    CHECK(p5.size() == 1 && p5[0].args[0] == makeCard(kClubs, 3));

    // With "No passing", play starts at once.
    Setup s = testSetup(g, 4, 13);
    s.options[4] = 2;
    auto np = createMatch(s);
    CHECK(np->waitingOn().size() == 1);

    // Scenes: the viewer's hand is face up, everyone else's face down.
    const Scene sc = m->scene(leader, {});
    bool sawHand = false;
    for (const Zone& z : sc.zones) {
        if (z.id == kZoneHand) {
            sawHand = true;
            for (const SceneCard& c : z.cards) CHECK(c.up && c.card != kNoCard);
        }
        if (z.id >= kZoneOpponent && z.id < kZoneOpponent + 100)
            for (const SceneCard& c : z.cards) CHECK(!c.up && c.card == kNoCard);
    }
    CHECK(sawHand);

    // Clicking the 2 of Clubs in the leader's hand plays it.
    std::vector<Pick> sel;
    const Zone* hand = nullptr;
    for (const Zone& z : sc.zones)
        if (z.id == kZoneHand) hand = &z;
    int idx = -1;
    for (int i = 0; hand && i < static_cast<int>(hand->cards.size()); ++i)
        if (hand->cards[static_cast<size_t>(i)].card == makeCard(kClubs, 2)) idx = i;
    CHECK(idx >= 0);
    const PickResult r = m->pick(leader, sel, {Pick::CardPick, kZoneHand, idx, -1});
    CHECK(r.act && r.action.args[0] == makeCard(kClubs, 2));
}

} // namespace

REGISTER_GAME_TEST("Hearts", heartsTests);
