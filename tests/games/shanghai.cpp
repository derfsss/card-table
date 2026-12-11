// Shanghai Rummy rule checks (docs/rules/shanghai.md), worked out by hand.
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

// The last seat deals, so seat 0 plays first.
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

// Draws from the stock, every other player declining to buy the discard.
bool drawStock(Match& m, int seat) {
    if (!m.apply({kDraw, seat, {}})) return false;
    for (int guard = 0; guard < 10 && m.waitingOn()[0] != seat; ++guard)
        if (!m.apply({kPass, m.waitingOn()[0], {}})) return false;
    return m.waitingOn()[0] == seat;
}

void shanghaiTests() {
    const GameInfo& g = shanghaiInfo();
    const auto filler = H({"3C", "4C", "6C", "7C", "8C", "3D", "4D", "6D", "8D", "10C", "QC", "QD", "3S", "4S", "6S",
                           "7S", "8S", "10S", "QS", "3H", "4H", "7H", "8H", "10H", "QH", "JC", "JD", "JS", "JH", "6H"});
    const std::vector<Card> small = H({"2C", "3C"}), small2 = H({"2D", "3D"});

    // ---- Deal 3: two runs. Aces, jokers, runs that would join ----
    {
        const auto h0 = H({"AD", "2D", "3D", "4D", "JS", "QS", "KS", "AS", "5H", "Jo", "7H", "8H", "9H", "10H", "JH", "QH"});
        auto m = makeShanghaiTest(testSetup(g, 3, 1), deal(2, {h0, small, small2}, H({"9C"}), filler));
        CHECK(drawStock(*m, 0));
        // Aces are high only: A-2-3-4 is no run; J-Q-K-A is.
        CHECK(!m->isLegal(goDown(0, {{true, 1, {"AD", "2D", "3D", "4D"}}, {true, 11, {"JS", "QS", "KS", "AS"}}})));
        CHECK(m->isLegal(goDown(0, {{true, 5, {"5H", "Jo", "7H", "8H"}}, {true, 11, {"JS", "QS", "KS", "AS"}}})));
        // Two runs of one suit may not join up: 5-8 and 9-Q of hearts would
        // (the drawn card is the 6H); 4-7 and 9-Q leave a gap.
        CHECK(!m->isLegal(goDown(0, {{true, 5, {"5H", "Jo", "7H", "8H"}}, {true, 9, {"9H", "10H", "JH", "QH"}}})));
        CHECK(m->isLegal(goDown(0, {{true, 4, {"Jo", "5H", "6H", "7H"}}, {true, 9, {"9H", "10H", "JH", "QH"}}})));
        // Aces high or low (option).
        Setup s = testSetup(g, 3, 1);
        s.options[0] = 1;
        auto m2 = makeShanghaiTest(s, deal(2, {h0, small, small2}, H({"9C"}), filler));
        CHECK(drawStock(*m2, 0));
        CHECK(m2->isLegal(goDown(0, {{true, 1, {"AD", "2D", "3D", "4D"}}, {true, 11, {"JS", "QS", "KS", "AS"}}})));
    }
    // One joker in a meld at most.
    {
        const auto h0 = H({"5H", "Jo", "7H", "Jo", "KC", "KD", "2S", "2D", "2H"});
        auto m = makeShanghaiTest(testSetup(g, 3, 1), deal(1, {h0, small, small2}, H({"9C"}), filler));
        CHECK(drawStock(*m, 0));
        // Deal 2: a set and a run.
        CHECK(!m->isLegal(goDown(0, {{true, 5, {"5H", "Jo", "7H", "Jo"}}, {false, 13, {"KC", "KD", "Jo"}}})));
        CHECK(!m->isLegal(goDown(0, {{false, 13, {"KC", "KD", "Jo", "Jo"}}, {true, 5, {"5H", "Jo", "7H", "8H"}}})));
        const Action ok = goDown(0, {{false, 13, {"KC", "KD", "Jo"}}, {false, 2, {"2S", "2D", "2H"}}});
        CHECK(!m->isLegal(ok)); // two sets is not this contract
    }
    // Two sets of one rank are refused (deal 1: two sets).
    {
        const auto h0 = H({"5C", "5D", "5H", "5S", "5C", "5D", "9S", "9D", "9H", "KC", "2S"});
        auto m = makeShanghaiTest(testSetup(g, 3, 1), deal(0, {h0, small, small2}, H({"9C"}), filler));
        CHECK(drawStock(*m, 0));
        CHECK(!m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 5, {"5S", "5C", "5D"}}})));
        CHECK(m->isLegal(goDown(0, {{false, 5, {"5C", "5D", "5H", "5S", "5C", "5D"}}, {false, 9, {"9S", "9D", "9H"}}})));
        // Laying off in the same turn, on either end of a run or on a set.
        CHECK(m->apply(goDown(0, {{false, 5, {"5C", "5D", "5H"}}, {false, 9, {"9S", "9D", "9H"}}})));
        CHECK(m->isLegal({kLayoff, 0, {0, C("5S"), 5}}));
        CHECK(!m->isLegal({kLayoff, 0, {1, C("5S"), 9}}));
        CHECK(m->apply({kLayoff, 0, {0, C("5S"), 5}}));
        CHECK(testMeld(*m, 0).size() == 4);
        // Once down you may still take the discard in turn.
        CHECK(m->apply({kDiscard, 0, {C("2S")}}));
        CHECK(drawStock(*m, 1));
        CHECK(m->apply({kDiscard, 1, {C("2C")}}));
        CHECK(drawStock(*m, 2));
        CHECK(m->apply({kDiscard, 2, {C("2D")}}));
        CHECK(m->isLegal({kTake, 0, {}}));
    }

    // ---- Buying: the discard plus two stock cards, twice a deal ----
    {
        auto m = makeShanghaiTest(testSetup(g, 4, 1),
                                  deal(0, {H({"5C", "5D", "6H", "9S", "9D", "8H", "KC", "KD", "2S", "3S", "4S"}),
                                           H({"5S", "6D", "7S", "8D", "9C", "10D", "JD", "QS", "KH", "2H", "3H"}),
                                           H({"2H", "3H", "4S", "5S", "AC", "AD", "AH", "10C", "QS", "JC", "JD"}),
                                           H({"2C", "3C", "4C", "5C", "6C", "7C", "8C", "9C", "10C", "JC", "QC"})},
                                      H({"7D"}), filler));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->apply({kPass, 1, {}}));
        CHECK(m->apply({kBuy, 2, {}}));
        CHECK(testHandSize(*m, 2) == 14); // 11 + the 7D + two from the stock
        CHECK(testHandSize(*m, 0) == 12);
        CHECK(m->waitingOn() == std::vector<int>{0});
        // Seat 2 buys whenever it can: twice in all.
        CHECK(m->apply({kDiscard, 0, {C("2S")}}));
        int buys = 1;
        for (int guard = 0; guard < 40 && testDeal(*m) == 0; ++guard) {
            const int who = m->waitingOn()[0];
            const auto legal = m->legalActions(who);
            bool buying = false;
            for (const Action& a : legal) buying = buying || a.type == kBuy;
            if (buying) {
                if (who == 2) ++buys;
                CHECK(m->apply({who == 2 ? kBuy : kPass, who, {}}));
                continue;
            }
            bool done = false;
            for (const Action& a : legal)
                if (!done && (a.type == kDraw || a.type == kDiscard)) done = m->apply(a);
        }
        CHECK(buys == 2);
        CHECK(testHandSize(*m, 2) == 17);
    }
    // One card with a buy, three buys (options).
    {
        Setup s = testSetup(g, 3, 1);
        s.options[1] = 1;
        auto m = makeShanghaiTest(s, deal(0, {H({"5C", "5D"}), H({"6D", "7S"}), H({"8C", "9C"})}, H({"7D"}), filler));
        CHECK(m->apply({kDraw, 0, {}}));
        CHECK(m->apply({kBuy, 1, {}}));
        CHECK(testHandSize(*m, 1) == 4);
    }

    // ---- The last deal: three runs, every card at once, no discard ----
    {
        const auto h0 = H({"5H", "6H", "7H", "8H", "9S", "10S", "JS", "QS", "2D", "3D", "4D"});
        const auto h1 = H({"2C", "8D", "AS", "Jo"});
        auto m = makeShanghaiTest(testSetup(g, 3, 1), deal(6, {h0, h1, small2}, H({"9C"}), H({"KC", "5D"})));
        CHECK(drawStock(*m, 0)); // the 5D
        const Action all = goDown(0, {{true, 5, {"5H", "6H", "7H", "8H"}}, {true, 9, {"9S", "10S", "JS", "QS"}},
                                      {true, 2, {"2D", "3D", "4D", "5D"}}});
        CHECK(m->isLegal(all));
        // Leaving a card to discard is not allowed in the last deal.
        CHECK(!m->isLegal(goDown(0, {{true, 5, {"5H", "6H", "7H", "8H"}}, {true, 9, {"9S", "10S", "JS", "QS"}},
                                     {true, 2, {"2D", "3D", "4D"}}})));
        CHECK(m->apply(all));
        CHECK(m->over());
        // Seat 1: 2 is 5, 8 is 10, ace 20, joker 50: 85. Seat 2: 2D 3D: 10.
        CHECK(testScore(*m, 1) == 85);
        CHECK(testScore(*m, 2) == 10);
        CHECK(testScore(*m, 0) == 0);
    }
    // ... and as an ordinary deal (option): the go-down may leave cards.
    {
        Setup s = testSetup(g, 3, 1);
        s.options[3] = 1;
        s.options[4] = 1; // Contract Rummy values
        const auto h0 = H({"5H", "6H", "7H", "8H", "9S", "10S", "JS", "QS", "2D", "3D", "4D", "KH"});
        auto m = makeShanghaiTest(s, deal(6, {h0, H({"2C", "8D", "AS", "Jo"}), small2}, H({"9C"}), H({"KC", "5D"})));
        CHECK(drawStock(*m, 0));
        CHECK(m->apply(goDown(0, {{true, 5, {"5H", "6H", "7H", "8H"}}, {true, 9, {"9S", "10S", "JS", "QS"}},
                                  {true, 2, {"2D", "3D", "4D", "5D"}}})));
        CHECK(!m->over());
        CHECK(m->apply({kDiscard, 0, {C("KH")}}));
        CHECK(m->over());
        // Contract Rummy values: 2 + 8 + ace 15 + joker 15 = 40; 2 + 3 = 5.
        CHECK(testScore(*m, 1) == 40);
        CHECK(testScore(*m, 2) == 5);
    }

    // ---- What the screen shows ----
    {
        // Eight players: the set and run line stays in the sidebar.
        auto m8 = createMatch(testSetup(g, 8, 1));
        bool def = false;
        for (const auto& l : m8->scene(0, {}).sidebar) def = def || l == "Set: 3+ of a rank; run: 4+ in a row, one suit";
        CHECK(def);
        // Not down, nothing that makes the contract: the prompt says what to do.
        auto m = makeShanghaiTest(testSetup(g, 3, 1), deal(0, {H({"5C", "7D", "9H"}), small, small2}, H({"9C"}), filler));
        CHECK(drawStock(*m, 0));
        CHECK(m->scene(0, {}).prompt == "You can't make the contract (two sets) yet: select one card, then Discard.");
        CHECK(m->scene(0, {{Pick::CardPick, kZoneHand, 0, -1}}).prompt.find("Press Discard") == 0);
        // The last deal ends the game: the result in words, the scores.
        const auto h0 = H({"5H", "6H", "7H", "8H", "9S", "10S", "JS", "QS", "2D", "3D", "4D"});
        auto e = makeShanghaiTest(testSetup(g, 3, 1), deal(6, {h0, H({"2C", "8D", "AS", "Jo"}), small2}, H({"9C"}),
                                                           H({"KC", "5D"})));
        e->keepTables(true);
        CHECK(drawStock(*e, 0));
        CHECK(e->apply(goDown(0, {{true, 5, {"5H", "6H", "7H", "8H"}}, {true, 9, {"9S", "10S", "JS", "QS"}},
                                  {true, 2, {"2D", "3D", "4D", "5D"}}})));
        CHECK(e->over());
        CHECK(e->resultText() == "A wins with the fewest penalty points (0).");
        CHECK(e->resultLines().size() == 3 && e->resultLines()[2].score == "85 points");
        CHECK(e->pauseText().find("B: 4 cards left, +85  (total 85)") != std::string::npos);
        CHECK(e->pauseTable() && !e->pauseTable()->log().empty());
    }

    // Deals for the tutorial (RUMMY_SEEDS=1): seat 0 plays first and can go down soon.
    if (std::getenv("RUMMY_SEEDS"))
        for (std::uint64_t seed = 1; seed < 200; ++seed) {
            auto m = createMatch(testSetup(g, g.defSeats, seed));
            if (m->waitingOn()[0] != 0) continue;
            tabletop::Rng ai(seed), hide(seed + 1);
            int turns = 0;
            while (!testDown(*m, 0) && testDeal(*m) == 0 && turns < 200) {
                const int who = m->waitingOn()[0];
                auto h = m->hiddenCopy(who, hide);
                m->apply(h->aiAction(who, 2, ai));
                ++turns;
            }
            if (testDown(*m, 0) && turns < 40)
                std::printf("  shanghai seed %llu: down after %d actions\n", (unsigned long long)seed, turns);
        }

    rt::duel(g, {3, 2, 2, 2}, 4, 100);
    rt::duel(g, {3, 1, 2, 1}, 4, 100);
}

} // namespace

REGISTER_GAME_TEST("Shanghai Rummy", shanghaiTests);
