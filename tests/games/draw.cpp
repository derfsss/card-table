// Five-Card Draw rule checks, worked out by hand from docs/rules/draw.md.
#include <algorithm>
#include <cstdlib>

#include "cards/table.hpp"
#include "families/poker/poker.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using poker::DrawPosition;

namespace {

enum { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3, kBringIn = 4, kDraw = 5 };
enum { kOptStakes = 0, kOptLength = 1, kOptChips = 2, kOptBetting = 3, kOptForced = 4, kOptOpeners = 5, kOptDrawMax = 6 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

int chipsOf(const Match& m, int seat) {
    for (const SeatTag& t : m.scene(seat, {}).tags)
        if (t.seat == seat) return std::atoi(t.line2.c_str());
    return -1;
}
std::string tagOf(const Match& m, int seat) {
    for (const SeatTag& t : m.scene(seat, {}).tags)
        if (t.seat == seat) return t.line2;
    return "";
}

std::vector<int> raises(const Match& m, int seat) {
    std::vector<int> v;
    for (const Action& a : m.legalActions(seat))
        if (a.type == kRaise) v.push_back(a.args[0]);
    return v;
}

std::string potLabel(const Match& m) {
    for (const Zone& z : m.scene(0, {}).zones)
        if (z.id == 1) return z.label;
    return "";
}

void drawTests() {
    const GameInfo& g = drawInfo();
    CHECK(g.maxSeats == 6 && g.options[kOptBetting].key == "betting" && g.options[kOptBetting].def == 2);
    // Jacks or better needs antes: with blinds it is fixed to "Anything opens".
    CHECK(g.options[kOptOpeners].fixedBy == kOptForced && g.options[kOptOpeners].fixedWhen == 1);

    const std::vector<Card> tens = {C(10, kSpades), C(10, kHearts), C(4, kClubs), C(7, kDiamonds), C(9, kClubs)};
    const std::vector<Card> queens = {C(kQueen, kSpades), C(kQueen, kHearts), C(3, kClubs), C(5, kDiamonds), C(8, kHearts)};
    const std::vector<Card> junk = {C(2, kSpades), C(6, kHearts), C(kJack, kClubs), C(4, kDiamonds), C(kKing, kHearts)};

    // ---- Jacks or better to open; the draw; the big bet after it ------------------------------
    {
        Setup s = testSetup(g, 3, 1);
        s.options[kOptOpeners] = 1;
        DrawPosition p;
        p.hands = {junk, tens, queens};
        p.stock = {C(10, kClubs), C(2, kHearts), C(3, kHearts)};
        auto m = poker::drawAt(s, p);
        CHECK(chipsOf(*m, 0) == 990); // the ante
        // B (left of the dealer) has only Tens: B may not open.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(raises(*m, 1).empty() && m->isLegal({kCheck, 1, {}}));
        CHECK(m->apply({kCheck, 1, {}}));
        CHECK(raises(*m, 2) == std::vector<int>{40}); // Queens open
        CHECK(m->apply({kRaise, 2, {40}}));
        CHECK(m->apply({kFold, 0, {}}));
        CHECK(m->isLegal({kCall, 1, {}})); // calling needs no openers
        CHECK(m->apply({kCall, 1, {}}));
        // The draw: B first, at most three cards.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(!m->isLegal({kCheck, 1, {}}));
        CHECK(!m->isLegal({kDraw, 1, {C(4, kClubs), C(7, kDiamonds), C(9, kClubs), C(10, kSpades)}}));
        CHECK(!m->isLegal({kDraw, 1, {C(2, kSpades)}})); // not B's card
        CHECK(m->apply({kDraw, 1, {C(4, kClubs), C(7, kDiamonds), C(9, kClubs)}}));
        CHECK(tagOf(*m, 1).find("drew 3") != std::string::npos);
        CHECK(m->waitingOn() == std::vector<int>{2});
        CHECK(m->apply({kDraw, 2, {}})); // stands pat
        CHECK(tagOf(*m, 2).find("pat") != std::string::npos);
        // After the draw the big bet, from the dealer's left: B, with three Tens.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(raises(*m, 1) == std::vector<int>{80});
        CHECK(m->apply({kRaise, 1, {80}}) && m->apply({kCall, 2, {}}));
        CHECK(m->pauseText().find("B wins the pot (270) with three Tens") != std::string::npos);
    }

    // ---- Nobody can open: dealt again, everyone antes again, the pot stays --------------------
    {
        Setup s = testSetup(g, 3, 1);
        s.options[kOptOpeners] = 1;
        DrawPosition p;
        p.hands = {junk, tens, {C(9, kSpades), C(9, kHearts), C(3, kClubs), C(5, kDiamonds), C(8, kHearts)}};
        auto m = poker::drawAt(s, p);
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 2, {}}) && m->apply({kCheck, 0, {}}));
        bool said = false;
        for (const LogLine& l : m->log()) said = said || l.text.find("Nobody can open") != std::string::npos;
        CHECK(said);
        CHECK(potLabel(*m) == "Pot 60");
        CHECK(chipsOf(*m, 0) == 980);
        CHECK(m->waitingOn() == std::vector<int>{1});
    }

    // ---- Anything opens (the default): a small pair may bet ---------------------------------
    {
        const Setup s = testSetup(g, 3, 1);
        DrawPosition p;
        p.hands = {junk, tens, queens};
        auto m = poker::drawAt(s, p);
        CHECK(raises(*m, 1) == std::vector<int>{40});
    }

    // ---- Four cards when keeping an Ace (an option) -----------------------------------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptDrawMax] = 1;
        DrawPosition p;
        p.hands = {{C(kAce, kSpades), C(6, kHearts), C(kJack, kClubs), C(4, kDiamonds), C(9, kHearts)}, junk};
        auto m = poker::drawAt(s, p);
        // Heads-up the dealer acts second: B, then A.
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(!m->isLegal({kDraw, 1, {C(2, kSpades), C(6, kHearts), C(kJack, kClubs), C(4, kDiamonds)}})); // keeps a King
        CHECK(m->apply({kDraw, 1, {}}));
        CHECK(m->isLegal({kDraw, 0, {C(6, kHearts), C(kJack, kClubs), C(4, kDiamonds), C(9, kHearts)}}));
        CHECK(!m->isLegal({kDraw, 0, {C(kAce, kSpades), C(kJack, kClubs), C(4, kDiamonds), C(9, kHearts)}}));
    }

    // ---- Blinds instead of antes ------------------------------------------------------------
    {
        Setup s = testSetup(g, 3, 1);
        s.options[kOptForced] = 1;
        DrawPosition p;
        p.hands = {junk, tens, queens};
        auto m = poker::drawAt(s, p);
        CHECK(chipsOf(*m, 0) == 1000 && chipsOf(*m, 1) == 980 && chipsOf(*m, 2) == 960);
        CHECK(m->waitingOn() == std::vector<int>{0}); // left of the big blind
        CHECK(raises(*m, 0) == std::vector<int>{80});
    }

    // ---- The draw by clicking: select cards, then Draw -----------------------------------------
    {
        const Setup s = testSetup(g, 2, 1);
        DrawPosition p;
        p.hands = {junk, tens};
        auto m = poker::drawAt(s, p);
        CHECK(m->apply({kCheck, 1, {}}) && m->apply({kCheck, 0, {}}));
        std::vector<Pick> sel;
        CHECK(!m->pick(1, sel, {Pick::CardPick, kZoneHand, 0, -1}).act);
        CHECK(!m->pick(1, sel, {Pick::CardPick, kZoneHand, 1, -1}).act);
        bool button = false;
        for (const Button& b : m->scene(1, sel).buttons) button = button || (b.id == poker::kBtnDraw && b.label == "Draw 2");
        CHECK(button);
        const PickResult r = m->pick(1, sel, {Pick::ButtonPick, -1, -1, poker::kBtnDraw});
        CHECK(r.act && r.action.type == kDraw && r.action.args.size() == 2 && m->isLegal(r.action));
    }
}

} // namespace

REGISTER_GAME_TEST("Five-Card Draw", drawTests);
