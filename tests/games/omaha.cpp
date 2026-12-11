// Omaha rule checks, worked out by hand from docs/rules/omaha.md.
#include <algorithm>
#include <cstdlib>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "families/poker/poker.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using chips::HoldemPosition;

namespace {

enum { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3 };
enum { kOptBlinds = 0, kOptLength = 1, kOptChips = 2, kOptBetting = 3 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

int chipsOf(const Match& m, int seat) {
    for (const SeatTag& t : m.scene(seat, {}).tags)
        if (t.seat == seat) return std::atoi(t.line2.c_str());
    return -1;
}

std::unique_ptr<Match> deal(const Setup& s, std::vector<std::vector<Card>> holes, std::vector<Card> board, int dealer,
                            std::vector<int> chipsAt = {}) {
    HoldemPosition p;
    p.holes = std::move(holes);
    p.board = std::move(board);
    p.dealer = dealer;
    p.chips = std::move(chipsAt);
    return poker::omahaAt(s, p);
}

std::vector<int> raises(const Match& m, int seat) {
    std::vector<int> v;
    for (const Action& a : m.legalActions(seat))
        if (a.type == kRaise) v.push_back(a.args[0]);
    return v;
}

void omahaTests() {
    const GameInfo& g = omahaInfo();
    CHECK(g.options.size() == 4 && g.options[kOptBetting].key == "betting" && g.options[kOptBetting].def == 1);

    // ---- Exactly two hole cards: one Heart in the hand makes no flush --------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptBetting] = 0; // no limit, to get all in at once
        auto showdown = [&](std::vector<Card> a, std::vector<Card> b, std::vector<Card> board) {
            auto m = deal(s, {a, b}, board, 0);
            CHECK(m->apply({kRaise, 0, {1000}}));
            CHECK(m->apply({kCall, 1, {}}));
            return std::string(pauseAll(*m));
        };
        std::string t = showdown({C(kAce, kHearts), C(2, kClubs), C(2, kDiamonds), C(7, kSpades)},
                                 {C(kKing, kSpades), C(kKing, kClubs), C(4, kSpades), C(5, kDiamonds)},
                                 {C(kKing, kHearts), C(kQueen, kHearts), C(9, kHearts), C(4, kHearts), C(8, kClubs)});
        CHECK(t.find("A: ") != std::string::npos && t.find("a pair of Twos") != std::string::npos);
        CHECK(t.find("B wins the pot (2000) with three Kings") != std::string::npos);
        // Four to a straight on the board need three of them and two of yours.
        t = showdown({C(kAce, kHearts), C(3, kClubs), C(4, kDiamonds), C(5, kSpades)},
                     {C(7, kClubs), C(4, kHearts), C(2, kClubs), C(2, kDiamonds)},
                     {C(10, kSpades), C(kJack, kDiamonds), C(kQueen, kClubs), C(kKing, kHearts), C(2, kSpades)});
        CHECK(t.find("B wins the pot (2000) with three Twos") != std::string::npos);
        // ...and two of yours that fit make it.
        t = showdown({C(kAce, kHearts), C(10, kHearts), C(4, kDiamonds), C(5, kSpades)},
                     {C(9, kClubs), C(8, kDiamonds), C(2, kClubs), C(2, kDiamonds)},
                     {C(10, kSpades), C(kJack, kDiamonds), C(kQueen, kClubs), C(kKing, kHearts), C(2, kSpades)});
        CHECK(t.find("A wins the pot (2000) with a straight to the Ace") != std::string::npos);
        // The row: two own cards first, then three from the board, all five lit; then the rest.
        auto m = deal(s, {{C(kAce, kHearts), C(10, kHearts), C(4, kDiamonds), C(5, kSpades)},
                          {C(9, kClubs), C(8, kDiamonds), C(2, kClubs), C(2, kDiamonds)}},
                      {C(10, kSpades), C(kJack, kDiamonds), C(kQueen, kClubs), C(kKing, kHearts), C(2, kSpades)}, 0);
        CHECK(m->apply({kRaise, 0, {1000}}) && m->apply({kCall, 1, {}}));
        bool rowA = false;
        for (const PauseRow& r : m->pauseRows())
            if (r.name == "A") {
                rowA = true;
                CHECK(r.lit == (std::vector<Card>{C(kAce, kHearts), C(10, kHearts), C(kKing, kHearts), C(kQueen, kClubs),
                                                  C(kJack, kDiamonds)}));
                CHECK(r.rest == (std::vector<Card>{C(5, kSpades), C(4, kDiamonds), C(10, kSpades), C(2, kSpades)}));
                CHECK(r.text == "a straight to the Ace"); // always 2 + 3: said once, in the head
            }
        CHECK(rowA && m->pauseText().find("two of the player's own first") != std::string::npos);
    }


