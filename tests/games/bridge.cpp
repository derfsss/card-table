// Contract Bridge rule checks (docs/rules/bridge.md), worked out by hand.
#include <algorithm>

#include "cards/table.hpp"
#include "families/partners/partners.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kCall = 0, kPlay = 1 };
enum { kOptScoring, kOptLength, kOptHonours };
constexpr int kNT = 4, kZoneDummy = 1;

std::vector<Card> suitCards(int suit) {
    std::vector<Card> v;
    for (int r = 2; r <= kAce; ++r) v.push_back(makeCard(suit, r));
    return v;
}

Action bid(int seat, int level, int strain) { return {kCall, seat, {level, strain}}; }
Action pass(int seat) { return {kCall, seat, {0, 0}}; }

// Plays the first legal card until the deal ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 200 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Seat 0 deals and calls first. Seat 0 holds every spade, 1 hearts, 2 diamonds, 3 clubs.
tricks::Rig oneSuitEach(std::vector<int> scores = {}) {
    tricks::Rig r;
    r.dealer = 0;
    r.hands = {suitCards(kSpades), suitCards(kHearts), suitCards(kDiamonds), suitCards(kClubs)};
    r.scores = scores;
    return r;
}

bool hasZone(const Scene& sc, int id) {
    for (const Zone& z : sc.zones)
        if (z.id == id) return true;
    return false;
}

