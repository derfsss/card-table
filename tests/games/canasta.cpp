// Canasta rule checks (docs/rules/canasta.md), worked out by hand.
#include "families/rummy/rummy.hpp"
#include "games/games.hpp"
#include "tests/games/rummy_helpers.hpp"

using namespace ct;
using rt::C;
using rt::H;

namespace {

enum { kDraw = 0, kTakePile = 1, kMeld = 2, kDiscard = 3 };

struct G {
    int rank;
    std::vector<std::string> cards;
};
std::vector<int> groups(const std::vector<G>& gs) {
    std::vector<int> a{static_cast<int>(gs.size())};
    for (const G& g : gs) {
        a.push_back(g.rank);
        a.push_back(static_cast<int>(g.cards.size()));
        for (const auto& c : g.cards) a.push_back(C(c));
    }
    return a;
}
Action meld(int seat, const std::vector<G>& gs) { return {kMeld, seat, groups(gs)}; }
Action take(int seat, const std::vector<G>& gs) { return {kTakePile, seat, groups(gs)}; }

// Four players; seat 3 deals, so seat 0 plays first. Sides: 0 & 2, 1 & 3.
rummy::TestDeal deal4(std::vector<std::vector<Card>> hands, std::vector<Card> pile, std::vector<Card> stock,
                      std::vector<int> scores = {}) {
    rummy::TestDeal d;
    d.dealer = 3;
    d.hands = std::move(hands);
    d.discard = std::move(pile);
    d.stock = std::move(stock);
    d.scores = std::move(scores);
    return d;
}

void canastaTests() {
    const GameInfo& g = canastaInfo();
    const Setup s4 = testSetup(g, 4, 1);
    const auto others = std::vector<std::vector<Card>>{H({"AH", "8C"}), H({"4S", "7S", "Jo"}), H({"6D", "3S"})};
    auto hands = [&](const std::vector<Card>& h0) {
        std::vector<std::vector<Card>> v{h0};
        v.insert(v.end(), others.begin(), others.end());
        return v;
    };
    const auto stock = H({"4C", "4D", "4H", "5S", "6S", "8H"}); // 8H on top

    // ---- First meld minimums and wild-card limits ----
    {
        const auto h0 = H({"KH", "KS", "KD", "2C", "7C", "7D", "2H", "2S", "Jo", "3C", "3S", "QH"});
        auto m = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"9H"}), stock));
        CHECK(!m->isLegal(meld(0, {{13, {"KH", "KS", "KD"}}}))); // must draw first
        CHECK(m->apply({kDraw, 0, {}}));
        // Score 0: the first meld needs 50. K-K-K is 30.
        CHECK(!m->isLegal(meld(0, {{13, {"KH", "KS", "KD"}}})));
        CHECK(m->isLegal(meld(0, {{13, {"KH", "KS", "KD", "2C"}}}))); // 30 + 20 = 50
        // Two melds together count: K-K-K 30 + 7-7-2 (5+5+20) = 60.
        CHECK(m->isLegal(meld(0, {{13, {"KH", "KS", "KD"}}, {7, {"7C", "7D", "2H"}}})));
        // Wild cards: at least two naturals, at most three wild.
        CHECK(m->isLegal(meld(0, {{7, {"7C", "7D", "2H", "2S", "Jo"}}})));      // 10 + 40 + 50 = 100
        CHECK(!m->isLegal(meld(0, {{7, {"7C", "7D", "2H", "2S", "Jo", "2C"}}}))); // four wild
        CHECK(!m->isLegal(meld(0, {{7, {"7C", "2H", "2S"}}})));                  // one natural
        CHECK(!m->isLegal(meld(0, {{13, {"KH", "KS", "QH", "Jo"}}})));          // a queen among kings
        // Black threes only when going out.
        CHECK(!m->isLegal(meld(0, {{3, {"3C", "3S", "Jo"}}})));
    }
    {
        // Minimums by score: -100 needs 15, 1500 needs 90, 3000 needs 120.
        const auto h0 = H({"KH", "KS", "KD", "2C", "AC", "AD", "AH", "Jo", "QH", "QS", "QD", "5C"});
        auto low = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"9H"}), stock, {-100, 0}));
        CHECK(low->apply({kDraw, 0, {}}));
        CHECK(low->isLegal(meld(0, {{13, {"KH", "KS", "KD"}}}))); // 30 >= 15
        auto mid = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"9H"}), stock, {1500, 0}));
        CHECK(mid->apply({kDraw, 0, {}}));
        CHECK(!mid->isLegal(meld(0, {{13, {"KH", "KS", "KD", "2C"}}, {12, {"QH", "QS", "QD"}}}))); // 80
        CHECK(mid->isLegal(meld(0, {{13, {"KH", "KS", "KD", "2C"}}, {14, {"AC", "AD", "AH"}}})));  // 50 + 60 = 110
        auto high = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"9H"}), stock, {3000, 0}));
        CHECK(high->apply({kDraw, 0, {}}));
        CHECK(!high->isLegal(meld(0, {{13, {"KH", "KS", "KD", "2C"}}, {14, {"AC", "AD", "AH"}}}))); // 110
        CHECK(high->isLegal(meld(0, {{13, {"KH", "KS", "KD", "2C"}}, {14, {"AC", "AD", "AH", "Jo"}}}))); // 160
    }

    // ---- Taking the pile before the side has melded (frozen for it) ----
    {
        const auto h0 = H({"9C", "9D", "2C", "KH", "KS", "KD", "5C", "6C", "8D"});
        auto m = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"5H", "9S"}), stock));
        // Natural pair 9-9 with the 9S: 30 points, short of 50.
        CHECK(!m->isLegal(take(0, {{9, {"9C", "9D"}}})));
        // With K-K-K from the hand as well: 60.
        CHECK(m->isLegal(take(0, {{9, {"9C", "9D"}}, {13, {"KH", "KS", "KD"}}})));
        // A natural and a wild card won't do while the pile is frozen for us.
        CHECK(!m->isLegal(take(0, {{9, {"9C", "2C"}}, {13, {"KH", "KS", "KD"}}})));
        CHECK(m->apply(take(0, {{9, {"9C", "9D"}}, {13, {"KH", "KS", "KD"}}})));
        // The rest of the pile (the 5H) is now in seat 0's hand: 9 - 5 + 1 = 5 cards.
        Action d{kDiscard, 0, {C("5H")}};
        CHECK(m->isLegal(d));
    }
    {
        // A black three on top blocks the pile; a wild card in it freezes it.
        const auto h0 = H({"3C", "3D", "KH", "KS", "KD", "5C"});
        auto m = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"9S", "3S"}), stock));
        CHECK(!m->isLegal(take(0, {{3, {"3C"}}})));
    }

    // ---- After the side has melded: the open pile and the frozen pile ----
    {
        // Seat 0 melds six kings and discards. Seat 1 discards the 9H. Seat 2
        // (side 0, melded) may take it with 9C and a wild card.
        const auto h0 = H({"KH", "KS", "KD", "KC", "KH", "KS", "QH", "QS", "QD", "QC", "5C"});
        auto o = others;
        o[1] = H({"9C", "2D", "7S", "Jo"});
        std::vector<std::vector<Card>> hs{h0, o[0], o[1], o[2]};
        const auto st = H({"4C", "KC", "4H", "4D", "9H", "8H"}); // 8H, then 9H for seat 1, 4D for seat 2
        for (int rule = 0; rule < 3; ++rule) {
            Setup s = s4;
            s.options[1] = rule;
            auto m = rummy::makeCanastaTest(s, deal4(hs, H({"7H"}), st));
            CHECK(m->apply({kDraw, 0, {}}));
            CHECK(m->apply(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS"}}}))); // 60
            CHECK(m->apply({kDiscard, 0, {C("8H")}}));
            CHECK(m->apply({kDraw, 1, {}}));
            CHECK(m->apply({kDiscard, 1, {C("9H")}}));
            const bool ok = m->isLegal(take(2, {{9, {"9C", "2D"}}}));
            CHECK(ok == (rule == 0)); // restricted and always-frozen need a natural pair
            if (rule == 0) {
                // Partner's discard of a wild card freezes it for everyone.
                CHECK(m->apply({kDraw, 2, {}}));
                CHECK(m->apply({kDiscard, 2, {C("2D")}}));
                CHECK(!m->isLegal(take(3, {{2, {"Jo"}}}))); // a wild card on top: no taking
            }
        }
    }

    // ---- A full hand: a natural canasta, going out, red threes ----
    // Seat 0: six kings, four queens, the 5C. Turn 1: draws 8H, melds the six
    // kings (60), discards 8H. Seats 1-3 each draw a four and discard it.
    // Turn 2: draws the KC (7 natural kings: a canasta), melds Q-Q-Q-Q,
    // discards the 5C and goes out (not concealed: it melded on turn 1).
    // Seat 1 was dealt the 3H: laid out, replaced by the 9S.
    // Side 0: kings 70 + queens 40 + natural canasta 500 + going out 100
    //   - seat 2's hand (4S 5, 7S 5, joker 50) = 650.
    // Side 1: red three, no melds: -100; hands AH 20 + 8C 10 + 9S 10 and
    //   6D 5 + 3S 5 = -50: -150.
    {
        const auto h0 = H({"KH", "KS", "KD", "KC", "KH", "KS", "QH", "QS", "QD", "QC", "5C"});
        auto o = others;
        o[0] = H({"AH", "8C", "3H"});
        std::vector<std::vector<Card>> hs{h0, o[0], o[1], o[2]};
        const auto st = H({"4C", "KC", "4H", "4D", "4C", "8H", "9S"}); // 9S replaces the 3H
        auto m = rummy::makeCanastaTest(s4, deal4(hs, H({"7H"}), st));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS"}}})));
        CHECK(m->apply({kDiscard, 0, {C("8H")}}));
        CHECK(m->apply({kDraw, 1, {}}));
        CHECK(m->apply({kDiscard, 1, {C("4C")}}));
        CHECK(m->apply({kDraw, 2, {}}));
        CHECK(m->apply({kDiscard, 2, {C("4D")}}));
        CHECK(m->apply({kDraw, 3, {}}));
        CHECK(m->apply({kDiscard, 3, {C("4H")}}));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {{13, {"KC"}}})));
        CHECK(m->apply(meld(0, {{12, {"QH", "QS", "QD", "QC"}}})));
        CHECK(m->apply({kDiscard, 0, {C("5C")}}));
        CHECK(rummy::canastaTestScore(*m, 0) == 650);
        CHECK(rummy::canastaTestScore(*m, 1) == -150);
    }
    // ---- Going out concealed, with a mixed canasta ----
    // Seat 0 draws the QC and puts down everything at once: six kings and the
    // 2C (a mixed canasta: 60 + 20 + 300), four queens (40), then discards
    // the 5C. Concealed: 200. Seat 2's hand -60: side 0 = 80 + 300 + 40 + 200 - 60 = 560.
    {
        const auto h0 = H({"KH", "KS", "KD", "KC", "KH", "KS", "2C", "QH", "QS", "QD", "5C"});
        auto m = rummy::makeCanastaTest(s4, deal4(hands(h0), H({"7H"}), H({"4C", "QC"})));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS", "2C"}}, {12, {"QH", "QS", "QD", "QC"}}})));
        // On the table: the mixed canasta shows a king on top (no gold edge:
        // that is for natural ones), the side's name over its first meld,
        // "1 card" on the plate, the canastas towards going out.
        {
            const Scene sc = m->scene(0, {});
            bool kings = false, named = false, plate = false, progress = false;
            for (const Zone& z : sc.zones) {
                if (z.id == 100 + 13)
                    kings = z.lay == Lay::Pile && !z.cards.empty() && rankOf(z.cards.back().card) == kKing &&
                            !z.cards.back().glow;
                named = named || z.label == "Your side's melds";
            }
            // And seen by the other side.
            bool theirs = false;
            for (const Zone& z : m->scene(1, {}).zones) theirs = theirs || z.label == "A & C's melds";
            named = named && theirs;
            for (const SeatTag& t : sc.tags) plate = plate || (t.seat == 0 && t.line2 == "1 card");
            for (const auto& l : sc.sidebar) progress = progress || l == "Canastas: 1 of 1 to go out";
            CHECK(kings);
            CHECK(named);
            CHECK(plate);
            CHECK(progress);
        }
        CHECK(m->apply({kDiscard, 0, {C("5C")}}));
        CHECK(rummy::canastaTestScore(*m, 0) == 560);
        // Side 1: no red threes, hands AH 8C and 6D 3S: -40.
        CHECK(rummy::canastaTestScore(*m, 1) == -40);
        CHECK(m->pauseText().find("A & C: +560  (total 560)\n   melds 120, canastas 300, out concealed 200\n   in hand -60") !=
              std::string::npos);
        // Partners share a line of the result box, best first.
        const auto lines = m->resultLines();
        CHECK(lines.size() == 2 && lines[0].who == "A and C" && lines[0].score == "560 points");
    }
    // ---- Red threes for a side that has melded: +100 each ----
    // As above, but seat 2 was dealt the 3D (laid out, replaced by the 9S):
    // side 0 = 80 + 300 + 40 + 200 + 100 - (4S 7S Jo 9S = 70) = 650.
    {
        const auto h0 = H({"KH", "KS", "KD", "KC", "KH", "KS", "2C", "QH", "QS", "QD", "5C"});
        auto hs = hands(h0);
        hs[2] = H({"4S", "7S", "Jo", "3D"});
        auto m = rummy::makeCanastaTest(s4, deal4(hs, H({"7H"}), H({"4C", "QC", "9S"})));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS", "2C"}}, {12, {"QH", "QS", "QD", "QC"}}})));
        CHECK(m->apply({kDiscard, 0, {C("5C")}}));
        CHECK(rummy::canastaTestScore(*m, 0) == 650);
    }
    // ---- Two players: two canastas to go out ----
    {
        const Setup s2 = testSetup(g, 2, 1);
        rummy::TestDeal d;
        d.dealer = 1;
        d.hands = {H({"KH", "KS", "KD", "KC", "KH", "KS", "2C", "QH", "QS", "QD"}), H({"AH", "8C"})};
        d.discard = H({"7H"});
        d.stock = H({"4C", "4D", "QC", "4H"}); // seat 0 draws 4H and QC
        auto m = rummy::makeCanastaTest(s2, d);
        CHECK(m->apply({kDraw, 0, {}}));
        // One canasta is not enough to go down to one card (the 4H) with two players...
        CHECK(!m->isLegal(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS", "2C"}}, {12, {"QH", "QS", "QD", "QC"}}})));
        CHECK(m->isLegal(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS", "2C"}}})));
        // ...but it is with four.
        auto m4 = rummy::makeCanastaTest(s4, deal4(hands(H({"KH", "KS", "KD", "KC", "KH", "KS", "2C", "QH", "QS", "QD", "4H"})),
                                                   H({"7H"}), H({"4C", "QC"})));
        CHECK(m4->apply({kDraw, 0, {}}));
        CHECK(m4->isLegal(meld(0, {{13, {"KH", "KS", "KD", "KC", "KH", "KS", "2C"}}, {12, {"QH", "QS", "QD", "QC"}}})));
    }

    // Level against level (RUMMY_DUEL=1): partnerships of the same level.
    rt::trace(g, {3, 1}, 5);
    for (int n = 2; n <= 4; ++n)
        for (int k = 1; k < 40; k += 2) rt::findMisses(g, n, 3000 + static_cast<std::uint64_t>(k) * 13 + static_cast<std::uint64_t>(n), k);
    // Deals for the tutorial (RUMMY_SEEDS=1): seat 0 plays first and can make
    // its first meld after drawing.
    if (std::getenv("RUMMY_SEEDS"))
        for (std::uint64_t seed = 1; seed < 300; ++seed) {
            auto m = createMatch(testSetup(g, 4, seed));
            if (m->waitingOn()[0] != 0 || !m->apply({kDraw, 0, {}})) continue;
            for (const Action& a : m->legalActions(0))
                if (a.type == kMeld) {
                    std::printf("  canasta seed %llu\n", (unsigned long long)seed);
                    break;
                }
        }
    rt::duel(g, {3, 1, 3, 1}, 2, 60);
    rt::duel(g, {3, 2, 3, 2}, 2, 60);
    rt::duel(g, {3, 1}, 2, 300);
    rt::duel(g, {2, 1}, 2, 300);
    rt::duel(g, {3, 2}, 2, 300);
}

} // namespace

REGISTER_GAME_TEST("Canasta", canastaTests);
