// Pinochle rule checks (docs/rules/pinochle.md), worked out by hand.
#include <algorithm>

#include "cards/table.hpp"
#include "families/partners/partners.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kBid = 0, kTrump = 1, kGive = 2, kThrowIn = 3, kPlay = 4 };
enum { kOptTarget, kOptMinBid, kOptPass, kOptHigher, kOptRunExtra, kOptAllPass };

Card C(int s, int r) { return makeCard(s, r); }

// Both copies of the six ranks of one suit: twelve cards.
std::vector<Card> wholeSuit(int s) {
    std::vector<Card> v;
    for (int k = 0; k < 2; ++k)
        for (int r : {9, 10, kJack, kQueen, kKing, kAce}) v.push_back(C(s, r));
    return v;
}

// Plays the first legal card until the hand ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 200 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        bool done = false;
        for (const Action& a : m.legalActions(w))
            if (a.type == kPlay) {
                CHECK(m.apply(a));
                done = true;
                break;
            }
        if (!done) {
            CHECK(false);
            return;
        }
    }
}

// Dealer 3: seat 0 bids first, then 1, 2, 3.
tricks::Rig suitEach(int a = 0, int b = 0) {
    tricks::Rig r;
    r.dealer = 3;
    r.hands = {wholeSuit(kSpades), wholeSuit(kHearts), wholeSuit(kDiamonds), wholeSuit(kClubs)};
    r.scores = {a, b};
    return r;
}