    // ---- Pot limit: a raise is at most the pot, counting the call ---------------------
    {
        const Setup s = testSetup(g, 2, 1);
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts), C(kKing, kSpades), C(kKing, kHearts)},
                          {C(7, kSpades), C(2, kHearts), C(9, kClubs), C(4, kDiamonds)}},
                      {C(2, kClubs), C(7, kDiamonds), C(9, kSpades), C(3, kHearts), C(kJack, kClubs)}, 0);
        // The dealer (small blind, 10) acts first: 10 to call, pot 30, so at most 20 + 30 + 10 = 60.
        CHECK(raises(*m, 0) == (std::vector<int>{40, 60}));
        CHECK(m->isLegal({kRaise, 0, {55}}) && !m->isLegal({kRaise, 0, {61}}) && !m->isLegal({kRaise, 0, {1000}}));
        CHECK(!m->isLegal({kRaise, 0, {39}}));
        CHECK(m->apply({kRaise, 0, {60}}));
        // Now 40 to call into a pot of 80: at most 60 + 80 + 40 = 180.
        CHECK(raises(*m, 1).back() == 180 && !m->isLegal({kRaise, 1, {181}}));
        CHECK(m->apply({kCall, 1, {}}));
        // On the flop the pot is 120: a bet of 20 to 120.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(raises(*m, 1).front() == 20 && raises(*m, 1).back() == 120 && !m->isLegal({kRaise, 1, {121}}));
        bool potLabel = false;
        for (const Button& b : m->scene(1, {}).buttons) potLabel = potLabel || b.label == "Pot 120";
        CHECK(potLabel);
    }

    // ---- Fixed limit: set bets, at most a bet and three raises a round ------------------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptBetting] = 2;
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts), C(kKing, kSpades), C(kKing, kHearts)},
                          {C(kAce, kClubs), C(kAce, kDiamonds), C(kKing, kClubs), C(kKing, kDiamonds)}},
                      {C(2, kClubs), C(7, kDiamonds), C(9, kSpades), C(3, kHearts), C(kJack, kClubs)}, 0);
        CHECK(raises(*m, 0) == std::vector<int>{40});
        CHECK(m->apply({kRaise, 0, {40}}) && m->apply({kRaise, 1, {60}}) && m->apply({kRaise, 0, {80}}));
        CHECK(raises(*m, 1).empty()); // the big blind, then three raises: capped
        CHECK(m->apply({kCall, 1, {}}));
        CHECK(raises(*m, 1) == std::vector<int>{20}); // the flop: the small bet
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        CHECK(raises(*m, 1) == std::vector<int>{40}); // the turn: the big bet
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        // Equal hands share the pot of 160.
        CHECK(pauseAll(*m).find("split the pot (160)") != std::string::npos);
        CHECK(chipsOf(*m, 0) + chipsOf(*m, 1) == 2000 - 30);
    }

    // ---- Eight players: everyone gets four cards, and nobody sees another's -----------------
    {
        const Setup s = testSetup(g, 8, 5);
        auto m = createMatch(s);
        const Scene sc = m->scene(3, {});
        int mine = 0, others = 0;
        for (const Zone& z : sc.zones) {
            if (z.id == kZoneHand) mine = static_cast<int>(z.cards.size());
            if (z.id >= kZoneOpponent && z.id < kZoneOpponent + 8) {
                CHECK(z.cards.size() == 4);
                for (const SceneCard& c : z.cards) CHECK(!c.up && c.card == kNoCard);
                ++others;
            }
        }
        CHECK(mine == 4 && others == 7);
    }
}

} // namespace

REGISTER_GAME_TEST("Omaha", omahaTests);