void bridgeTests() {
    const GameInfo& g = bridgeInfo();
    const Setup s = testSetup(g, 4, 51);

    // Contract scoring.
    {
        int b = 0;
        using partners::bridgeContractScore;
        CHECK(bridgeContractScore(4, kHearts, 0, false, 10, &b) == 120 && b == 120);
        CHECK(bridgeContractScore(3, kNT, 0, false, 9, &b) == 100 && b == 100);
        CHECK(bridgeContractScore(3, kNT, 0, false, 10, &b) == 130 && b == 100);
        CHECK(bridgeContractScore(2, kSpades, 1, false, 8, &b) == 170 && b == 120);
        CHECK(bridgeContractScore(2, kSpades, 1, false, 9, &b) == 270);
        CHECK(bridgeContractScore(2, kSpades, 1, true, 9, &b) == 370);
        CHECK(bridgeContractScore(1, kNT, 2, true, 7, &b) == 260 && b == 160);
        CHECK(bridgeContractScore(2, kClubs, 0, false, 8, &b) == 40);
        CHECK(bridgeContractScore(6, kSpades, 0, true, 12, &b) == 930);
        CHECK(bridgeContractScore(7, kNT, 0, false, 13, &b) == 1220);
        CHECK(bridgeContractScore(4, kHearts, 0, false, 8, &b) == -100 && b == 0);
        CHECK(bridgeContractScore(4, kHearts, 0, true, 8, &b) == -200);
        CHECK(bridgeContractScore(4, kHearts, 1, false, 7, &b) == -500);
        CHECK(bridgeContractScore(4, kHearts, 1, false, 6, &b) == -800);
        CHECK(bridgeContractScore(4, kHearts, 1, true, 8, &b) == -500);
        CHECK(bridgeContractScore(4, kHearts, 2, false, 9, &b) == -200);
    }

    // The auction: the dealer calls first; bids must rise; double only the
    // other side's bid; redouble only a double of your own side's.
    {
        auto m = partners::rigBridge(s, oneSuitEach());
        CHECK(m->waitingOn()[0] == 0);
        CHECK(!m->isLegal({kCall, 0, {0, 1}})); // nothing to double
        CHECK(m->apply(bid(0, 1, kSpades)));
        CHECK(!m->isLegal(bid(1, 1, kHearts)));
        CHECK(m->isLegal(bid(1, 1, kNT)));
        CHECK(!m->isLegal({kCall, 1, {0, 2}}));
        CHECK(m->apply({kCall, 1, {0, 1}})); // double
        CHECK(!m->isLegal({kCall, 2, {0, 1}}));
        CHECK(m->apply({kCall, 2, {0, 2}})); // redouble
        CHECK(m->apply(bid(3, 2, kClubs)));
        CHECK(m->apply(bid(0, 2, kSpades)));
        CHECK(m->apply(pass(1)));
        CHECK(m->apply(bid(2, 4, kSpades)));
        CHECK(m->apply(pass(3)));
        CHECK(m->apply(pass(0)));
        CHECK(m->apply(pass(1)));
        // Seat 0 named spades first, so seat 0 declares; seat 1 leads.
        CHECK(m->waitingOn()[0] == 1);
        CHECK(!hasZone(m->scene(1, {}), kZoneDummy)); // the dummy is still hidden
        CHECK(m->apply({kPlay, 1, {makeCard(kHearts, 2)}}));
        // Now the dummy (seat 2) is face up, and the declarer plays its cards.
        CHECK(hasZone(m->scene(1, {}), kZoneDummy) && hasZone(m->scene(-1, {}), kZoneDummy));
        CHECK(m->waitingOn()[0] == 0);
        CHECK(!m->isLegal({kPlay, 2, {makeCard(kDiamonds, 2)}}));
        CHECK(m->isLegal({kPlay, 0, {makeCard(kDiamonds, 2)}}));
        CHECK(!m->isLegal({kPlay, 0, {makeCard(kSpades, 2)}})); // that card is in the declarer's own hand
        std::vector<Pick> sel;
        const PickResult r = m->pick(0, sel, {Pick::CardPick, kZoneDummy, 0, -1});
        CHECK(r.act && r.action.seat == 0 && m->isLegal(r.action));
        CHECK(!m->tutorialHelp(0).empty());
    }
    // Four passes: a new deal by the next dealer.
    {
        auto m = partners::rigBridge(s, oneSuitEach());
        for (int k = 0; k < 4; ++k) CHECK(m->apply(pass(k)));
        CHECK(m->waitingOn()[0] == 1);
    }

    // A game and the rubber. Side A already has a game (so is vulnerable).
    // 4 Spades with all 13 tricks: 120 below, 90 for overtricks, 150 for
    // honours, and the second game wins the rubber 2-0: 700.
    {
        auto m = partners::rigBridge(s, oneSuitEach({0, 0, 0, 0, 1, 0}));
        CHECK(m->apply(bid(0, 4, kSpades)));
        for (int k = 1; k < 4; ++k) CHECK(m->apply(pass(k)));
        playOut(*m);
        CHECK(m->over());
        CHECK(partners::bridgeScores(*m) == (std::vector<int>{120, 0, 940, 0, 0, 0}));
        CHECK(m->resultText() == "A and C win 1060 to 0!");
        CHECK(m->winners() == (std::vector<int>{0, 2}));
        // Over: the info box stays on the last rubber, with totals only,
        // and no seat is active. The result box gives the sides.
        const Scene sc = m->scene(0, {});
        CHECK(!sc.sidebar.empty() && sc.sidebar[0] == "Rubber 1 of 1: finished");
        for (const std::string& l : sc.sidebar) CHECK(l.find("games") == std::string::npos);
        for (const SeatTag& t : sc.tags) CHECK(!t.active);
        const auto lines = m->resultLines();
        CHECK(lines.size() == 2 && lines[0].who == "A and C" && lines[0].score == "1060 points" && lines[1].place == 2);
    }
    // The auction in the info box, by seat from the dealer.
    {
        auto m = partners::rigBridge(s, oneSuitEach());
        CHECK(m->apply(bid(0, 1, kSpades)));
        CHECK(m->apply({kCall, 1, {0, 1}})); // double
        CHECK(m->apply(pass(2)));
        CHECK(m->apply(pass(3)));
        CHECK(m->apply(bid(0, 2, kSpades)));
        const auto sb = m->scene(0, {}).sidebar;
        auto has = [&](const std::string& l) { return std::find(sb.begin(), sb.end(), l) != sb.end(); };
        CHECK(has("   A: 1S, 2S"));
        CHECK(has("   B: Double"));
        CHECK(has("   D: Pass"));
    }
    // The first game of a rubber; honours not counted.
    {
        Setup o = s;
        o.options[kOptHonours] = 1;
        auto m = partners::rigBridge(o, oneSuitEach());
        CHECK(m->apply(bid(0, 4, kSpades)));
        for (int k = 1; k < 4; ++k) CHECK(m->apply(pass(k)));
        playOut(*m);
        CHECK(!m->over());
        CHECK(partners::bridgeScores(*m) == (std::vector<int>{120, 0, 90, 0, 1, 0}));
    }
    // Chicago: deal one, nobody vulnerable: 120 + 90 + 300 for the game + 150 honours.
    {
        Setup o = s;
        o.options[kOptScoring] = 1;
        auto m = partners::rigBridge(o, oneSuitEach());
        CHECK(m->apply(bid(0, 4, kSpades)));
        for (int k = 1; k < 4; ++k) CHECK(m->apply(pass(k)));
        playOut(*m);
        CHECK(partners::bridgeScores(*m) == (std::vector<int>{120, 0, 540, 0, 0, 0}));
    }
    // Down doubled: seat 1 bids 7 Spades and seat 2 doubles. Seat 0 holds every
    // spade and wins every trick: 13 down, not vulnerable, doubled:
    // 100 + 200 + 200 + 10 x 300 = 3500, and seat 0's spade honours 150.
    {
        auto m = partners::rigBridge(s, oneSuitEach());
        CHECK(m->apply(pass(0)));
        CHECK(m->apply(bid(1, 7, kSpades)));
        CHECK(m->apply({kCall, 2, {0, 1}}));
        for (int k = 3; k < 6; ++k) CHECK(m->apply(pass(k % 4)));
        CHECK(m->waitingOn()[0] == 2); // seat 1 declares; seat 2 leads
        playOut(*m);
        CHECK(partners::bridgeScores(*m) == (std::vector<int>{0, 0, 3650, 0, 0, 0}));
    }

    // Clicking a bid: Level + then Spades gives 2 Spades.
    {
        auto m = partners::rigBridge(s, oneSuitEach());
        std::vector<Pick> sel;
        PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 5});
        CHECK(!r.act);
        r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 10 + kSpades});
        CHECK(r.act && r.action == bid(0, 2, kSpades));
        // About 1200 pixels: the bidding buttons fit in one row.
        const Scene sc = m->scene(0, {});
        CHECK(sc.buttons.size() <= 9);
    }

    if (const int n = duelGames("bridge")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {2, 3, 2, 3}}) printDuel("bridge", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Bridge", bridgeTests);
