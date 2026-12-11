// Spades rule checks (docs/rules/spades.md), worked out by hand.
#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kBid = 0, kBlind = 1, kExchange = 2, kPlay = 3 };

std::vector<Card> suitCards(int suit) {
    std::vector<Card> v;
    for (int r = 2; r <= kAce; ++r) v.push_back(makeCard(suit, r));
    return v;
}

// Plays the first legal card until the hand ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Dealer 3, so seat 0 bids and leads first. Seat 0 holds all the clubs,
// seat 1 diamonds, seat 2 hearts, seat 3 spades. Seat 0 can't lead a spade
// (it has none); clubs are led, seat 3 trumps every trick and then leads
// spades nobody can follow: seat 3 wins all 13 tricks, whatever is played.
tricks::Rig oneSuitEach(int a, int b, int bagsA = 0, int bagsB = 0) {
    tricks::Rig r;
    r.dealer = 3;
    r.hands = {suitCards(kClubs), suitCards(kDiamonds), suitCards(kHearts), suitCards(kSpades)};
    r.scores = {a, b};
    r.bags = {bagsA, bagsB};
    return r;
}

void bidAll(Match& m, int b0, int b1, int b2, int b3) {
    const int bids[4] = {b0, b1, b2, b3};
    for (int s = 0; s < 4; ++s) {
        // Seats offered blind nil look at their cards first.
        if (m.isLegal({kBlind, s, {0}})) CHECK(m.apply({kBlind, s, {0}}));
        CHECK(m.apply({kBid, s, {bids[s]}}));
    }
}

