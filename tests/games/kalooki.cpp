// Kalooki rule checks (docs/rules/kalooki.md), worked out by hand.
#include "families/contract/contract.hpp"
#include "games/games.hpp"
#include "tests/games/rummy_helpers.hpp"

using namespace ct;
using namespace ct::contract;
using rt::C;
using rt::H;

namespace {

struct M {
    bool run;
    int start;
    std::vector<std::string> cards;
};

Action goDown(int seat, const std::vector<M>& ms) {
    Action a{kGoDown, seat, {static_cast<int>(ms.size())}};
    for (const M& m : ms) addMeld(a.args, m.run, m.start, H(m.cards));
    return a;
}

// Draws from the stock, every other player declining to call the discard.
bool drawStock(Match& m, int seat) {
    if (!m.apply({kDraw, seat, {}})) return false;
    for (int guard = 0; guard < 10 && m.waitingOn()[0] != seat; ++guard)
        if (!m.apply({kPass, m.waitingOn()[0], {}})) return false;
    return m.waitingOn()[0] == seat;
}

// n players, the last deals so seat 0 plays first.
TestDeal deal(int dealNo, const std::vector<std::vector<Card>>& hands, const std::vector<Card>& discard,
              const std::vector<Card>& stock) {
    TestDeal d;
    d.deal = dealNo;
    d.dealer = static_cast<int>(hands.size()) - 1;
    d.hands = hands;
    d.discard = discard;
    d.stock = stock;
    return d;
}

bool offersBuy(const Match& m, int seat) {
    for (const Action& a : m.legalActions(seat))
        if (a.type == kBuy) return true;
    return false;
}

void kalookiTests() {
    const GameInfo& g = kalookiInfo();
    const auto filler = H({"3C", "4C", "6C", "7C", "8C", "3D", "4D", "6D", "8D", "10C", "QC", "QD", "3S", "4S", "6S",
                           "7S", "8S", "10S", "QS", "3H", "4H", "7H", "8H", "10H", "QH", "JC", "JD", "JS", "JH", "6H"});

    // ---- Deal 1: three threes. Melds, and going down and out in one turn ----
    {
        const auto h0 = H({"5C", "5D", "5H", "9S", "9S", "9H", "KC", "KD", "Jo"});
        const auto h1 = H({"Jo", "AS", "AH", "10D", "3C"});
        const auto h2 = H({"2D", "4H"});
        auto m = makeKalookiTest(testSetup(g, 3, 1), deal(0, {h0, h1, h2}, H({"7D"}), H({"2C"})));
        const Action down = goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9S", "9H"}},
                                       {false, 13, {"KC", "KD", "Jo"}}});
        CHECK(!m->isLegal(down)); // draw first
        CHECK(m->apply({kTake, 0, {}})); // the 7D
        CHECK(m->isLegal(down));         // a duplicate 9S is fine in a three
        CHECK(!m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9S", "9H"}}})));  // too few
        CHECK(!m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "Jo"}}, {false, 9, {"9S", "9S", "9H"}},
                                     {false, 5, {"5H", "KC", "KD"}}})));                                // not threes
        CHECK(!m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9S", "9H"}},
                                     {false, 5, {"KC", "KD", "Jo"}}})));                                // wrong rank
        CHECK(!m->isLegal({kDiscard, 0, {C("Jo")}})); // jokers may not be discarded
        CHECK(m->apply(down));
        CHECK(testDown(*m, 0));
        CHECK(m->apply({kDiscard, 0, {C("7D")}}));
        // Out on the turn of going down: penalties doubled. Seat 1: joker 50,
        // black ace 15, red ace 1, 10, 3 = 79, doubled 158. Seat 2: 2 + 4 = 6, doubled 12.
        CHECK(testScore(*m, 0) == 0);
        CHECK(testScore(*m, 1) == 158);
        CHECK(testScore(*m, 2) == 12);
        CHECK(testDeal(*m) == 1);
    }
    // The same without the doubling (option).
    {
        Setup s = testSetup(g, 3, 1);
        s.options[4] = 1;
        auto m = makeKalookiTest(s, deal(0, {H({"5C", "5D", "5H", "9S", "9S", "9H", "KC", "KD", "Jo"}),
                                             H({"Jo", "AS", "AH", "10D", "3C"}), H({"2D", "4H"})},
                                         H({"7D"}), H({"2C"})));
        CHECK(m->apply({kTake, 0, {}}));
        CHECK(m->apply(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9S", "9H"}},
                                  {false, 13, {"KC", "KD", "Jo"}}})));
        CHECK(m->apply({kDiscard, 0, {C("7D")}}));
        CHECK(testScore(*m, 1) == 79);
        CHECK(testScore(*m, 2) == 6);
    }
    // A three needs two real cards: K-Jo-Jo is not one.
    {
        auto m = makeKalookiTest(testSetup(g, 2, 1), deal(0, {H({"5C", "5D", "5H", "9S", "9D", "9H", "KC", "Jo", "Jo", "2S"}),
                                                              H({"3C", "4C"})},
                                                          H({"7D"}), H({"2C"})));
        CHECK(drawStock(*m, 0));
        CHECK(!m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9D", "9H"}},
                                     {false, 13, {"KC", "Jo", "Jo"}}})));
        CHECK(m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H", "Jo"}}, {false, 9, {"9S", "9D", "9H", "Jo"}},
                                    {false, 2, {"2S", "2C", "Jo"}}})) == false); // only two jokers held
        CHECK(m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H", "Jo"}}, {false, 9, {"9S", "9D", "9H", "Jo"}},
                                    {false, 2, {"2S", "2C", "2C"}}})) == false); // only one 2C
    }

    // ---- Deal 2: two threes and a four. Fours, adding to them, the joker swap ----
    {
        const auto h0 = H({"5H", "Jo", "7H", "8H", "KC", "KD", "KS", "2C", "2D", "2S", "6H", "4H"});
        auto m = makeKalookiTest(testSetup(g, 2, 1), deal(1, {h0, H({"3C", "4C", "AD"})}, H({"7D"}), H({"9H"})));
        CHECK(drawStock(*m, 0)); // the 9H
        // Runs: real cards must be in their places; no K-A-2; no jokers side by side.
        CHECK(!m->isLegal(goDown(0, {{true, 4, {"5H", "Jo", "7H", "8H"}}, {false, 13, {"KC", "KD", "KS"}},
                                     {false, 2, {"2C", "2D", "2S"}}})));
        CHECK(m->isLegal(goDown(0, {{true, 5, {"5H", "Jo", "7H", "8H"}}, {false, 13, {"KC", "KD", "KS"}},
                                    {false, 2, {"2C", "2D", "2S"}}})));
        CHECK(m->apply(goDown(0, {{true, 5, {"5H", "Jo", "7H", "8H"}}, {false, 13, {"KC", "KD", "KS"}},
                                  {false, 2, {"2C", "2D", "2S"}}})));
        // Left: 6H 4H 9H. A four grows at the high end until it reaches the ace.
        CHECK(!m->isLegal({kLayoff, 0, {0, C("4H"), 4}}));
        CHECK(m->isLegal({kLayoff, 0, {0, C("9H"), 9}}));
        // The 6H takes the joker's place; the joker moves to the high end (the 9).
        CHECK(m->isLegal({kSwap, 0, {0, C("6H")}}));
        CHECK(m->apply({kSwap, 0, {0, C("6H")}}));
        CHECK(testMeld(*m, 0) == H({"5H", "6H", "7H", "8H", "Jo"}));
        CHECK(!m->isLegal({kLayoff, 0, {0, C("9H"), 10}})); // the 9 is the joker now
        // Any further card of a three's rank may be added, and jokers too.
        CHECK(!m->isLegal({kLayoff, 0, {1, C("9H"), 13}}));
        CHECK(m->apply({kDiscard, 0, {C("4H")}}));
        CHECK(testHandSize(*m, 0) == 1);
    }
    // Either end (option): the 4H may go on the low end.
    {
        Setup s = testSetup(g, 2, 1);
        s.options[3] = 1;
        const auto h0 = H({"5H", "Jo", "7H", "8H", "KC", "KD", "KS", "2C", "2D", "2S", "6H", "4H"});
        auto m = makeKalookiTest(s, deal(1, {h0, H({"3C", "4C", "AD"})}, H({"7D"}), H({"9H"})));
        CHECK(drawStock(*m, 0));
        CHECK(m->apply(goDown(0, {{true, 5, {"5H", "Jo", "7H", "8H"}}, {false, 13, {"KC", "KD", "KS"}},
                                  {false, 2, {"2C", "2D", "2S"}}})));
        CHECK(m->isLegal({kLayoff, 0, {0, C("4H"), 4}}));
    }
    // Aces at either end of a four, never in the middle; two fours of one suit refused.
    {
        const auto h0 = H({"AD", "2D", "3D", "4D", "JS", "QS", "KS", "AS", "9D", "10D", "JD", "QD", "5C", "5C", "5S"});
        auto m = makeKalookiTest(testSetup(g, 2, 1), deal(2, {h0, H({"3C", "4C"})}, H({"7D"}), H({"9H"})));
        CHECK(drawStock(*m, 0));
        // Deal 3: two fours and a three.
        CHECK(m->isLegal(goDown(0, {{true, 1, {"AD", "2D", "3D", "4D"}}, {true, 11, {"JS", "QS", "KS", "AS"}},
                                    {false, 5, {"5C", "5C", "5S"}}})));
        CHECK(!m->isLegal(goDown(0, {{true, 1, {"AD", "2D", "3D", "4D"}}, {true, 9, {"9D", "10D", "JD", "QD"}},
                                     {false, 5, {"5C", "5C", "5S"}}}))); // two diamond fours
        CHECK(!m->isLegal(goDown(0, {{true, 13, {"KS", "AS", "2D", "3D"}}, {true, 9, {"9D", "10D", "JD", "QD"}},
                                     {false, 5, {"5C", "5C", "5S"}}}))); // K-A-2
    }
    // A minimum four with two jokers: allowed (not side by side), or one only (option).
    {
        const auto h0 = H({"5H", "Jo", "7H", "Jo", "KC", "KD", "KS", "2C", "2D", "2S", "3S"});
        const Action d = goDown(0, {{true, 5, {"5H", "Jo", "7H", "Jo"}}, {false, 13, {"KC", "KD", "KS"}},
                                    {false, 2, {"2C", "2D", "2S"}}});
        auto m = makeKalookiTest(testSetup(g, 2, 1), deal(1, {h0, H({"3C"})}, H({"7D"}), H({"9H"})));
        CHECK(drawStock(*m, 0));
        CHECK(m->isLegal(d));
        CHECK(!m->isLegal(goDown(0, {{true, 5, {"5H", "Jo", "Jo", "8H"}}, {false, 13, {"KC", "KD", "KS"}},
                                     {false, 2, {"2C", "2D", "2S"}}})));
        Setup s = testSetup(g, 2, 1);
        s.options[1] = 1;
        auto m2 = makeKalookiTest(s, deal(1, {h0, H({"3C"})}, H({"7D"}), H({"9H"})));
        CHECK(drawStock(*m2, 0));
        CHECK(!m2->isLegal(d));
    }

    // ---- Calling discards out of turn ----
    {
        std::vector<Card> stock = filler;
        auto m = makeKalookiTest(testSetup(g, 3, 1),
                                 deal(0, {H({"5C", "5D", "5H", "9S", "9D", "9H", "KC", "KD", "KS", "2S"}),
                                          H({"5S", "6D", "7S", "8D", "9C", "10D", "JD", "QS", "KH"}),
                                          H({"2H", "3H", "4S", "5S", "AC", "AD", "AH", "10C", "QS"})},
                                     H({"7D"}), stock));
        // Seat 0 draws from the stock instead of taking the 7D: seats 1 and 2
        // may call it, in turn order.
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(!m->isLegal({kBuy, 2, {}}));
        CHECK(m->apply({kPass, 1, {}}));
        CHECK(m->waitingOn() == std::vector<int>{2});
        CHECK(m->apply({kBuy, 2, {}}));
        // Seat 2 has the 7D and one penalty card; seat 0 then draws.
        CHECK(testHandSize(*m, 2) == 11);
        CHECK(testHandSize(*m, 0) == 11);
        CHECK(m->waitingOn() == std::vector<int>{0});
        // Seat 0 goes down, and then may not call. Seat 2 calls whenever it
        // can: three calls a deal at most.
        CHECK(m->apply(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9D", "9H"}},
                                  {false, 13, {"KC", "KD", "KS"}}})));
        CHECK(m->apply({kDiscard, 0, {C("2S")}}));
        int calls = 1, guard = 0;
        bool downOffered = false;
        while (guard++ < 40 && testDeal(*m) == 0) {
            const int who = m->waitingOn()[0];
            const auto legal = m->legalActions(who);
            bool buying = false;
            for (const Action& a : legal) buying = buying || a.type == kBuy;
            if (buying) {
                if (who == 0 && testDown(*m, 0)) downOffered = true;
                if (who == 2) ++calls;
                CHECK(m->apply({who == 2 ? kBuy : kPass, who, {}}));
                continue;
            }
            bool drew = false;
            for (const Action& a : legal)
                if (a.type == kDraw) drew = m->apply(a);
            if (drew) continue;
            for (const Action& a : legal)
                if (a.type == kDiscard) {
                    CHECK(m->apply(a));
                    break;
                }
        }
        CHECK(calls == 3);
        CHECK(!downOffered);
        CHECK(!offersBuy(*m, 2));
    }
    // Once down, the discard may not be taken in turn either.
    {
        auto m = makeKalookiTest(testSetup(g, 2, 1),
                                 deal(0, {H({"5C", "5D", "5H", "9S", "9D", "9H", "KC", "KD", "KS", "2S", "3S"}),
                                          H({"4C", "6C", "8C"})},
                                      H({"7D"}), filler));
        CHECK(drawStock(*m, 0));
        CHECK(m->apply(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9D", "9H"}},
                                  {false, 13, {"KC", "KD", "KS"}}})));
        CHECK(m->apply({kDiscard, 0, {C("2S")}}));
        CHECK(m->apply({kTake, 1, {}}));       // seat 1 takes the 2S
        CHECK(m->apply({kDiscard, 1, {C("4C")}}));
        CHECK(!m->isLegal({kTake, 0, {}}));    // seat 0 is down
        CHECK(m->isLegal({kDraw, 0, {}}));
    }

    // ---- What the screen shows ----
    {
        auto line = [](const Scene& sc, const std::string& t) {
            for (const auto& l : sc.sidebar)
                if (l == t) return true;
            return false;
        };
        auto plate = [](const Scene& sc, int seat) {
            for (const SeatTag& t : sc.tags)
                if (t.seat == seat) return t.line2;
            return std::string();
        };
        const auto small = H({"4C", "6C", "8C"});
        // The meld note follows the contract: threes, fours, or both.
        CHECK(line(makeKalookiTest(testSetup(g, 2, 1), deal(0, {small, small}, H({"7D"}), filler))->scene(0, {}),
                   "Three: 3+ of a rank, 2+ real cards"));
        CHECK(line(makeKalookiTest(testSetup(g, 2, 1), deal(1, {small, small}, H({"7D"}), filler))->scene(0, {}),
                   "Three: 3+ of a rank; four: 4+ in a row, one suit"));
        CHECK(line(makeKalookiTest(testSetup(g, 2, 1), deal(3, {small, small}, H({"7D"}), filler))->scene(0, {}),
                   "Four: 4+ in a row in one suit"));
        // Calls used, the same way on the plate and in the sidebar.
        auto m = makeKalookiTest(testSetup(g, 3, 1),
                                 deal(0, {H({"5C", "5D", "5H", "9S", "9D", "9H", "KC", "KD", "KS"}), small, small},
                                      H({"7D"}), H({"2S", "QC"})));
        m->keepTables(true);
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply({kBuy, 1, {}})); // the 7D and the QC
        CHECK(plate(m->scene(0, {}), 1).find("calls 1/3") != std::string::npos);
        CHECK(line(m->scene(1, {}), "Your calls used: 1 of 3"));
        // Seat 0 drew the 2S: going down, the prompt, the log in words.
        CHECK(m->scene(0, {}).prompt.find("You can go down") == 0);
        CHECK(m->apply(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9D", "9H"}},
                                  {false, 13, {"KC", "KD", "KS"}}})));
        CHECK(plate(m->scene(1, {}), 0).find("melded") != std::string::npos);
        CHECK(m->log().back().text == "A goes down: three 5s; three 9s; three Kings.");
        CHECK(m->apply({kDiscard, 0, {C("2S")}})); // out: the deal ends
        CHECK(m->pauseText().find("A: went out") != std::string::npos);
        CHECK(m->pauseText().find("C: 3 cards left") != std::string::npos);
        // The table behind the box keeps its log.
        CHECK(m->pauseTable() && !m->pauseTable()->log().empty());
        CHECK(m->pauseTable()->log().back().text == "Deal 1 is over.");
    }

    // Deals for the tutorial (RUMMY_SEEDS=1): seat 0 plays first and can go down soon.
    if (std::getenv("RUMMY_SEEDS"))
        for (std::uint64_t seed = 1; seed < 200; ++seed) {
            Setup s = testSetup(g, g.defSeats, seed);
            for (auto& st : s.seats) st.level = 1;
            auto m = createMatch(s);
            if (m->waitingOn()[0] != 0) continue;
            tabletop::Rng ai(seed), hide(seed + 1);
            int turns = 0;
            while (!testDown(*m, 0) && testDeal(*m) == 0 && turns < 200) {
                const int who = m->waitingOn()[0];
                auto h = m->hiddenCopy(who, hide);
                m->apply(h->aiAction(who, 2, ai));
                ++turns;
            }
            if (testDown(*m, 0) && turns < 40) std::printf("  kalooki seed %llu: down after %d actions\n", (unsigned long long)seed, turns);
        }

    rt::duel(g, {3, 2}, 2, 100);
    rt::duel(g, {3, 2, 2, 2}, 4, 100);
    rt::duel(g, {3, 1, 2, 1}, 4, 100);
}

} // namespace

REGISTER_GAME_TEST("Kalooki", kalookiTests);