void pinochleTests() {
    const GameInfo& g = pinochleInfo();
    Setup s = testSetup(g, 4, 41);
    Setup noPass = s;
    noPass.options[kOptPass] = 2;

    // Meld.
    {
        const int H = kHearts;
        const std::vector<Card> run = {C(H, kAce), C(H, 10), C(H, kKing), C(H, kQueen), C(H, kJack)};
        CHECK(partners::pinochleMeld(run, H) == 150);
        CHECK(partners::pinochleMeld(run, kSpades) == 20); // only a marriage outside trumps
        auto withK = run;
        withK.push_back(C(H, kKing));
        CHECK(partners::pinochleMeld(withK, H) == 190);
        CHECK(partners::pinochleMeld(withK, H, false) == 150);
        auto withKQ = withK;
        withKQ.push_back(C(H, kQueen));
        CHECK(partners::pinochleMeld(withKQ, H) == 230);
        CHECK(partners::pinochleMeld(withKQ, H, false) == 190);
        auto dbl = withKQ;
        for (int r : {kAce, 10, kJack, 9}) dbl.push_back(C(H, r));
        CHECK(partners::pinochleMeld(dbl, H) == 1510); // double run and the dix
        CHECK(partners::pinochleMeld({C(0, kAce), C(1, kAce), C(2, kAce), C(3, kAce)}, kHearts) == 100);
        CHECK(partners::pinochleMeld({C(0, kKing), C(1, kKing), C(2, kKing), C(3, kKing)}, kHearts) == 80);
        // A pinochle, with the Queen of Spades also in a marriage: 40 + 20.
        CHECK(partners::pinochleMeld({C(kSpades, kQueen), C(kDiamonds, kJack), C(kSpades, kKing)}, kClubs) == 60);
        CHECK(partners::pinochleMeld({C(kSpades, kQueen), C(kDiamonds, kJack), C(kSpades, kQueen), C(kDiamonds, kJack)},
                                     kClubs) == 300);
        CHECK(partners::pinochleMeld({C(kClubs, 9), C(kClubs, 9)}, kClubs) == 20);
        // Every Jack twice: 400; the Jacks of trumps aren't anything else.
        std::vector<Card> jacks;
        for (int k = 0; k < 2; ++k)
            for (int su = 0; su < 4; ++su) jacks.push_back(C(su, kJack));
        CHECK(partners::pinochleMeld(jacks, kClubs) == 400);
    }

    // Bidding: 250 and up in tens; passing is final; the last player in is stuck.
    {
        auto m = partners::rigPinochle(s, suitEach());
        CHECK(m->waitingOn()[0] == 0);
        CHECK(!m->isLegal({kBid, 0, {240}}));
        CHECK(!m->isLegal({kBid, 0, {255}}));
        CHECK(m->isLegal({kBid, 0, {250}}));
        CHECK(m->apply({kBid, 0, {0}}));
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->apply({kBid, 2, {0}}));
        CHECK(!m->isLegal({kBid, 3, {0}})); // the dealer must bid
        CHECK(m->apply({kBid, 3, {250}}));
        CHECK(m->waitingOn()[0] == 3); // names trumps
        Setup redeal = s;
        redeal.options[kOptAllPass] = 1;
        auto m2 = partners::rigPinochle(redeal, suitEach());
        for (int k = 0; k < 4; ++k) CHECK(m2->apply({kBid, k, {0}}));
        CHECK(m2->waitingOn()[0] == 1); // a new deal by seat 0
    }
    // An auction: once you pass you are out; bids must rise.
    {
        auto m = partners::rigPinochle(s, suitEach());
        CHECK(m->apply({kBid, 0, {250}}));
        CHECK(!m->isLegal({kBid, 1, {250}}));
        CHECK(m->apply({kBid, 1, {300}}));
        CHECK(m->apply({kBid, 2, {0}}));
        CHECK(m->apply({kBid, 3, {0}}));
        CHECK(m->waitingOn()[0] == 0); // seat 2 is skipped from now on
        CHECK(m->apply({kBid, 0, {310}}));
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->waitingOn()[0] == 0); // seat 0 won: names trumps
        CHECK(m->isLegal({kTrump, 0, {kSpades}}));
    }

    // Passing four cards each way, duplicates allowed.
    {
        auto m = partners::rigPinochle(s, suitEach());
        CHECK(m->apply({kBid, 0, {250}}));
        for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
        CHECK(m->apply({kTrump, 0, {kSpades}}));
        CHECK(m->waitingOn()[0] == 2);
        const Card d9 = C(kDiamonds, 9), dA = C(kDiamonds, kAce);
        CHECK(!m->isLegal({kGive, 2, {d9, d9, dA}}));              // three cards
        CHECK(!m->isLegal({kGive, 2, {d9, d9, dA, C(kClubs, 9)}})); // not its card
        CHECK(!m->isLegal({kGive, 2, {d9, d9, d9, dA}}));          // only two 9s
        CHECK(m->apply({kGive, 2, {d9, d9, dA, dA}}));
        CHECK(m->waitingOn()[0] == 0);
        CHECK(m->apply({kGive, 0, {d9, d9, C(kSpades, 9), C(kSpades, 9)}}));
        CHECK(m->waitingOn()[0] == 0); // meld, then the declarer leads
        CHECK(m->isLegal({kThrowIn, 0, {}}));
    }

    // Following: beat the winning card, trump when void, beat a trump.
    {
        tricks::Rig r;
        r.dealer = 3;
        r.hands = {{C(kClubs, 10), C(kSpades, 9)},
                   {C(kClubs, kKing), C(kClubs, kAce), C(kDiamonds, 9)},
                   {C(kHearts, 9), C(kSpades, kAce), C(kSpades, kKing)},
                   {C(kHearts, kJack), C(kHearts, kQueen), C(kDiamonds, kAce)}};
        for (int higher = 0; higher < 2; ++higher) {
            Setup o = noPass;
            o.options[kOptHigher] = higher;
            auto m = partners::rigPinochle(o, r);
            CHECK(m->apply({kBid, 0, {250}}));
            for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
            CHECK(m->apply({kTrump, 0, {kHearts}}));
            CHECK(m->apply({kPlay, 0, {C(kClubs, 10)}}));
            CHECK(m->isLegal({kPlay, 1, {C(kClubs, kKing)}}) == (higher == 1)); // the King doesn't beat the 10
            CHECK(!m->isLegal({kPlay, 1, {C(kDiamonds, 9)}}));
            CHECK(m->apply({kPlay, 1, {C(kClubs, kAce)}}));
            CHECK(m->legalActions(2).size() == 1); // must trump: the 9 of Hearts
            CHECK(m->apply({kPlay, 2, {C(kHearts, 9)}}));
            CHECK(!m->isLegal({kPlay, 3, {C(kDiamonds, kAce)}})); // must trump
            CHECK(m->isLegal({kPlay, 3, {C(kHearts, kJack)}}));
            CHECK(m->apply({kPlay, 3, {C(kHearts, kQueen)}}));
            CHECK(m->waitingOn()[0] == 3); // the trump won
        }
    }

    // Scoring: seat 0 holds every spade and names spades. Meld: seat 0 a double
    // run and two dix (1520), every other seat two marriages (40). Seat 0
    // takes every trick: 240 in counters and 10 for the last. Side A:
    // 1560 + 250 = 1810. Side B took no points, so loses its meld.
    {
        auto m = partners::rigPinochle(noPass, suitEach());
        CHECK(m->apply({kBid, 0, {250}}));
        for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
        CHECK(m->apply({kTrump, 0, {kSpades}}));
        playOut(*m);
        CHECK(partners::pinochleScores(*m) == (std::vector<int>{1810, 0}));
        CHECK(m->over());
        CHECK(m->standings()[0] % 2 == 0);
        CHECK(m->resultText() == "A and C win 1810 to 0!");
        const auto lines = m->resultLines();
        CHECK(lines.size() == 2 && lines[0].who == "A and C" && lines[0].score == "1810 points");
        CHECK(lines.size() == 2 && lines[1].who == "B and D" && lines[1].score == "0 points" && lines[1].place == 2);
        // The end-of-hand box shows each seat's meld as cards.
        CHECK(m->pauseRows().size() == 4 && m->pauseRows()[0].text == "meld 1520" && m->pauseRows()[0].lit.size() == 12);
    }
    // The info box: the score so far, and this hand's meld and tricks apart.
    {
        auto m = partners::rigPinochle(noPass, suitEach());
        CHECK(m->apply({kBid, 0, {250}}));
        for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
        CHECK(m->apply({kTrump, 0, {kSpades}}));
        const auto sb = m->scene(0, {}).sidebar;
        CHECK(std::find(sb.begin(), sb.end(), "   0 points; this hand: meld 1560, tricks 0") != sb.end());
    }
    // A bid that fails after play, and defenders saving their meld: seat 0 bids
    // 250 and names hearts, but seat 1 holds every heart and takes every trick.
    // A: meld 40 + 40, no tricks: -250. B: meld 1520 + 40 and 250 in tricks.
    {
        auto m = partners::rigPinochle(noPass, suitEach());
        CHECK(m->apply({kBid, 0, {250}}));
        for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
        CHECK(m->apply({kTrump, 0, {kHearts}}));
        playOut(*m);
        CHECK(partners::pinochleScores(*m) == (std::vector<int>{-250, 1810}));
        CHECK(m->over() && m->winners() == (std::vector<int>{1, 3}));
    }
    // Not on the board: a bid more than 250 above the side's meld is lost at
    // once, and the other side scores its meld.
    {
        auto m = partners::rigPinochle(noPass, suitEach());
        CHECK(m->apply({kBid, 0, {2000}}));
        for (int k = 1; k < 4; ++k) CHECK(m->apply({kBid, k, {0}}));
        CHECK(m->apply({kTrump, 0, {kSpades}}));
        CHECK(partners::pinochleScores(*m) == (std::vector<int>{-2000, 80}));
        CHECK(m->waitingOn()[0] == 1); // the next deal
    }
    // Throwing in: the bid is lost and the other side scores its meld.
    {
        auto m = partners::rigPinochle(noPass, suitEach(100, 200));
        CHECK(m->apply({kBid, 0, {0}}));
        CHECK(m->apply({kBid, 1, {300}}));
        CHECK(m->apply({kBid, 2, {0}}));
        CHECK(m->apply({kBid, 3, {0}}));
        CHECK(m->apply({kTrump, 1, {kClubs}})); // seat 1: two marriages; seat 3: a double run, two dix
        CHECK(!m->isLegal({kThrowIn, 0, {}}));
        CHECK(m->apply({kThrowIn, 1, {}}));
        // A melds 40 + 40 = 80; B loses 300.
        CHECK(partners::pinochleScores(*m) == (std::vector<int>{180, -100}));
    }

    // Clicking: + then Bid gives a bid of 260; a card gives a play.
    {
        auto m = partners::rigPinochle(s, suitEach());
        std::vector<Pick> sel;
        PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 3}); // +10
        CHECK(!r.act);
        r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 5}); // Bid
        CHECK(r.act && r.action == (Action{kBid, 0, {260}}));
        CHECK(!m->tutorialHelp(0).empty());
    }

    if (const int n = duelGames("pinochle")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {2, 3, 2, 3}}) printDuel("pinochle", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Pinochle", pinochleTests);
