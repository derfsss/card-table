// Spite and Malice rule checks, worked out by hand from docs/rules/spitemalice.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using beatlay::SpitePosition;

namespace {

enum { kPlay = 0, kDiscard = 1 };
enum { kFromHand = 0, kFromPayoff = 1, kFromDiscard = 2 };
enum { kOptPayoff = 0, kOptCentre = 1, kOptStockOut = 2 };
enum { kZoneStock = 1, kZonePayoff = 10, kZoneMyPile = 20, kZoneStack = 40 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

size_t zoneSize(const Match& m, int viewer, int zone) {
    for (const Zone& z : m.scene(viewer, {}).zones)
        if (z.id == zone) return z.cards.size();
    return 0;
}
bool logged(const Match& m, const std::string& t) {
    for (const LogLine& l : m.log())
        if (l.text == t) return true;
    return false;
}

SpitePosition basic() {
    SpitePosition p;
    p.hands = {{C(kAce, kHearts), C(2, kClubs), C(kKing, kSpades), C(5, kDiamonds), C(9, kHearts)},
               {C(3, kClubs), C(4, kClubs), C(6, kDiamonds), C(7, kDiamonds), C(8, kDiamonds)}};
    p.payoff = {{C(kQueen, kClubs), C(3, kHearts)}, {C(kJack, kClubs), C(4, kSpades)}};
    p.discards = {{{C(9, kClubs), C(2, kSpades)}, {}, {}, {}}, {{}, {}, {}, {}}};
    p.stock = {C(10, kClubs), C(10, kDiamonds), C(10, kHearts), C(10, kSpades), C(kJack, kDiamonds)};
    p.turn = 0;
    return p;
}

void spiteMaliceTests() {
    const GameInfo& g = spiteMaliceInfo();
    Setup s = testSetup(g, 2, 1);

    // ---- The deal --------------------------------------------------------------
    auto d = createMatch(s);
    const int first = d->waitingOn()[0];
    CHECK(zoneSize(*d, first, kZoneHand) == 5 && zoneSize(*d, 1 - first, kZoneHand) == 5);
    bool stockOk = false;
    for (const std::string& l : d->scene(0, {}).sidebar) stockOk = stockOk || l == "Stock: 54 cards";
    CHECK(stockOk); // 104 - 2 x 20 - 2 x 5

    // ---- Starting stacks, Kings wild, plays from hand, pile and pay-off ----------
    auto m = beatlay::spiteMaliceAt(s, basic());
    CHECK(!m->isLegal({kPlay, 0, {C(kKing, kSpades), kFromHand, 0}})); // a King can't start a stack
    CHECK(!m->isLegal({kPlay, 0, {C(2, kClubs), kFromHand, 0}}));      // only an Ace can
    CHECK(!m->isLegal({kPlay, 0, {C(kAce, kHearts), kFromHand, 1}}));  // no stack 1 to skip to
    CHECK(m->apply({kPlay, 0, {C(kAce, kHearts), kFromHand, 0}}));
    CHECK(m->waitingOn() == std::vector<int>{0});                      // still A's turn
    CHECK(m->isLegal({kPlay, 0, {C(2, kClubs), kFromHand, 0}}));
    CHECK(!m->isLegal({kPlay, 0, {C(9, kClubs), kFromDiscard, 0}}));   // not the pile's top
    CHECK(m->apply({kPlay, 0, {C(2, kSpades), kFromDiscard, 0}}));     // the Two from discard pile 1
    CHECK(m->apply({kPlay, 0, {C(3, kHearts), kFromPayoff, 0}}));      // the pay-off card
    CHECK(logged(*m, "A turns up the Queen of Clubs on the pay-off pile."));
    CHECK(!m->isLegal({kPlay, 0, {C(5, kDiamonds), kFromHand, 0}}));   // the stack needs a Four
    CHECK(m->apply({kPlay, 0, {C(kKing, kSpades), kFromHand, 0}}));    // the King as a Four
    CHECK(logged(*m, "A plays the King of Spades as Four."));
    CHECK(m->apply({kPlay, 0, {C(5, kDiamonds), kFromHand, 0}}));
    CHECK(!m->isLegal({kDiscard, 0, {C(5, kDiamonds), 1}}));           // no longer in hand
    CHECK(!m->isLegal({kDiscard, 0, {C(9, kHearts), 4}}));             // four piles only
    CHECK(m->apply({kDiscard, 0, {C(9, kHearts), 1}}));                // ends A's turn
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(zoneSize(*m, 1, kZoneHand) == 5);                            // B held five: no draw
    CHECK(m->isLegal({kPlay, 1, {C(6, kDiamonds), kFromHand, 0}}));
    CHECK(!m->isLegal({kPlay, 1, {C(4, kSpades), kFromPayoff, 0}}));
    CHECK(m->apply({kDiscard, 1, {C(3, kClubs), 0}}));
    CHECK(zoneSize(*m, 0, kZoneHand) == 5);                            // A drew back up to five
    CHECK(zoneSize(*m, 0, kZoneMyPile + 1) == 1);

    // ---- A finished stack goes back into the stock; an empty hand draws five ----
    SpitePosition q = basic();
    q.hands[0] = {C(kQueen, kHearts)};
    q.centre = {{C(kAce, kHearts)}};
    for (int r = 2; r <= kJack; ++r) q.centre[0].push_back(C(r, kHearts)); // Ace up to Jack: eleven cards
    auto qm = beatlay::spiteMaliceAt(s, q);
    CHECK(qm->apply({kPlay, 0, {C(kQueen, kHearts), kFromHand, 0}}));
    CHECK(logged(*qm, "The stack is complete and is shuffled into the stock."));
    CHECK(zoneSize(*qm, 0, kZoneHand) == 5);
    CHECK(qm->waitingOn() == std::vector<int>{0});
    bool st = false;
    for (const std::string& l : qm->scene(0, {}).sidebar) st = st || l == "Stock: 12 cards"; // 5 + 12 - 5
    CHECK(st);

    // ---- Up to three centre stacks (four with the option) -----------------------
    SpitePosition t = basic();
    t.centre = {{C(kAce, kClubs)}, {C(kAce, kDiamonds)}, {C(kAce, kSpades)}};
    auto tm = beatlay::spiteMaliceAt(s, t);
    CHECK(!tm->isLegal({kPlay, 0, {C(kAce, kHearts), kFromHand, 3}}));
    CHECK(tm->isLegal({kPlay, 0, {C(2, kClubs), kFromHand, 2}}));
    Setup four = s;
    four.options[kOptCentre] = 1;
    CHECK(beatlay::spiteMaliceAt(four, t)->isLegal({kPlay, 0, {C(kAce, kHearts), kFromHand, 3}}));

    // ---- The table: both rows of discard piles named; the hand cards that can
    // go to a centre stack lit on your turn (only in your own view).
    {
        auto bm = beatlay::spiteMaliceAt(s, basic());
        std::string mine, theirs;
        bool aceLit = false, fiveLit = true;
        for (const Zone& z : bm->scene(0, {}).zones) {
            if (z.id == kZoneMyPile) mine = z.label;
            if (z.id == 30) theirs = z.label;
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards) {
                    if (c.card == C(kAce, kHearts)) aceLit = c.glow;
                    if (c.card == C(5, kDiamonds)) fiveLit = c.glow;
                }
        }
        CHECK(mine == "Your discards" && theirs == "B's discards" && aceLit && !fiveLit);
        for (const Zone& z : bm->scene(1, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards) CHECK(!c.glow); // not B's turn
    }

    // ---- Winning: the last pay-off card -------------------------------------------
    SpitePosition w = basic();
    w.payoff[0] = {C(kAce, kClubs)};
    auto wm = beatlay::spiteMaliceAt(s, w);
    CHECK(wm->apply({kPlay, 0, {C(kAce, kClubs), kFromPayoff, 0}}));
    CHECK(wm->over());
    CHECK(wm->resultText() == "A wins, with 2 cards left on B's pay-off pile!");
    const auto wl = wm->resultLines();
    CHECK(wl.size() == 2 && wl[0].score == "0 pay-off cards left" && wl[1].score == "2 pay-off cards left");
    CHECK((wm->standings() == std::vector<int>{0, 1}) && (wm->winners() == std::vector<int>{0}));

    // ---- The stock runs out: a draw, or fewer pay-off cards wins ---------------------
    SpitePosition o = basic();
    o.stock.clear();
    o.hands[1].pop_back(); // B must draw and can't
    o.payoff[1] = {C(4, kSpades)};
    auto om = beatlay::spiteMaliceAt(s, o);
    CHECK(om->apply({kDiscard, 0, {C(9, kHearts), 0}}));
    CHECK(om->over() && om->resultText() == "A draw: the stock ran out.");
    CHECK(om->winners().size() == 2);
    const auto ol = om->resultLines();
    CHECK(ol.size() == 2 && ol[0].place == 1 && ol[1].place == 1); // a draw: equal places
    Setup fw = s;
    fw.options[kOptStockOut] = 1;
    auto fm = beatlay::spiteMaliceAt(fw, o);
    CHECK(fm->apply({kDiscard, 0, {C(9, kHearts), 0}}));
    CHECK(fm->over() && fm->resultText() == "The stock ran out: B wins with fewer pay-off cards left.");
    CHECK((fm->winners() == std::vector<int>{1}));

    // ---- Clicking: a card, then where it goes --------------------------------------
    auto cm = beatlay::spiteMaliceAt(s, basic());
    std::vector<Pick> sel;
    int ace = -1, nine = -1;
    for (const Zone& z : cm->scene(0, {}).zones)
        if (z.id == kZoneHand)
            for (int i = 0; i < static_cast<int>(z.cards.size()); ++i) {
                if (z.cards[static_cast<size_t>(i)].card == C(kAce, kHearts)) ace = i;
                if (z.cards[static_cast<size_t>(i)].card == C(9, kHearts)) nine = i;
            }
    CHECK(!cm->pick(0, sel, {Pick::CardPick, kZoneHand, ace, -1}).act);
    PickResult r = cm->pick(0, sel, {Pick::ZonePick, kZoneStack, -1, -1});
    CHECK(r.act && r.action == (Action{kPlay, 0, {C(kAce, kHearts), kFromHand, 0}}));
    CHECK(cm->apply(r.action));
    // The Two of Spades from discard pile 1 onto the Ace.
    cm->pick(0, sel, {Pick::CardPick, kZoneMyPile, 1, -1});
    r = cm->pick(0, sel, {Pick::CardPick, kZoneStack, 0, -1});
    CHECK(r.act && r.action == (Action{kPlay, 0, {C(2, kSpades), kFromDiscard, 0}}));
    CHECK(cm->apply(r.action));
    for (const Zone& z : cm->scene(0, {}).zones)
        if (z.id == kZoneHand)
            for (int i = 0; i < static_cast<int>(z.cards.size()); ++i)
                if (z.cards[static_cast<size_t>(i)].card == C(9, kHearts)) nine = i;
    cm->pick(0, sel, {Pick::CardPick, kZoneHand, nine, -1});
    r = cm->pick(0, sel, {Pick::ZonePick, kZoneMyPile + 2, -1, -1});
    CHECK(r.act && r.action == (Action{kDiscard, 0, {C(9, kHearts), 2}}));
}

} // namespace

REGISTER_GAME_TEST("Spite and Malice", spiteMaliceTests);
