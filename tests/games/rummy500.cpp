// Rummy 500 rule checks (docs/rules/rummy500.md), worked out by hand.
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"
#include "tests/games/rummy_helpers.hpp"

using namespace ct;
using rt::C;
using rt::H;

namespace {

enum { kDraw = 0, kTake = 1, kMeld = 2, kLayoff = 3, kDiscard = 4 };
enum { kNoUse = 0, kUseMeld = 1, kUseLayoff = 2 };

Action meld(int seat, const std::vector<std::string>& cs, const std::vector<int>& as) {
    Action a{kMeld, seat, {static_cast<int>(cs.size())}};
    for (const auto& c : cs) a.args.push_back(C(c));
    a.args.insert(a.args.end(), as.begin(), as.end());
    return a;
}

// Two players, seat 1 deals so seat 0 plays first.
rummy::TestDeal deal(const std::vector<Card>& h0, const std::vector<Card>& h1, const std::vector<Card>& discard,
                     const std::vector<Card>& stock) {
    rummy::TestDeal d;
    d.dealer = 1;
    d.hands = {h0, h1};
    d.discard = discard;
    d.stock = stock;
    return d;
}

void r500Tests() {
    const GameInfo& g = rummy500Info();
    const auto h0 = H({"5H", "6H", "7H", "AC", "2C", "3C", "KS", "KD", "KC", "4D", "Jo", "QH", "AH"});
    const auto h1 = H({"AS", "Jo", "10D", "2S"});
    const auto pile = H({"4S", "9H", "KH", "2D"}); // 2D on top
    const auto stock = H({"3D", "9C", "8H"});      // 8H on top

    // ---- Meld validity (through isLegal after drawing) ----
    {
        auto m = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(h0, h1, pile, stock));
        CHECK(!m->isLegal(meld(0, {"5H", "6H", "7H"}, {5, 6, 7}))); // must draw first
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->isLegal(meld(0, {"5H", "6H", "7H", "8H"}, {5, 6, 7, 8})));
        CHECK(m->isLegal(meld(0, {"5H", "Jo", "7H"}, {5, 6, 7})));     // the joker is the 6
        CHECK(!m->isLegal(meld(0, {"5H", "Jo", "7H"}, {5, 8, 7})));    // not in sequence
        CHECK(m->isLegal(meld(0, {"5H", "6H", "Jo"}, {5, 6, 4})));     // the joker is the 4 instead
        CHECK(m->isLegal(meld(0, {"QH", "Jo", "AH"}, {12, 13, 14})));  // Q-K-A: ace high
        CHECK(m->isLegal(meld(0, {"AC", "2C", "3C"}, {1, 2, 3})));     // A-2-3: ace low
        CHECK(!m->isLegal(meld(0, {"KS", "AH", "2C"}, {13, 14, 15}))); // no K-A-2 (and mixed suits)
        CHECK(m->isLegal(meld(0, {"KS", "KD", "Jo"}, {13, 13, 13})));  // a set with a joker
        CHECK(m->isLegal(meld(0, {"KS", "KD", "KC", "Jo"}, {13, 13, 13, 13})));
        CHECK(!m->isLegal(meld(0, {"KS", "KD"}, {13, 13})));           // too few
        CHECK(!m->isLegal(meld(0, {"5H", "6H", "4D"}, {5, 6, 4})));    // mixed suits
        CHECK(!m->isLegal(meld(0, {"9S", "9D", "9C"}, {9, 9, 9})));    // not in the hand
    }
    // Aces low only (option): Q-K-A is no run.
    {
        Setup s = testSetup(g, 2, 1);
        s.options[1] = 1;
        auto m = rummy::makeRummy500Test(s, deal(h0, h1, pile, stock));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(!m->isLegal(meld(0, {"QH", "Jo", "AH"}, {12, 13, 14})));
        CHECK(m->isLegal(meld(0, {"AC", "2C", "3C"}, {1, 2, 3})));
    }

    // ---- Scoring a hand ----
    // Seat 0 draws the 8H and melds 5-6-7-8H (26), A-2-3C (ace low: 1+2+3 = 6),
    // K-K-K (30), Q-Jo-A of hearts (10 + joker 15 + ace high 15 = 40), then
    // discards the 4D and is out: +102. Seat 1 holds AS 15, joker 15, 10D 10,
    // 2S 2: -42.
    {
        auto m = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(h0, h1, pile, stock));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {"5H", "6H", "7H", "8H"}, {5, 6, 7, 8})));
        CHECK(m->apply(meld(0, {"AC", "2C", "3C"}, {1, 2, 3})));
        CHECK(m->apply(meld(0, {"KS", "KD", "KC"}, {13, 13, 13})));
        CHECK(m->apply(meld(0, {"QH", "Jo", "AH"}, {12, 13, 14})));
        // On the table: whose each meld is, what a joker in a run stands for;
        // in the log, the melds in words.
        {
            bool owner = false, joker = false;
            for (const Zone& z : m->scene(1, {}).zones) {
                owner = owner || z.label == "A";
                joker = joker || z.label == "A, joker as King";
            }
            CHECK(owner && joker);
            CHECK(m->log().back().text == "A melds the Queen to Ace of Hearts (a joker as the King).");
        }
        CHECK(m->apply({kDiscard, 0, {C("4D")}}));
        CHECK(rummy::rummy500TestScore(*m, 0) == 102);
        CHECK(rummy::rummy500TestScore(*m, 1) == -42);
        CHECK(m->pauseText().find("A: melded 102, in hand 0: +102  (total 102)") != std::string::npos);
        CHECK(m->pauseText().find("B: melded 0, in hand -42: -42  (total -42)") != std::string::npos);
        CHECK(m->resultScore(1) == "-42 points");
    }
    // Going out by melding the last card (allowed by default), and laying off
    // on the table: seat 0 melds everything but the 4D... then lays the 4D off?
    // Not possible: the 4D fits nothing. With "must discard last", melding the
    // last cards is refused.
    {
        Setup s = testSetup(g, 2, 1);
        s.options[3] = 1;
        auto d = deal(H({"5H", "6H", "7H"}), h1, pile, stock);
        auto m = rummy::makeRummy500Test(s, d);
        CHECK(m->apply({kDraw, 0, {}})); // 8H
        CHECK(!m->isLegal(meld(0, {"5H", "6H", "7H", "8H"}, {5, 6, 7, 8})));
        CHECK(m->isLegal(meld(0, {"5H", "6H", "7H"}, {5, 6, 7})));
        auto m2 = rummy::makeRummy500Test(testSetup(g, 2, 1), d);
        CHECK(m2->apply({kDraw, 0, {}}));
        CHECK(m2->apply(meld(0, {"5H", "6H", "7H", "8H"}, {5, 6, 7, 8}))); // out: 26 points
        CHECK(rummy::rummy500TestScore(*m2, 0) == 26);
    }

    // ---- Taking from the discard pile ----
    // The pile is 4S 9H KH 2D (2D on top). Seat 0 holds 5S 6S ...
    {
        const auto hand = H({"5S", "6S", "KC", "KD", "3H", "8C", "9D"});
        auto m = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(hand, h1, pile, stock));
        // The top card alone: always allowed.
        CHECK(m->isLegal({kTake, 0, {1, kNoUse}}));
        // The 9H is not usable: no taking it.
        CHECK(!m->isLegal({kTake, 0, {3, kNoUse}}));
        Action t9{kTake, 0, {3, kUseMeld, 3, C("9H"), C("KH"), C("2D"), 9, 13, 2}};
        CHECK(!m->isLegal(t9));
        // The KH (two down) with the two kings in hand: a new set K-K-K.
        Action tk{kTake, 0, {2, kUseMeld, 3, C("KH"), C("KC"), C("KD"), 13, 13, 13}};
        CHECK(m->isLegal(tk));
        // The 4S (four down) with 5S 6S: the deepest card must be in the meld.
        Action t4{kTake, 0, {4, kUseMeld, 3, C("4S"), C("5S"), C("6S"), 4, 5, 6}};
        Action t4bad{kTake, 0, {4, kUseMeld, 3, C("KH"), C("KC"), C("KD"), 13, 13, 13}};
        CHECK(!m->isLegal(t4bad));
        CHECK(m->isLegal(t4));
        CHECK(m->apply(t4));
        // All four cards came: 9H, KH, 2D now in hand; any may be discarded.
        CHECK(m->isLegal({kDiscard, 0, {C("2D")}}));
        // The 4-5-6 of spades scores 15 for seat 0 at the end.
    }
    {
        // Taking only the top card: it may not be thrown straight back.
        const auto hand = H({"5S", "6S", "KC", "KD", "3H", "8C", "9D"});
        auto m = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(hand, h1, pile, stock));
        CHECK(m->apply({kTake, 0, {1, kNoUse}}));
        CHECK(!m->isLegal({kDiscard, 0, {C("2D")}}));
        CHECK(m->isLegal({kDiscard, 0, {C("3H")}}));
    }
    {
        // "Start a new meld" option: laying the deepest card off is refused.
        Setup s = testSetup(g, 2, 1);
        s.options[2] = 1;
        auto m = rummy::makeRummy500Test(s, deal(H({"5S", "6S", "KC", "KD", "3H", "8C", "9D", "7S"}), h1, H({"9C", "8S", "2D"}),
                                                 H({"3D", "9S", "8H"})));
        CHECK(m->apply({kDraw, 0, {}}));                                  // 8H
        CHECK(m->apply(meld(0, {"5S", "6S", "7S"}, {5, 6, 7})));         // 5-6-7S on the table
        CHECK(m->apply({kDiscard, 0, {C("3H")}}));
        CHECK(m->apply({kDraw, 1, {}}));                                  // 9S
        CHECK(m->apply({kDiscard, 1, {C("9S")}}));
        // Now seat 0: the pile is 9C 8S 2D 3H 9S; the 8S (four down) would lay off on 5-6-7S.
        Action lay{kTake, 0, {4, kUseLayoff, 0, 1, C("8S"), 8}};
        CHECK(!m->isLegal(lay));
        auto m2 = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(H({"5S", "6S", "KC", "KD", "3H", "8C", "9D", "7S"}), h1,
                                                                   H({"9C", "8S", "2D"}), H({"3D", "9S", "8H"})));
        CHECK(m2->apply({kDraw, 0, {}}));
        CHECK(m2->apply(meld(0, {"5S", "6S", "7S"}, {5, 6, 7})));
        CHECK(m2->apply({kDiscard, 0, {C("3H")}}));
        CHECK(m2->apply({kDraw, 1, {}}));
        CHECK(m2->apply({kDiscard, 1, {C("9S")}}));
        CHECK(m2->isLegal(lay)); // standard: a lay-off will do
        // Seat 1's lay-off credit: if seat 1 lays a card on seat 0's meld, it is seat 1's.
    }

    // ---- The stock runs out: drawing from it ends the hand ----
    {
        auto m = rummy::makeRummy500Test(testSetup(g, 2, 1), deal(H({"5S", "6S", "7S", "KD"}), H({"2S", "3C"}), H({"9C"}), {}));
        CHECK(m->apply(meld(0, {"5S", "6S", "7S"}, {5, 6, 7})) == false); // must draw first
        CHECK(m->apply({kDraw, 0, {}}));
        // Nobody melded: seat 0 -(5+6+7+10) = -28, seat 1 -(2+3) = -5.
        CHECK(rummy::rummy500TestScore(*m, 0) == -28);
        CHECK(rummy::rummy500TestScore(*m, 1) == -5);
    }

    // ---- 5/10/15 values ----
    {
        Setup s = testSetup(g, 2, 1);
        s.options[5] = 1;
        auto m = rummy::makeRummy500Test(s, deal(h0, h1, pile, stock));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {"5H", "6H", "7H", "8H"}, {5, 6, 7, 8})));   // 20
        CHECK(m->apply(meld(0, {"AC", "2C", "3C"}, {1, 2, 3})));            // 5+5+5 = 15
        CHECK(m->apply(meld(0, {"KS", "KD", "KC"}, {13, 13, 13})));         // 30
        CHECK(m->apply(meld(0, {"QH", "Jo", "AH"}, {12, 13, 14})));         // 10+15+15 = 40
        CHECK(m->apply({kDiscard, 0, {C("4D")}}));
        CHECK(rummy::rummy500TestScore(*m, 0) == 105);
        CHECK(rummy::rummy500TestScore(*m, 1) == -(15 + 15 + 10 + 5));
    }

    // Deals for the tutorial (RUMMY_SEEDS=1): seat 0 plays first and holds a meld.
    if (std::getenv("RUMMY_SEEDS"))
        for (std::uint64_t seed = 1; seed < 300; ++seed) {
            auto m = createMatch(testSetup(g, g.defSeats, seed));
            if (m->waitingOn()[0] != 0) continue;
            std::vector<Card> hand;
            for (const Zone& z : m->scene(0, {}).zones)
                if (z.id == kZoneHand)
                    for (const SceneCard& c : z.cards) hand.push_back(c.card);
            const auto a = rummy::bestArrangement(hand, &rummy::ginValue, true);
            if (!a.melds.empty()) std::printf("  rummy500 seed %llu: %zu meld(s)\n", (unsigned long long)seed, a.melds.size());
        }

    rt::duel(g, {3, 1}, 2, 100);
    rt::duel(g, {3, 2}, 2, 100);
    rt::duel(g, {3, 1, 1}, 3, 100);
    rt::duel(g, {3, 2, 1}, 3, 400);
    rt::duel(g, {3, 1, 2}, 3, 400);
    rt::duel(g, {3, 2}, 2, 400, 9000);
}

} // namespace

REGISTER_GAME_TEST("Rummy 500", r500Tests);