void spadesTests() {
    const GameInfo& g = spadesInfo();
    const Setup s = testSetup(g, 4, 31);

    // Bidding: Nil and 1..13 are the bids; no passing, no 14.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        CHECK(m->waitingOn()[0] == 0);
        CHECK(m->legalActions(0).size() == 14);
        CHECK(!m->isLegal({kBid, 0, {14}}));
        // The sidebar names the sides, and shows a side's bid only once both
        // partners have bid.
        auto has = [](const Scene& sc, const std::string& l) {
            for (const std::string& x : sc.sidebar)
                if (x == l) return true;
            return false;
        };
        CHECK(m->apply({kBid, 0, {3}}));
        CHECK(has(m->scene(0, {}), "A and C:"));
        CHECK(has(m->scene(0, {}), "   still bidding"));
        CHECK(!has(m->scene(0, {}), "   bid 3, won 0"));
        CHECK(m->apply({kBid, 1, {2}}));
        CHECK(m->apply({kBid, 2, {1}}));
        CHECK(has(m->scene(0, {}), "   bid 4, won 0"));
        CHECK(!m->isLegal({kBid, 0, {-1}}));
        CHECK(!m->isLegal({kBid, 1, {3}})); // not seat 1's turn
        CHECK(!m->isLegal({kBlind, 0, {1}})); // scores level: no blind nil
        Setup noNil = s;
        noNil.options[1] = 1;
        auto m2 = tricks::rigSpades(noNil, oneSuitEach(0, 0));
        CHECK(m2->legalActions(0).size() == 13 && !m2->isLegal({kBid, 0, {0}}));
    }
    // Spades may not be led until broken: seat 3 holds only spades, so may lead them.
    // Clubs are led; seat 3 trumps (breaking spades).
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        bidAll(*m, 1, 1, 1, 10);
        CHECK(m->legalActions(0).size() == 13);
        CHECK(m->apply({kPlay, 0, {makeCard(kClubs, kAce)}}));
        CHECK(m->apply({kPlay, 1, {makeCard(kDiamonds, 2)}}));
        CHECK(m->apply({kPlay, 2, {makeCard(kHearts, 2)}}));
        CHECK(m->apply({kPlay, 3, {makeCard(kSpades, 2)}}));
        CHECK(m->waitingOn()[0] == 3); // the 2 of Spades beat the Ace of Clubs
    }
    // A mixed deal for the breaking rule: seat 0 holds spades and clubs.
    {
        tricks::Rig r;
        r.dealer = 3;
        auto cl = suitCards(kClubs), di = suitCards(kDiamonds), he = suitCards(kHearts), sp = suitCards(kSpades);
        r.hands.resize(4);
        for (int i = 0; i < 7; ++i) r.hands[0].push_back(cl[static_cast<size_t>(i)]);
        for (int i = 0; i < 6; ++i) r.hands[0].push_back(sp[static_cast<size_t>(i)]);
        for (int i = 7; i < 13; ++i) r.hands[1].push_back(cl[static_cast<size_t>(i)]);
        for (int i = 0; i < 7; ++i) r.hands[1].push_back(di[static_cast<size_t>(i)]);
        for (int i = 7; i < 13; ++i) r.hands[2].push_back(di[static_cast<size_t>(i)]);
        for (int i = 0; i < 7; ++i) r.hands[2].push_back(he[static_cast<size_t>(i)]);
        for (int i = 7; i < 13; ++i) r.hands[3].push_back(he[static_cast<size_t>(i)]);
        for (int i = 6; i < 13; ++i) r.hands[3].push_back(sp[static_cast<size_t>(i)]);
        auto m = tricks::rigSpades(s, r);
        bidAll(*m, 3, 3, 3, 3);
        CHECK(m->legalActions(0).size() == 7); // clubs only: spades not broken
        CHECK(!m->isLegal({kPlay, 0, {makeCard(kSpades, 2)}}));
        Setup any = s;
        any.options[4] = 1;
        auto m2 = tricks::rigSpades(any, r);
        bidAll(*m2, 3, 3, 3, 3);
        CHECK(m2->legalActions(0).size() == 13);
    }

    // Scoring. Seat 3 (side B) wins all 13 tricks.
    // B bids 1 + 10 = 11, wins 13: 110 + 2 bags = 112. A bids 2 + 1 = 3, wins 0: -30.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        bidAll(*m, 2, 1, 1, 10);
        playOut(*m);
        CHECK(tricks::spadesScores(*m) == (std::vector<int>{-30, 112, 0, 2}));
    }
    // Nil made and nil failed: seat 0 nil (made, +100), seat 2 bids 3 (set, -30): A +70.
    // Seat 1 nil fails? No: seat 1 wins nothing, nil made (+100); seat 3 bids 5, wins 13:
    // 50 + 8 bags = 58; B = 158, 8 bags.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        bidAll(*m, 0, 0, 3, 5);
        playOut(*m);
        CHECK(tricks::spadesScores(*m) == (std::vector<int>{70, 158, 0, 8}));
    }
    // Failed nil: seat 3 bids nil and wins 13 tricks: -100, and the 13 tricks are bags
    // (+13 points, 13 bags: -100 for ten, 3 left). Seat 1 bid 2 and won none: -20.
    // B: -100 + 13 - 100 - 20 = -207, 3 bags. A: seats 0 and 2 bid 1 each, won 0: -20.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        bidAll(*m, 1, 2, 1, 0);
        playOut(*m);
        CHECK(tricks::spadesScores(*m) == (std::vector<int>{-20, -207, 0, 3}));
    }
    // Bags carried over: B starts with 337 and 7 bags, bids 1 + 10, wins 13:
    // 112, bags 7 + 2 = 9: no penalty yet (449). With 8 bags to start: 10 bags, -100 (349, 0 bags).
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 337, 0, 7));
        bidAll(*m, 1, 1, 1, 10);
        playOut(*m);
        CHECK(tricks::spadesScores(*m)[1] == 449 && tricks::spadesScores(*m)[3] == 9);
        auto m2 = tricks::rigSpades(s, oneSuitEach(0, 337, 0, 8));
        bidAll(*m2, 1, 1, 1, 10);
        playOut(*m2);
        CHECK(tricks::spadesScores(*m2)[1] == 349 && tricks::spadesScores(*m2)[3] == 0);
        // Bag penalty off: 449, no penalty, whatever the bags.
        Setup off = s;
        off.options[3] = 1;
        auto m3 = tricks::rigSpades(off, oneSuitEach(0, 337, 0, 8));
        bidAll(*m3, 1, 1, 1, 10);
        playOut(*m3);
        CHECK(tricks::spadesScores(*m3)[1] == 449);
    }
    // Reaching 500 ends the game: B from 400, +112 = 512; A from 430 - 30 = 400.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(430, 400));
        bidAll(*m, 2, 1, 1, 10);
        playOut(*m);
        CHECK(m->over());
        CHECK(m->standings() == (std::vector<int>{1, 3, 0, 2}));
        CHECK(m->resultText() == "B and D win 512 to 400!");
        const auto rl = m->resultLines();
        CHECK(rl.size() == 2 && rl[0].who == "B and D" && rl[0].score == "512 points" && rl[1].who == "A and C" &&
              rl[1].score == "400 points" && rl[1].place == 2);
    }
    // Blind nil: side A is 100 behind, so seat 0 is offered it before seeing its cards.
    // Seat 0 bids blind nil, passes two cards to seat 2, which passes two back.
    // Seat 3 still wins all 13: blind nil made, +200 for side A (seat 2 bid 1: -10).
    {
        auto m = tricks::rigSpades(s, oneSuitEach(100, 200));
        CHECK(m->isLegal({kBlind, 0, {1}}));
        CHECK(!m->isLegal({kBid, 0, {3}})); // must decide on blind nil first
        // Before looking, seat 0's own cards are face down in its scene.
        for (const Zone& z : m->scene(0, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards) CHECK(!c.up && c.card == kNoCard);
        CHECK(m->apply({kBlind, 0, {1}}));
        CHECK(m->waitingOn()[0] == 1);
        CHECK(m->apply({kBid, 1, {1}}));
        CHECK(!m->isLegal({kBlind, 2, {1}})); // one blind nil per side
        CHECK(m->apply({kBlind, 2, {0}}));     // so seat 2 just looks
        CHECK(m->apply({kBid, 2, {1}}));
        CHECK(m->apply({kBid, 3, {10}}));
        CHECK(m->waitingOn()[0] == 0); // the swap: seat 0 passes first
        CHECK(!m->isLegal({kExchange, 0, {makeCard(kClubs, 2), makeCard(kClubs, 2)}}));
        CHECK(!m->isLegal({kExchange, 0, {makeCard(kClubs, 2), makeCard(kHearts, 2)}})); // not its card
        CHECK(m->apply({kExchange, 0, {makeCard(kClubs, kAce), makeCard(kClubs, kKing)}}));
        CHECK(m->waitingOn()[0] == 2);
        CHECK(m->apply({kExchange, 2, {makeCard(kHearts, 2), makeCard(kHearts, 3)}}));
        CHECK(m->waitingOn()[0] == 0); // play begins
        playOut(*m);
        // B: 11 bid, 13 won = 112 -> 312. A: 100 + 200 - 10 = 290.
        CHECK(tricks::spadesScores(*m)[0] == 290 && tricks::spadesScores(*m)[1] == 312);
    }

    // Clicking: a bid button gives the bid; a card gives the play.
    {
        auto m = tricks::rigSpades(s, oneSuitEach(0, 0));
        std::vector<Pick> sel;
        const Scene sc = m->scene(0, {});
        CHECK(sc.buttons.size() == 14);
        PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 104});
        CHECK(r.act && r.action == (Action{kBid, 0, {4}}));
        bidAll(*m, 1, 1, 1, 10);
        r = m->pick(0, sel, {Pick::CardPick, kZoneHand, 0, -1});
        CHECK(r.act && m->isLegal(r.action));
        CHECK(!m->tutorialHelp(0).empty());
    }

    if (const int n = duelGames("spades")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {1, 3, 1, 3}, {2, 3, 2, 3}}) {
            const auto w = duel(g, lv, n);
            printDuel("spades", lv, w);
        }
    }
}

} // namespace

REGISTER_GAME_TEST("Spades", spadesTests);
