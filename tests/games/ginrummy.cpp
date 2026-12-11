// Gin Rummy rule checks (docs/rules/ginrummy.md), worked out by hand.
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"
#include "tests/games/rummy_helpers.hpp"

using namespace ct;
using rt::C;
using rt::H;

namespace {

enum { kDrawStock = 0, kTakeDiscard = 1, kPass = 2, kDiscard = 3, kKnock = 4, kBigGin = 5, kLayoff = 6, kLayoffDone = 7 };

// Seat 0 is offered the first card (seat 1 deals). Seat 0's hand: a run
// 5-6-7 of hearts, the other three sevens, A-2-3 of clubs and the 9 of
// diamonds: 9 deadwood. The 4 of diamonds is on top of the stock.
rummy::TestDeal baseDeal(const std::vector<Card>& seat1, Card upcard = C("KS")) {
    rummy::TestDeal d;
    d.dealer = 1;
    d.hands = {H({"5H", "6H", "7H", "7C", "7D", "7S", "AC", "2C", "3C", "9D"}), seat1};
    d.discard = {upcard};
    d.stock = H({"10C", "JC", "QC", "5S", "6S", "4D"}); // 4D on top
    return d;
}

// Both pass the first card, seat 0 draws the top of the stock.
void passAndDraw(Match& m) {
    CHECK(m.apply({kPass, 0, {}}));
    CHECK(m.apply({kPass, 1, {}}));
    CHECK(!m.isLegal({kTakeDiscard, 0, {}})); // both passed: the stock it must be
    CHECK(m.apply({kDrawStock, 0, {}}));
}

void ginTests() {
    const GameInfo& g = ginRummyInfo();

    // ---- Melds ----
    CHECK(rummy::isRun(H({"AH", "2H", "3H"})));
    CHECK(!rummy::isRun(H({"QH", "KH", "AH"})));  // the ace is low only
    CHECK(!rummy::isRun(H({"KH", "AH", "2H"})));
    CHECK(!rummy::isRun(H({"4H", "5H", "7H"})));  // a gap
    CHECK(!rummy::isRun(H({"4H", "5H", "6C"})));  // mixed suits
    CHECK(!rummy::isRun(H({"4H", "5H"})));        // too short
    CHECK(rummy::isRun(H({"9S", "10S", "JS", "QS", "KS"})));
    CHECK(rummy::isSet(H({"7C", "7D", "7S"})));
    CHECK(rummy::isSet(H({"7C", "7D", "7S", "7H"})));
    CHECK(!rummy::isSet(H({"7C", "7D"})));
    CHECK(!rummy::isSet(H({"7C", "7D", "8S"})));

    // ---- Deadwood ----
    // Pictures count 10, the ace 1: K+K+2+3 = 25 once 5-6-7 of hearts and
    // three sevens are both used. Taking all four sevens as a set (greedy)
    // would leave 5+6 more: 36.
    {
        const auto a = rummy::bestArrangement(H({"5H", "6H", "7H", "7C", "7D", "7S", "KC", "KD", "2S", "3D"}), &rummy::ginValue);
        CHECK(a.value == 25);
        CHECK(a.melds.size() == 2);
    }
    CHECK(rummy::bestArrangement(H({"AS", "2S", "3S", "AD", "AH", "QC", "QD", "QH", "JS", "9C"}), &rummy::ginValue).value == 21);
    // A-2-3 + A A? The ace of spades is better in the run: aces of diamonds and
    // hearts (2) + jack (10) + 9 = 21.

    // ---- A knock, laying off, the knocker lower ----
    // Seat 1: run J-Q-K of hearts, three eights, deadwood 4C 9S 2D 3S = 18.
    // Seat 0 knocks discarding the 9 of diamonds: deadwood 4 (the 4D).
    // Seat 1 lays the 4 of clubs on A-2-3 of clubs: 14. Seat 0 scores 14 - 4 = 10.
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4C", "9S", "2D", "3S"});
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), baseDeal(seat1));
        passAndDraw(*m);
        CHECK(!m->isLegal({kDiscard, 0, {C("KS")}})); // not in the hand
        // Knocking with the 5 of hearts would leave 9 + 4 + 5 (the 6-7 of hearts no longer a run... )
        CHECK(!m->isLegal({kKnock, 0, {C("AC")}}));   // 9D + 4D + 2C + 3C = 18: too much
        CHECK(m->apply({kKnock, 0, {C("9D")}}));
        CHECK(m->waitingOn() == std::vector<int>{1});
        Action lay;
        CHECK(rt::findAction(*m, 1, kLayoff, lay, 1, C("4C")));
        Action bad = lay;
        bad.args[1] = C("9S");
        CHECK(!m->isLegal(bad));
        CHECK(m->apply(lay));
        CHECK(m->apply({kLayoffDone, 1, {}}));
        CHECK(rummy::ginTestScore(*m, 0) == 10);
        CHECK(rummy::ginTestScore(*m, 1) == 0);
    }

    // ---- What the screen shows: the drawn card, the knocker's deadwood, the
    // end-of-hand rows (sets and runs lit, then deadwood) ----
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4C", "9S", "2D", "3S"});
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), baseDeal(seat1));
        m->keepTables(true);
        passAndDraw(*m);
        // The 4 of diamonds, named for its owner only.
        CHECK(m->scene(0, {}).prompt.find("You drew the 4 of Diamonds") == 0);
        CHECK(m->scene(1, {}).prompt.find("4 of Diamonds") == std::string::npos);
        CHECK(m->apply({kKnock, 0, {C("9D")}}));
        auto has = [](const Scene& sc, const std::string& t) {
            for (const auto& l : sc.sidebar)
                if (l == t) return true;
            return false;
        };
        CHECK(has(m->scene(0, {}), "Your deadwood: 4")); // the knock's, not the empty hand's
        CHECK(m->apply({kLayoffDone, 1, {}}));
        CHECK(m->pauseRows().size() == 2);
        CHECK(m->pauseRows()[0].name == "A" && m->pauseRows()[0].lit.size() == 9 && m->pauseRows()[0].rest == H({"4D"}));
        CHECK(m->pauseRows()[0].win && m->pauseRows()[1].text == "deadwood 18");
        CHECK(m->pauseText().find("AC-") == std::string::npos);
        CHECK(m->pauseTable() && has(m->pauseTable()->scene(0, {}), "Your deadwood: 4"));
        CHECK(m->resultScore(0) == "14 points"); // 18 - 4
    }

    // ---- Undercut ----
    // Seat 1 holds J-Q-K hearts, three eights, three nines and the 2 of
    // diamonds: 2 deadwood. Seat 0 knocks with 4: undercut, seat 1 scores
    // 4 - 2 + 10 = 12.
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "9S", "9C", "9H", "2D"});
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), baseDeal(seat1));
        passAndDraw(*m);
        CHECK(m->apply({kKnock, 0, {C("9D")}}));
        CHECK(m->apply({kLayoffDone, 1, {}}));
        CHECK(rummy::ginTestScore(*m, 1) == 12);
        CHECK(rummy::ginTestScore(*m, 0) == 0);
    }

    // ---- Gin ----
    // The 4 of clubs on the stock: seat 0 has every card melded after
    // discarding the 9 of diamonds: 20 + seat 1's 18 deadwood = 38, and no
    // laying off.
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4S", "9S", "2D", "3S"});
        auto d = baseDeal(seat1);
        d.stock.back() = C("4C");
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), d);
        passAndDraw(*m);
        CHECK(m->apply({kKnock, 0, {C("9D")}}));
        CHECK(rummy::ginTestScore(*m, 0) == 38);
        CHECK(!m->isLegal({kLayoffDone, 1, {}})); // a new hand has begun
    }

    // ---- Taking the first card; it may not be thrown back ----
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4S", "9S", "2D", "3S"});
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), baseDeal(seat1, C("4C")));
        CHECK(m->isLegal({kTakeDiscard, 0, {}}));
        CHECK(!m->isLegal({kDrawStock, 0, {}})); // the first card is offered first
        CHECK(m->apply({kTakeDiscard, 0, {}}));
        CHECK(!m->isLegal({kDiscard, 0, {C("4C")}}));
        CHECK(m->isLegal({kKnock, 0, {C("9D")}})); // Gin
    }

    // ---- The stock runs down to two cards: a draw ----
    {
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4S", "9S", "2D", "3S"});
        auto d = baseDeal(seat1);
        d.stock = H({"10C", "JC", "QD"});
        auto m = rummy::makeGinRummyTest(testSetup(g, 2, 3), d);
        passAndDraw(*m); // two left
        CHECK(m->apply({kDiscard, 0, {C("QD")}}));
        CHECK(m->isLegal({kPass, 1, {}}) || m->isLegal({kPass, 0, {}})); // a new hand, first card offered
        CHECK(rummy::ginTestScore(*m, 0) == 0 && rummy::ginTestScore(*m, 1) == 0);
    }

    // ---- Oklahoma: the 3 of spades is turned up: knock with 3 or less, double ----
    {
        Setup s = testSetup(g, 2, 3);
        s.options[0] = 1;
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4C", "9S", "2D", "3H"});
        auto d = baseDeal(seat1, C("3S"));
        auto m = rummy::makeGinRummyTest(s, d);
        passAndDraw(*m);
        CHECK(!m->isLegal({kKnock, 0, {C("9D")}})); // 4 is too much now
        CHECK(m->apply({kDiscard, 0, {C("9D")}}));
        // Seat 1 draws the 6 of spades and discards it.
        CHECK(m->apply({kDrawStock, 1, {}}));
        CHECK(m->apply({kDiscard, 1, {C("6S")}}));
        // Seat 0 draws the 5S and keeps 4D... knock with the 4D out: A-2-3 clubs, 5-6-7 hearts, sevens: 5 left. Not yet.
        CHECK(m->apply({kDrawStock, 0, {}}));
        CHECK(!m->isLegal({kKnock, 0, {C("4D")}}));
    }
    {
        // Knock limit 5 (5 of spades turned up) and the hand doubles: seat 0
        // knocks with 4; seat 1 has 18, lays off the 4C: 14. (14 - 4) x 2 = 20.
        Setup s = testSetup(g, 2, 3);
        s.options[0] = 1;
        const auto seat1 = H({"KH", "QH", "JH", "8C", "8S", "8H", "4C", "9S", "2D", "3S"});
        auto m = rummy::makeGinRummyTest(s, baseDeal(seat1, C("5S")));
        passAndDraw(*m);
        CHECK(m->apply({kKnock, 0, {C("9D")}}));
        Action lay;
        CHECK(rt::findAction(*m, 1, kLayoff, lay, 1, C("4C")));
        CHECK(m->apply(lay));
        CHECK(m->apply({kLayoffDone, 1, {}}));
        CHECK(rummy::ginTestScore(*m, 0) == 20);
    }

    // ---- Big Gin (option): eleven cards melded after the draw ----
    {
        Setup s = testSetup(g, 2, 3);
        s.options[3] = 1;
        auto d = baseDeal(H({"KH", "QH", "JH", "8C", "8S", "8H", "4S", "9S", "2D", "3S"}));
        d.hands[0] = H({"5H", "6H", "7H", "7C", "7D", "7S", "AC", "2C", "3C", "4C"});
        d.stock.back() = C("5C");
        auto m = rummy::makeGinRummyTest(s, d);
        passAndDraw(*m);
        CHECK(m->apply({kBigGin, 0, {}}));
        CHECK(rummy::ginTestScore(*m, 0) == 31 + 18);
    }

    // Deals for the tutorial (RUMMY_SEEDS=1): seat 0 holds a meld, and the
    // first face-up card fits its hand.
    if (std::getenv("RUMMY_SEEDS"))
        for (std::uint64_t seed = 1; seed < 400; ++seed) {
            auto m = createMatch(testSetup(g, 2, seed));
            const Scene sc = m->scene(0, {});
            std::vector<Card> hand;
            Card up = kNoCard;
            for (const Zone& z : sc.zones) {
                if (z.id == kZoneHand)
                    for (const SceneCard& c : z.cards) hand.push_back(c.card);
                if (z.id == 2 && !z.cards.empty()) up = z.cards.back().card;
            }
            if (m->waitingOn()[0] != 0) continue;
            const auto a = rummy::bestArrangement(hand, &rummy::ginValue);
            hand.push_back(up);
            const auto b = rummy::bestArrangement(hand, &rummy::ginValue);
            if (a.melds.size() >= 1 && b.melds.size() > a.melds.size() && a.value < 45)
                std::printf("  gin seed %llu: deadwood %d, upcard %s makes a meld\n", (unsigned long long)seed, a.value, shortName(up).c_str());
        }

    // Level against level (RUMMY_DUEL=1).
    rt::duel(g, {3, 1}, 2, 200);
    rt::duel(g, {3, 2}, 2, 200);
    rt::duel(g, {2, 1}, 2, 200);
}

} // namespace

REGISTER_GAME_TEST("Gin Rummy", ginTests);
