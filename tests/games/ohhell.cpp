// Oh Hell rule checks (docs/rules/ohhell.md), worked out by hand.
#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kBid = 0, kPlay = 1 };

bool sidebarHas(const Scene& sc, const std::string& line) {
    for (const std::string& l : sc.sidebar)
        if (l == line) return true;
    return false;
}

void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Three players, two cards each, clubs trumps (the 5 turned up), dealer
// seat 2. Seat 0 holds the Ace and King of Spades and wins both tricks
// whatever is played: seat 1 must follow with low spades, seat 2 has only
// hearts. Bids: seat 0 two, seat 1 zero, seat 2 (the dealer) may not bid
// zero (2 + 0 + 0 = 2 tricks), so bids 2 and wins none.
tricks::Rig twoCards() {
    tricks::Rig r;
    r.dealer = 2;
    r.hands = {{makeCard(kSpades, kAce), makeCard(kSpades, kKing)},
               {makeCard(kSpades, 2), makeCard(kSpades, 3)},
               {makeCard(kHearts, 2), makeCard(kHearts, 3)}};
    r.turnUp = makeCard(kClubs, 5);
    return r;
}

std::vector<int> scoreTwoCards(int scoring) {
    Setup s = testSetup(ohHellInfo(), 3, 41);
    s.options[3] = scoring;
    auto m = tricks::rigOhHell(s, twoCards());
    CHECK(m->waitingOn()[0] == 0);
    CHECK(m->apply({kBid, 0, {2}}));
    CHECK(m->apply({kBid, 1, {0}}));
    CHECK(sidebarHas(m->scene(0, {}), "Bids so far: 2 for 2 tricks"));
    CHECK(!m->isLegal({kBid, 2, {0}})); // the hook
    CHECK(m->legalActions(2).size() == 2); // 1 or 2
    CHECK(m->apply({kBid, 2, {2}}));
    CHECK(sidebarHas(m->scene(0, {}), "Bids: 4 for 2 tricks (2 over)"));
    for (const SeatTag& t : m->scene(0, {}).tags)
        CHECK(t.line2 == (t.seat == 1 ? "bid 0, won 0" : t.seat == 2 ? "bid 2, won 0  (dealer)" : "bid 2, won 0"));
    playOut(*m);
    // A miss says so in the end-of-hand box.
    CHECK(m->pauseText().find("bid 2, won 0 - missed") != std::string::npos);
    CHECK(m->pauseText().find("bid 2, won 2 - exact!") != std::string::npos);
    return tricks::ohHellScores(*m);
}

