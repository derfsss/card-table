// Knockout Whist rule checks (docs/rules/knockoutwhist.md), worked out by hand.
#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kTrump = 0, kPlay = 1, kKnock = 2 };
enum { kOptDog = 0, kOptTrumps = 1 };

bool sidebarHas(const Scene& sc, const std::string& line) {
    for (const std::string& l : sc.sidebar)
        if (l == line) return true;
    return false;
}

std::string plate(const Match& m, int viewer, int seat) {
    for (const SeatTag& t : m.scene(viewer, {}).tags)
        if (t.seat == seat) return t.line2;
    return "?";
}

// Plays the first legal action until the hand (or game) ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Three players in hand 5 (three cards each), dealer seat 2, clubs trumps.
// Seat 0 holds the top spades and wins all three tricks: seats 1 and 2
// take none.
classic::Rig sweep() {
    classic::Rig r;
    r.dealer = 2;
    r.handNo = 5;
    r.turnUp = makeCard(kClubs, 2);
    r.hands = {{makeCard(kSpades, kAce), makeCard(kSpades, kKing), makeCard(kSpades, kQueen)},
               {makeCard(kSpades, 2), makeCard(kSpades, 3), makeCard(kSpades, 4)},
               {makeCard(kSpades, 5), makeCard(kSpades, 6), makeCard(kSpades, 7)}};
    return r;
}

void knockoutWhistTests() {
    const GameInfo& g = knockoutWhistInfo();

    // Hand 1: seven cards each and a card turned up for trumps.
    {
        auto m = createMatch(testSetup(g, 4, 3));
        const Scene sc = m->scene(0, {});
        bool turned = false;
        for (const Zone& z : sc.zones) {
            if (z.id == kZoneHand) CHECK(z.cards.size() == 7);
            if (z.id == 1) turned = !z.cards.empty() && z.cards[0].up;
        }
        CHECK(turned);
        CHECK(sidebarHas(sc, "Hand 1 of 7: 7 cards"));
        CHECK(m->waitingOn().size() == 1);
        CHECK(m->legalActions(m->waitingOn()[0]).size() == 7);
    }

    // No tricks without the dog's life: knocked out; one player left wins.
    {
        Setup s = testSetup(g, 3, 5);
        s.options[kOptDog] = 1;
        auto m = classic::rigKnockoutWhist(s, sweep());
        CHECK(m->waitingOn() == std::vector<int>{0});
        playOut(*m);
        CHECK(m->over());
        CHECK(m->waitingOn().empty());
        CHECK(m->standings()[0] == 0);
        CHECK(m->resultText() == "A wins: the last player left in.");
        CHECK(plate(*m, 0, 1) == "Knocked out");
    }

    // With the dog's life, both get one; seat 0 (most tricks) chooses trumps.
    {
        auto m = classic::rigKnockoutWhist(testSetup(g, 3, 5), sweep());
        playOut(*m);
        CHECK(!m->over());
        CHECK(classic::knockoutWhistState(*m) == (std::vector<int>{0, 0, 0, 1, 1, 1}));
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->legalActions(0).size() == 4);
        CHECK(m->scene(0, {}).prompt == "You took the most tricks: choose trumps for this hand.");
        CHECK(m->apply({kTrump, 0, {kHearts}}));
        CHECK(sidebarHas(m->scene(0, {}), "Trumps: Hearts"));
        CHECK(sidebarHas(m->scene(0, {}), "Dog's life: B, C"));
        CHECK(plate(*m, 0, 1) == "Dog's life, 0 tricks");
        // Hand 6: seat 0 has two cards, the dogs one each. Seat 0 dealt, so
        // seat 1 leads: it may knock, passing the lead on.
        CHECK(m->scene(1, {}).zones.back().cards.size() == 1);
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->isLegal({kKnock, 1, {}}));
        CHECK(!m->isLegal({kKnock, 0, {}}));
        CHECK(m->apply({kKnock, 1, {}}));
        CHECK(m->waitingOn() == std::vector<int>{2});
        CHECK(m->apply({kKnock, 2, {}}));
        CHECK(m->waitingOn() == std::vector<int>{0}); // seat 0 leads
        CHECK(m->apply(m->legalActions(0)[0]));
        // The knockers still play (or knock) to this trick, after the leader.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->apply({kKnock, 1, {}}));
        CHECK(m->apply({kKnock, 2, {}}));
        // Seat 0 won the first trick alone; on the last trick the dogs must play.
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->apply(m->legalActions(0)[0]));
        CHECK(!m->isLegal({kKnock, 1, {}}));
        CHECK(m->legalActions(1).size() == 1);
    }

    // The last hand: the single trick's winner wins the game.
    {
        classic::Rig r;
        r.dealer = 2;
        r.handNo = 7;
        r.turnUp = makeCard(kHearts, 2);
        r.hands = {{makeCard(kSpades, 9)}, {makeCard(kClubs, 3)}, {makeCard(kSpades, kAce)}};
        auto m = classic::rigKnockoutWhist(testSetup(g, 3, 6), r);
        playOut(*m);
        CHECK(m->over());
        CHECK(m->standings()[0] == 2);
        CHECK(m->winners() == std::vector<int>{2});
        CHECK(m->resultText() == "C wins: took the last trick.");
        const auto rl = m->resultLines();
        CHECK(rl.size() == 3 && rl[0].who == "C" && rl[0].score == "winner, 1 trick" && rl[1].score == "out in hand 7, 0 tricks" &&
              rl[2].place == 2);
    }

    // A seat already out is never waited on and gets no cards.
    {
        classic::Rig r = sweep();
        r.out = {false, false, true};
        r.hands[2].clear();
        r.hands[1] = {makeCard(kHearts, 2), makeCard(kHearts, 3), makeCard(kSpades, 2)};
        auto m = classic::rigKnockoutWhist(testSetup(g, 3, 5), r);
        for (int guard = 0; guard < 100 && !m->over(); ++guard) {
            const auto w = m->waitingOn();
            CHECK(w.size() == 1 && w[0] != 2);
            CHECK(m->apply(m->legalActions(w[0])[0]));
        }
        CHECK(plate(*m, 0, 2) == "Knocked out");
    }

    // Trumps turned up every hand as an option: no choosing.
    {
        Setup s = testSetup(g, 3, 5);
        s.options[kOptTrumps] = 1;
        auto m = classic::rigKnockoutWhist(s, sweep());
        playOut(*m);
        CHECK(m->waitingOn() == std::vector<int>{1}); // seat 1 leads hand 6 at once
    }

    if (const int n = duelGames("knockoutwhist")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {2, 3, 2, 3}, {1, 3, 1, 3}})
            printDuel("knockoutwhist", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Knockout Whist", knockoutWhistTests);
