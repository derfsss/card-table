// Texas Hold'em rule checks, worked out by hand from docs/rules/holdem.md.
#include <algorithm>
#include <cstdlib>

#include "cards/table.hpp"
#include "families/chips/chips.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using chips::HoldemPosition;

namespace {

enum { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3 };
enum { kOptBlinds = 0, kOptLength = 1, kOptChips = 2 };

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
    return chips::holdemAt(s, p);
}

bool hasRaise(const Match& m, int seat) {
    for (const Action& a : m.legalActions(seat))
        if (a.type == kRaise) return true;
    return false;
}

void holdemTests() {
    const GameInfo& g = holdemInfo();
    const std::vector<Card> dryBoard = {C(2, kClubs), C(7, kDiamonds), C(9, kSpades), C(3, kHearts), C(kJack, kClubs)};

    // ---- Heads-up: the dealer posts the small blind and acts first before the flop --
    {
        const Setup s = testSetup(g, 2, 1);
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}}, dryBoard, 0);
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(chipsOf(*m, 0) == 990 && chipsOf(*m, 1) == 980);
        CHECK(!m->isLegal({kCheck, 0, {}})); // 10 to call
        CHECK(m->apply({kCall, 0, {}}));
        // The big blind has the option: check or raise, but not fold for free.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(!m->isLegal({kFold, 1, {}}) && m->isLegal({kCheck, 1, {}}) && hasRaise(*m, 1));
        // The prompt names the buttons: a raise (a bet is already in), not a bet.
        const Scene bb = m->scene(1, {});
        CHECK(bb.prompt == "Nothing to call. Check or raise?");
        for (const Button& b : bb.buttons) CHECK(b.label.find(':') == std::string::npos);
        CHECK(m->apply({kCheck, 1, {}}));
        // After the flop the player who is not the dealer acts first.
        CHECK(m->waitingOn() == std::vector<int>{1});
        const Scene sc = m->scene(0, {});
        for (const Zone& z : sc.zones)
            if (z.id == 1) CHECK(z.cards.size() == 3 && z.label == "Pot 40" && z.x == kScreenW / 2 - (3 * kCardW + 2 * 6) / 2);
        // Seat 0 sees its own Aces, not seat 1's Kings.
        for (const Zone& z : sc.zones)
            if (z.id == kZoneOpponent + 1)
                for (const SceneCard& c : z.cards) CHECK(!c.up && c.card == kNoCard);
    }

    // ---- Minimum raises, and an all-in for less that doesn't reopen the betting -------
    {
        const Setup s = testSetup(g, 3, 1);
        // Dealer A; B small blind, C big blind with only 70 chips. A acts first.
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)},
                          {C(kQueen, kSpades), C(kQueen, kHearts)}},
                      dryBoard, 0, {1000, 1000, 70});
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(!m->isLegal({kRaise, 0, {39}})); // the minimum raise is another 20
        CHECK(m->isLegal({kRaise, 0, {40}}));
        CHECK(m->apply({kRaise, 0, {60}})); // a raise of 40
        CHECK(!m->isLegal({kRaise, 1, {90}}) && m->isLegal({kRaise, 1, {100}}));
        CHECK(m->apply({kCall, 1, {}}));
        // C goes all in for 70: a raise of only 10, so A and B may just call or fold.
        CHECK(m->apply({kRaise, 2, {70}}));
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(!hasRaise(*m, 0) && !m->isLegal({kRaise, 0, {200}}));
        CHECK(m->scene(0, {}).prompt == "10 to call. Fold or call?"); // no raise offered, none named
        CHECK(m->isLegal({kCall, 0, {}}));
        CHECK(m->apply({kCall, 0, {}}) && m->apply({kCall, 1, {}}));
        // On the flop A and B bet on; C is all in.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->isLegal({kRaise, 1, {20}}) && !m->isLegal({kRaise, 1, {19}})); // a bet of at least the big blind
    }

    // ---- Side pots ---------------------------------------------------------------
    {
        const Setup s = testSetup(g, 3, 1);
        // A (100 chips) has Aces, B (300) Kings, C (300) Queens. All in before the flop.
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)},
                          {C(kQueen, kSpades), C(kQueen, kHearts)}},
                      dryBoard, 0, {100, 300, 300});
        CHECK(m->apply({kRaise, 0, {100}}));
        CHECK(m->apply({kRaise, 1, {300}}));
        CHECK(m->apply({kCall, 2, {}}));
        // A wins the main pot (3 x 100), B the side pot (2 x 200); C is out.
        // The next hand has begun: B deals and posts the small blind (10), A the big blind (20).
        CHECK(chipsOf(*m, 0) == 300 - 20);
        CHECK(chipsOf(*m, 1) == 400 - 10);
        CHECK(pauseAll(*m).find("A wins the main pot (300) with a pair of Aces") != std::string::npos);
        CHECK(pauseAll(*m).find("B wins side pot 1 (400) with a pair of Kings") != std::string::npos);
        CHECK(pauseAll(*m).find("C is out") != std::string::npos);
        CHECK(m->seatOut(2) && !m->seatOut(0) && !m->seatOut(1)); // C never plays again
        CHECK(!m->over());
        CHECK(m->standings().back() == 2);
    }

    // ---- Hand ranks at the showdown ---------------------------------------------------
    {
        const Setup s = testSetup(g, 2, 1);
        auto showdown = [&](std::vector<Card> a, std::vector<Card> b, std::vector<Card> board) {
            auto m = deal(s, {a, b}, board, 0);
            m->keepTables(true); // as the table screen does
            m->apply({kRaise, 0, {1000}});
            m->apply({kCall, 1, {}});
            // The box shows over the finished hand, not the next one dealt.
            CHECK(m->pauseTable() && sceneText(m->pauseTable()->scene(0, {})) != sceneText(m->scene(0, {})));
            return std::string(pauseAll(*m));
        };
        // A wheel (Ace low) beats three of a kind.
        std::string t = showdown({C(kAce, kClubs), C(4, kDiamonds)}, {C(9, kClubs), C(9, kHearts)},
                                 {C(2, kSpades), C(3, kHearts), C(5, kClubs), C(9, kDiamonds), C(kKing, kSpades)});
        CHECK(t.find("A wins the pot (2000) with a straight to the Five") != std::string::npos);
        // Rows: the five that play, own cards first, each group with the cards that make the
        // hand first (a wheel's Ace last), then the rest; how many own and board cards play.
        CHECK(t.find("A: [4D AC 5C 3H 2S] KS 9D - a straight to the Five (2+3) *") != std::string::npos);
        CHECK(t.find("B: [9C 9H 9D KS 5C] 3H 2S - three Nines (2+3)\n") != std::string::npos);
        CHECK(t.find("Board") == std::string::npos);
        // A flush beats a straight; a full house beats a flush.
        t = showdown({C(kAce, kHearts), C(2, kHearts)}, {C(8, kClubs), C(9, kClubs)},
                     {C(5, kHearts), C(6, kHearts), C(7, kDiamonds), C(kKing, kHearts), C(kQueen, kSpades)});
        CHECK(t.find("A wins the pot (2000) with a flush, Ace high") != std::string::npos);
        t = showdown({C(kAce, kHearts), C(2, kHearts)}, {C(kKing, kClubs), C(kKing, kDiamonds)},
                     {C(5, kHearts), C(6, kHearts), C(kKing, kSpades), C(kQueen, kHearts), C(5, kSpades)});
        CHECK(t.find("B wins the pot (2000) with a full house, Kings full of Fives") != std::string::npos);
        // The kicker decides equal pairs; the board's best hand splits the pot.
        t = showdown({C(kAce, kHearts), C(kQueen, kClubs)}, {C(kAce, kSpades), C(kJack, kClubs)},
                     {C(kAce, kDiamonds), C(7, kHearts), C(4, kSpades), C(3, kClubs), C(2, kDiamonds)});
        CHECK(t.find("A wins the pot (2000) with a pair of Aces") != std::string::npos);
        // Equal pairs: every card that plays is lit, kickers too.
        CHECK(t.find("A: [AH QC AD 7H 4S] 3C 2D - a pair of Aces (2+3) *") != std::string::npos);
        CHECK(t.find("B: [AS JC AD 7H 4S] 3C 2D - a pair of Aces (2+3)\n") != std::string::npos);
        t = showdown({C(2, kHearts), C(3, kClubs)}, {C(4, kSpades), C(5, kClubs)},
                     {C(kAce, kSpades), C(kKing, kSpades), C(kQueen, kSpades), C(kJack, kSpades), C(10, kSpades)});
        // Winners are named from the dealer's left.
        CHECK(t.find("B and A split the pot (2000) with a royal flush") != std::string::npos);
        CHECK(t.find("A: [AS KS QS JS 10S] 3C 2H - a royal flush (0+5) *") != std::string::npos);

    }

    // ---- Folding: the last player in takes the pot; the game ends with all the chips --
    {
        const Setup s = testSetup(g, 2, 1);
        auto m = deal(s, {{C(7, kSpades), C(2, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}}, dryBoard, 0);
        CHECK(m->apply({kFold, 0, {}}));
        CHECK(pauseAll(*m).find("B wins the pot of 30") != std::string::npos);
        // Next hand: the button moves to B, who posts the small blind and acts first.
        CHECK(chipsOf(*m, 0) == 970 && chipsOf(*m, 1) == 1000);
        CHECK(m->waitingOn() == std::vector<int>{1});
        auto e = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}}, dryBoard, 0,
                      {1000, 1000});
        CHECK(e->apply({kRaise, 0, {1000}}) && e->apply({kCall, 1, {}}));
        CHECK(e->over());
        CHECK(e->standings() == (std::vector<int>{0, 1}));
        CHECK(e->resultText() == "A wins with 2000 chips! Everyone else is out of chips.");
        // The result box: chips, or the hand a player went out on.
        // The showdown row: the five that play lit, own cards first, and how many of each.
        bool rowA = false;
        for (const PauseRow& r : e->pauseRows())
            if (r.name == "A") {
                rowA = true;
                CHECK(r.lit == (std::vector<Card>{C(kAce, kSpades), C(kAce, kHearts), C(kJack, kClubs), C(9, kSpades), C(7, kDiamonds)}));
                CHECK(r.rest == (std::vector<Card>{C(3, kHearts), C(2, kClubs)}));
                CHECK(r.text == "a pair of Aces (2+3)");
            }
        CHECK(rowA);
        const auto lines = e->resultLines();

        CHECK(lines.size() == 2 && lines[0].score == "2000 chips" && lines[1].score == "out in hand 1");
    }

    // ---- The Betting option (added last, so old saves still load) ----------------------
    {
        CHECK(g.options.size() == 4 && g.options[3].key == "betting" && g.options[3].def == 0);
        Setup s = testSetup(g, 2, 1);
        s.options[3] = 2; // fixed limit: 20 before the flop and on it, 40 on the turn and river
        auto m = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}}, dryBoard, 0);
        CHECK(m->isLegal({kRaise, 0, {40}}) && !m->isLegal({kRaise, 0, {60}}) && !m->isLegal({kRaise, 0, {1000}}));
        CHECK(m->apply({kCall, 0, {}}) && m->apply({kCheck, 1, {}}));
        CHECK(m->isLegal({kRaise, 1, {20}}) && !m->isLegal({kRaise, 1, {40}}));
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        CHECK(m->isLegal({kRaise, 1, {40}}) && !m->isLegal({kRaise, 1, {20}}));
        s.options[3] = 1; // pot limit: the dealer may raise to at most 20 + 30 + 10
        auto p = deal(s, {{C(kAce, kSpades), C(kAce, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}}, dryBoard, 0);
        CHECK(p->isLegal({kRaise, 0, {60}}) && !p->isLegal({kRaise, 0, {61}}));
        // A save from before the option (three options) still loads, as no limit.
        Setup old = testSetup(g, 3, 9);
        old.options.resize(3);
        auto o = createMatch(old);
        const Action last = o->legalActions(o->waitingOn()[0]).back();
        CHECK(last.type == kRaise && last.args[0] == 1000); // all in: no limit
        CHECK(o->apply(last));
        auto back = loadMatch(saveMatch(*o));
        CHECK(back && saveMatch(*back) == saveMatch(*o));
    }

    // ---- Rising blinds and a set number of hands ------------------------------------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptBlinds] = 2;  // double every 5 hands
        s.options[kOptLength] = 1;  // 20 hands
        HoldemPosition p;
        p.holes = {{C(7, kSpades), C(2, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts)}};
        p.board = dryBoard;
        p.hand = 6;
        auto m = chips::holdemAt(s, p);
        CHECK(chipsOf(*m, 0) == 980 && chipsOf(*m, 1) == 960); // blinds 20 and 40
        int guard = 0;
        while (!m->over() && ++guard < 2000) {
            const int w = m->waitingOn()[0];
            const auto legal = m->legalActions(w);
            CHECK(m->apply(legal[0].type == kFold ? Action{kCall, w, {}} : legal[0]));
        }
        CHECK(m->over());
        CHECK(pauseAll(*m).find("Hand 20") != std::string::npos || chipsOf(*m, 0) == 0 || chipsOf(*m, 1) == 0);
    }
}

} // namespace

REGISTER_GAME_TEST("Texas Hold'em", holdemTests);