void ohHellTests() {
    const GameInfo& g = ohHellInfo();

    // Hand sizes: 10 cards with 3-5 players, 8 with six, 7 with seven, and
    // the turned-up card shows trumps. Down then up: 10..1..10 is 19 hands.
    for (int n = 3; n <= 7; ++n) {
        auto m = createMatch(testSetup(g, n, 40 + static_cast<std::uint64_t>(n)));
        const int size = n <= 5 ? 10 : n == 6 ? 8 : 7;
        const Scene sc = m->scene(0, {});
        for (const Zone& z : sc.zones)
            if (z.id == kZoneHand) CHECK(static_cast<int>(z.cards.size()) == size);
        CHECK(sidebarHas(sc, "Hand 1 of " + std::to_string(2 * size - 1) + ": " + std::to_string(size) + " cards"));
        // Bids 0..size (the first bidder is never restricted).
        CHECK(static_cast<int>(m->legalActions(m->waitingOn()[0]).size()) == size + 1);
    }
    // As many as possible with four players: 13 each, so no card is turned up
    // and there are no trumps.
    {
        Setup s = testSetup(g, 4, 50);
        s.options[1] = 2;
        auto m = createMatch(s);
        const Scene sc = m->scene(0, {});
        CHECK(sidebarHas(sc, "Trumps: none"));
        CHECK(sidebarHas(sc, "Hand 1 of 25: 13 cards"));
        // Up then down starts with one card.
        Setup u = testSetup(g, 4, 51);
        u.options[0] = 1;
        auto mu = createMatch(u);
        CHECK(sidebarHas(mu->scene(0, {}), "Hand 1 of 19: 1 card"));
    }
    // The hook off: the dealer may make the bids add up.
    {
        Setup s = testSetup(g, 3, 41);
        s.options[2] = 1;
        auto m = tricks::rigOhHell(s, twoCards());
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->isLegal({kBid, 2, {0}}));
    }
    // Scoring (seat 0 bid 2 won 2, seat 1 bid 0 won 0, seat 2 bid 2 won 0):
    // exact 10 + bid: 12, 10, 0; 1 a trick + 10: 12, 10, 0; square: 14, 10, -4.
    CHECK(scoreTwoCards(0) == (std::vector<int>{12, 10, 0}));
    CHECK(scoreTwoCards(1) == (std::vector<int>{12, 10, 0}));
    CHECK(scoreTwoCards(2) == (std::vector<int>{14, 10, -4}));

    // Following and trumping: seat 1 has no spades but a club (trumps).
    {
        tricks::Rig r = twoCards();
        r.hands[1] = {makeCard(kHearts, 9), makeCard(kClubs, 3)};
        Setup s = testSetup(g, 3, 42);
        auto m = tricks::rigOhHell(s, r);
        CHECK(m->apply({kBid, 0, {1}}));
        CHECK(m->apply({kBid, 1, {1}}));
        CHECK(m->apply({kBid, 2, {1}})); // 3 is not 2: allowed
        CHECK(m->apply({kPlay, 0, {makeCard(kSpades, kAce)}}));
        CHECK(m->legalActions(1).size() == 2); // may discard or trump
        CHECK(m->apply({kPlay, 1, {makeCard(kClubs, 3)}}));
        CHECK(m->apply({kPlay, 2, {makeCard(kHearts, 2)}}));
        CHECK(m->waitingOn()[0] == 1); // the 3 of trumps beat the Ace
        // Must trump on: seat 1 has to play the club.
        s.options[4] = 1;
        auto m2 = tricks::rigOhHell(s, r);
        CHECK(m2->apply({kBid, 0, {1}}));
        CHECK(m2->apply({kBid, 1, {1}}));
        CHECK(m2->apply({kBid, 2, {1}}));
        CHECK(m2->apply({kPlay, 0, {makeCard(kSpades, kAce)}}));
        CHECK(m2->legalActions(1).size() == 1 && !m2->isLegal({kPlay, 1, {makeCard(kHearts, 9)}}));
    }
    // A whole game ends after the last hand, highest score first.
    {
        Setup s = testSetup(g, 3, 43);
        s.options[0] = 2; // down only: 10 hands
        auto m = createMatch(s);
        tabletop::Rng rng(3);
        int hands = 0;
        int lastPause = m->pauseId();
        while (!m->over()) {
            const int w = m->waitingOn()[0];
            auto h = m->hiddenCopy(w, rng);
            CHECK(m->apply(h->aiAction(w, 2, rng)));
            if (m->pauseId() != lastPause) ++hands, lastPause = m->pauseId();
        }
        CHECK(hands == 10);
        const auto sc = tricks::ohHellScores(*m);
        const auto st = m->standings();
        CHECK(sc[static_cast<size_t>(st[0])] >= sc[static_cast<size_t>(st[1])] &&
              sc[static_cast<size_t>(st[1])] >= sc[static_cast<size_t>(st[2])]);
    }
    // Clicking: the bid buttons give bids; the dealer's forbidden bid is greyed out.
    {
        Setup s = testSetup(g, 3, 41);
        auto m = tricks::rigOhHell(s, twoCards());
        std::vector<Pick> sel;
        PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 102});
        CHECK(r.act && r.action == (Action{kBid, 0, {2}}));
        CHECK(m->apply(r.action));
        CHECK(m->apply({kBid, 1, {0}}));
        const Scene sc = m->scene(2, {});
        CHECK(sc.buttons.size() == 3 && !sc.buttons[0].enabled && sc.buttons[1].enabled);
        CHECK(!m->pick(2, sel, {Pick::ButtonPick, -1, -1, 100}).act);
        CHECK(!m->tutorialHelp(2).empty());
    }

    // Three players, as many cards as possible: 17 each, too many bids for a
    // row of buttons, so "-", "Bid N", "+".
    {
        Setup s = testSetup(g, 3, 44);
        s.options[1] = 2;
        auto m = createMatch(s);
        const int w = m->waitingOn()[0];
        std::vector<Pick> sel;
        CHECK(m->scene(w, sel).buttons.size() == 3);
        CHECK(static_cast<int>(m->legalActions(w).size()) == 18);
        CHECK(!m->pick(w, sel, {Pick::ButtonPick, -1, -1, 12}).act);
        CHECK(!m->pick(w, sel, {Pick::ButtonPick, -1, -1, 12}).act);
        CHECK(m->scene(w, sel).buttons[1].label == "Bid 2");
        const PickResult r = m->pick(w, sel, {Pick::ButtonPick, -1, -1, 11});
        CHECK(r.act && r.action == (Action{kBid, w, {2}}));
    }

    if (const int n = duelGames("ohhell")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {1, 3, 1, 3}, {2, 3, 2, 3}}) {
            const auto w = duel(g, lv, n);
            printDuel("ohhell", lv, w);
        }
    }
}

} // namespace

REGISTER_GAME_TEST("Oh Hell", ohHellTests);
