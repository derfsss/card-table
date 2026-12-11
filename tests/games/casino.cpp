// Casino rule checks, worked out by hand from docs/rules/casino.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using family::Position;

namespace {

enum { kTrail = 0, kCapture = 1, kBuild = 2 };
enum { kOptVariant = 0, kOptSweeps = 1, kOptTarget = 2, kOptPartners = 3 };
enum { kZoneStock = 1, kZoneItem = 100 };
enum { kBtnTake = 1, kBtnTrail = 2, kBtnBuild = 10 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

std::vector<Card> handOf(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) {
            std::vector<Card> v;
            for (const SceneCard& c : z.cards) v.push_back(c.card);
            return v;
        }
    return {};
}
int tableItems(const Match& m) {
    int k = 0;
    for (const Zone& z : m.scene(-1, {}).zones) k += z.id >= kZoneItem && z.id < kZoneItem + 100;
    return k;
}
int indexIn(const std::vector<Card>& v, Card c) { return static_cast<int>(std::find(v.begin(), v.end(), c) - v.begin()); }

void casinoTests() {
    const GameInfo& g = casinoInfo();
    Setup s = testSetup(g, 2, 1);

    // ---- The deal: four each and four on the table --------------------------
    {
        auto m = createMatch(s);
        CHECK(handOf(*m, 0).size() == 4 && handOf(*m, 1).size() == 4);
        CHECK(tableItems(*m) == 4);
        CHECK(m->waitingOn() == std::vector<int>{0});
    }

    Position p;
    p.hands = {{C(8, kClubs), C(8, kHearts), C(3, kDiamonds), C(kKing, kSpades)},
               {C(2, kClubs), C(10, kHearts), C(4, kHearts), C(kQueen, kClubs)}};
    p.table = {C(5, kSpades), C(3, kHearts), C(10, kDiamonds), C(kKing, kHearts), C(kKing, kDiamonds)};
    p.stock = {C(9, kClubs), C(9, kSpades)};
    auto m = family::casinoAt(s, p);

    // ---- Capturing ---------------------------------------------------------------
    CHECK(m->isLegal({kCapture, 0, {C(8, kClubs), C(5, kSpades), C(3, kHearts)}})); // 5 + 3
    CHECK(!m->isLegal({kCapture, 0, {C(8, kClubs), C(5, kSpades)}}));
    CHECK(m->isLegal({kCapture, 0, {C(kKing, kSpades), C(kKing, kHearts)}}));
    CHECK(!m->isLegal({kCapture, 0, {C(kKing, kSpades), C(kKing, kHearts), C(kKing, kDiamonds)}})); // one court only
    CHECK(!m->isLegal({kCapture, 0, {C(3, kDiamonds), C(kKing, kHearts)}}));
    CHECK(m->isLegal({kTrail, 0, {C(3, kDiamonds)}}));   // trailing is allowed even when a capture is possible

    // ---- Building ----------------------------------------------------------------
    CHECK(m->isLegal({kBuild, 0, {C(3, kDiamonds), 8, C(5, kSpades)}}));  // holds an 8
    CHECK(!m->isLegal({kBuild, 0, {C(3, kDiamonds), 9, C(5, kSpades)}})); // no 9 to take it
    CHECK(!m->isLegal({kBuild, 0, {C(kKing, kSpades), 13, C(kKing, kHearts)}})); // no building with courts
    // A multiple build: the 8 played, and the 5 + 3 on the table.
    CHECK(m->isLegal({kBuild, 0, {C(8, kHearts), 8, C(5, kSpades), C(3, kHearts)}}));
    CHECK(m->apply({kBuild, 0, {C(3, kDiamonds), 8, C(5, kSpades)}}));
    CHECK(tableItems(*m) == 5);
    // B may take the build with an 8 (B has none), or raise it: a 2 makes 10, and B holds a 10.
    CHECK(m->isLegal({kBuild, 1, {C(2, kClubs), 10, C(5, kSpades)}}));
    CHECK(!m->isLegal({kBuild, 1, {C(4, kHearts), 12, C(5, kSpades)}})); // over 10, and no 12 anyway
    CHECK(m->apply({kTrail, 1, {C(4, kHearts)}}));
    // A owns the build: A may not trail, and must keep an 8.
    CHECK(!m->isLegal({kTrail, 0, {C(kKing, kSpades)}}));
    CHECK(m->isLegal({kCapture, 0, {C(8, kClubs), C(5, kSpades)}})); // the build (named by its first card)
    // The 3 of Hearts can't go with the build: it isn't 8.
    CHECK(!m->isLegal({kCapture, 0, {C(8, kClubs), C(5, kSpades), C(3, kHearts)}}));
    // Adding the 8 of Clubs to the build would leave the 8 of Hearts: fine (a multiple build).
    CHECK(m->isLegal({kBuild, 0, {C(8, kClubs), 8, C(5, kSpades)}}));
    // The 4 and 3 of Hearts make 7, not 8.
    CHECK(!m->isLegal({kBuild, 0, {C(8, kClubs), 8, C(5, kSpades), C(4, kHearts), C(3, kHearts)}}));
    CHECK(m->apply({kCapture, 0, {C(8, kClubs), C(5, kSpades)}}));
    CHECK(tableItems(*m) == 5); // 3H, 10D, KH, KD, 4H

    // A multiple build can't be raised.
    Position mb;
    mb.hands = {{C(8, kClubs), C(8, kHearts), C(2, kDiamonds)}, {C(2, kClubs), C(10, kHearts), C(5, kHearts)}};
    mb.table = {C(8, kDiamonds), C(6, kSpades)};
    auto mm = family::casinoAt(s, mb);
    CHECK(mm->apply({kBuild, 0, {C(8, kClubs), 8, C(8, kDiamonds)}})); // two 8s
    CHECK(!mm->isLegal({kBuild, 1, {C(2, kClubs), 10, C(8, kDiamonds)}}));
    // A separate build of the same number must go onto the first.
    CHECK(mm->apply({kTrail, 1, {C(5, kHearts)}}));
    CHECK(!mm->isLegal({kBuild, 0, {C(2, kDiamonds), 8, C(6, kSpades)}}));
    CHECK(mm->isLegal({kBuild, 0, {C(2, kDiamonds), 8, C(6, kSpades), C(8, kDiamonds)}}));

    // ---- Royal Casino: courts have values, Aces 1 or 14 ---------------------------
    Setup rs = s;
    rs.options[kOptVariant] = 1;
    Position r;
    r.hands = {{C(kQueen, kHearts), C(kAce, kClubs), C(kKing, kClubs)}, {C(2, kClubs)}};
    r.table = {C(5, kSpades), C(7, kHearts), C(kKing, kHearts), C(kAce, kDiamonds)};
    auto rm = family::casinoAt(rs, r);
    CHECK(rm->isLegal({kCapture, 0, {C(kQueen, kHearts), C(5, kSpades), C(7, kHearts)}})); // 12 = 5 + 7
    CHECK(rm->isLegal({kCapture, 0, {C(kAce, kClubs), C(kKing, kHearts), C(kAce, kDiamonds)}})); // 14 = 13 + 1
    CHECK(rm->isLegal({kBuild, 0, {C(kQueen, kHearts), 13, C(kAce, kDiamonds)}}));        // build 13, holds a King
    CHECK(rm->isLegal({kBuild, 0, {C(kKing, kClubs), 14, C(kAce, kDiamonds)}}));          // build 14, holds an Ace

    // ---- End of the deal: last cards to the last capturer, then scoring ------------
    Setup one = s;
    one.options[kOptTarget] = 2; // one deal
    Position e;
    e.hands = {{C(10, kDiamonds)}, {C(2, kClubs)}};
    e.table = {C(10, kSpades)};
    auto em = family::casinoAt(one, e);
    CHECK(em->apply({kCapture, 0, {C(10, kDiamonds), C(10, kSpades)}}));
    CHECK(em->apply({kTrail, 1, {C(2, kClubs)}}));
    CHECK(em->over());
    // A: 3 cards (most cards 3), the 10 of Spades (most spades 1), Big Casino 2.
    CHECK(em->resultText() == "A wins with 6 points!");
    CHECK(em->resultLines()[0].score == "6 points");
    Setup sw = one;
    sw.options[kOptSweeps] = 1;
    auto sm = family::casinoAt(sw, e);
    CHECK(sm->apply({kCapture, 0, {C(10, kDiamonds), C(10, kSpades)}}));
    CHECK(sm->apply({kTrail, 1, {C(2, kClubs)}}));
    CHECK(sm->resultText() == "A wins with 7 points!"); // and the sweep

    // ---- Four players as partners ----------------------------------------------------
    Setup four = testSetup(g, 4, 1);
    four.options[kOptTarget] = 2;
    Position f;
    f.hands = {{C(3, kHearts)}, {C(4, kHearts)}, {C(10, kDiamonds)}, {C(6, kHearts)}};
    f.table = {C(10, kSpades)};
    auto fm = family::casinoAt(four, f);
    CHECK(fm->apply({kTrail, 0, {C(3, kHearts)}}));
    CHECK(fm->apply({kTrail, 1, {C(4, kHearts)}}));
    CHECK(fm->apply({kCapture, 2, {C(10, kDiamonds), C(10, kSpades)}}));
    CHECK(fm->apply({kTrail, 3, {C(6, kHearts)}}));
    CHECK(fm->over());
    CHECK(fm->winners() == (std::vector<int>{0, 2}));
    // The result box shows the two sides, the winners first.
    {
        const auto rl = fm->resultLines();
        CHECK(rl.size() == 2 && rl[0].place == 1 && rl[1].place == 2);
        CHECK(rl[0].who == "A and C" && rl[1].who == "B and D");
        CHECK(rl[0].score == "6 points");
    }

    // ---- Clicking: a hand card, table cards, then Take or Build ------------------------
    auto cm = family::casinoAt(s, p);
    const auto shown = handOf(*cm, 0);
    std::vector<Pick> sel;
    CHECK(!cm->pick(0, sel, {Pick::CardPick, kZoneHand, indexIn(shown, C(3, kDiamonds)), -1}).act);
    CHECK(!cm->pick(0, sel, {Pick::CardPick, kZoneItem + 0, 0, -1}).act); // the 5 of Spades
    bool build8 = false;
    for (const Button& b : cm->scene(0, sel).buttons) build8 = build8 || (b.id == kBtnBuild + 8 && b.enabled);
    CHECK(build8);
    PickResult pr = cm->pick(0, sel, {Pick::ButtonPick, -1, -1, kBtnBuild + 8});
    CHECK(pr.act && pr.action == (Action{kBuild, 0, {C(3, kDiamonds), 8, C(5, kSpades)}}));
    // Take with nothing picked takes the most it can: the 8 takes 5 + 3.
    sel.clear();
    CHECK(!cm->pick(0, sel, {Pick::CardPick, kZoneHand, indexIn(shown, C(8, kClubs)), -1}).act);
    pr = cm->pick(0, sel, {Pick::ButtonPick, -1, -1, kBtnTake});
    CHECK(pr.act && pr.action.type == kCapture && pr.action.args.size() == 3);

    // ---- Options with three and four players (the soak's option sweep uses two) ------
    {
        SoakStats st;
        const std::vector<int> solo4 = {0, 0, 0, 1}, royal = {1, 0, 0, 0}, sweeps = {1, 1, 2, 0};
        soakOne(g, 4, 701, 1, st, &solo4);
        soakOne(g, 3, 702, 0, st, &royal);
        soakOne(g, 4, 703, 1, st, &royal);
        soakOne(g, 3, 704, 1, st, &sweeps);
        CHECK(st.games == 4 && st.unfinished == 0);
    }

    // ---- Computer players take the Big Casino when they can --------------------------
    tabletop::Rng rng(4);
    Position ai;
    ai.hands = {{C(10, kHearts), C(2, kClubs), C(7, kClubs), C(kQueen, kHearts)}, {C(3, kClubs), C(4, kClubs), C(5, kClubs), C(6, kClubs)}};
    ai.table = {C(10, kDiamonds), C(9, kHearts)};
    ai.stock = {C(9, kClubs), C(9, kSpades)};
    auto am = family::casinoAt(s, ai);
    for (int lvl = 2; lvl <= 3; ++lvl) {
        const Action a = am->hiddenCopy(0, rng)->aiAction(0, lvl, rng);
        CHECK(a == (Action{kCapture, 0, {C(10, kHearts), C(10, kDiamonds)}}));
    }
}

} // namespace

REGISTER_GAME_TEST("Casino", casinoTests);
