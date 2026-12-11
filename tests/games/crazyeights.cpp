// Crazy Eights rule checks, worked out by hand from docs/rules/crazyeights.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using shedding::Position;

namespace {

enum { kPlay = 0, kDraw = 1, kPass = 2, kNominate = 3 };
enum { kOptDrawing = 0, kOptSpecial = 1, kOptEmpty = 2, kOptLength = 3 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

bool has(const std::vector<Action>& v, const Action& a) { return std::find(v.begin(), v.end(), a) != v.end(); }

// Derf's Choice: Jacks wild; Ace reverses (another go with two); Twos and
// Fours pick up and add up (a Two only on a Two, a Four on either); Seven
// skips; Eight another go; nobody goes out on one of those; always draw
// until you can play; everyone hears about a last card.
void derfTests(const GameInfo& g) {
    Setup s = testSetup(g, 4, 1);
    s.options[kOptSpecial] = 2;
    s.options[kOptDrawing] = 0; // ignored: Derf's Choice draws until able

    // Jacks are wild (name a suit); eights are not.
    Position p;
    p.hands = {{C(kJack, kClubs), C(8, kClubs), C(5, kHearts), C(9, kSpades)},
               {C(9, kHearts), C(3, kClubs), C(kKing, kSpades)},
               {C(4, kClubs), C(5, kClubs), C(6, kClubs)},
               {C(4, kSpades), C(5, kSpades), C(6, kSpades)}};
    p.pile = {C(9, kDiamonds)};
    p.stock = {C(10, kClubs), C(10, kDiamonds), C(10, kSpades)};
    auto m = shedding::crazyEightsAt(s, p);
    CHECK(m->isLegal({kPlay, 0, {C(kJack, kClubs), kHearts}}));
    CHECK(!m->isLegal({kPlay, 0, {C(8, kClubs), kHearts}}));
    CHECK(!m->isLegal({kPlay, 0, {C(8, kClubs)}}));  // an 8 doesn't fit the 9 of Diamonds
    CHECK(m->isLegal({kPlay, 0, {C(9, kSpades)}}));  // rank match
    CHECK(!m->isLegal({kDraw, 0, {}}));              // drawing only when unable
    CHECK(m->apply({kPlay, 0, {C(kJack, kClubs), kHearts}}));
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->isLegal({kPlay, 1, {C(9, kHearts)}}));
    CHECK(!m->isLegal({kPlay, 1, {C(3, kClubs)}}));

    // An Eight: another go, matching the Eight's suit (or another Eight).
    p.pile = {C(5, kClubs)};
    m = shedding::crazyEightsAt(s, p);
    CHECK(m->apply({kPlay, 0, {C(8, kClubs)}}));
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(!m->isLegal({kPlay, 0, {C(5, kHearts)}}));
    CHECK(!m->isLegal({kPlay, 0, {C(9, kSpades)}}));
    CHECK(m->isLegal({kPlay, 0, {C(kJack, kClubs), kSpades}}));

    // A Seven skips the next player.
    Position q;
    q.hands = {{C(7, kHearts), C(3, kSpades)}, {C(9, kHearts)}, {C(5, kHearts)}, {C(6, kHearts)}};
    q.pile = {C(9, kHearts)};
    q.stock = {C(10, kClubs)};
    m = shedding::crazyEightsAt(s, q);
    CHECK(m->apply({kPlay, 0, {C(7, kHearts)}}));
    CHECK(m->waitingOn() == std::vector<int>{2});
    // An Ace reverses (four players): after C's Ace, B plays next.
    q.hands = {{C(3, kSpades), C(3, kClubs)}, {C(kAce, kClubs), C(9, kClubs)},
               {C(kAce, kHearts), C(5, kClubs)}, {C(6, kHearts), C(6, kClubs)}};
    q.turn = 2;
    m = shedding::crazyEightsAt(s, q);
    CHECK(m->apply({kPlay, 2, {C(kAce, kHearts)}}));
    CHECK(m->waitingOn() == std::vector<int>{1});
    bool said = false;
    for (const auto& e : m->log()) said = said || e.text == "Play changes direction: it now goes right.";
    CHECK(said);
    // A second Ace turns it back: after B's Ace, C plays next.
    CHECK(m->apply({kPlay, 1, {C(kAce, kClubs)}}));
    CHECK(m->waitingOn() == std::vector<int>{2});
    CHECK(m->log().back().text == "Play changes direction: it now goes left.");

    // Twos and Fours: a Two goes on a Two, a Four on a Four or on a Two of
    // its own suit; the cards add up: 2 + 2 + 4 = 8 for D, who can't answer.
    Position t;
    t.hands = {{C(2, kHearts), C(9, kClubs)},
               {C(2, kClubs), C(4, kDiamonds), C(9, kDiamonds)},
               {C(4, kSpades), C(4, kClubs), C(2, kSpades), C(9, kSpades)},
               {C(kKing, kHearts), C(9, kHearts)}};
    t.pile = {C(5, kHearts)};
    for (int i = 0; i < 20; ++i) t.stock.push_back(C(3 + i % 10, i % 4));
    m = shedding::crazyEightsAt(s, t);
    CHECK(m->apply({kPlay, 0, {C(2, kHearts)}}));
    CHECK(m->isLegal({kPlay, 1, {C(2, kClubs)}}));
    CHECK(!m->isLegal({kPlay, 1, {C(4, kDiamonds)}})); // a Four on a Two must match its suit
    CHECK(!m->isLegal({kPlay, 1, {C(9, kDiamonds)}}));
    CHECK(m->apply({kPlay, 1, {C(2, kClubs)}}));
    CHECK(!m->isLegal({kPlay, 2, {C(4, kSpades)}}));
    CHECK(m->isLegal({kPlay, 2, {C(2, kSpades)}}));
    CHECK(m->apply({kPlay, 2, {C(4, kClubs)}}));
    // On a Four, a Two may not be played.
    CHECK(!m->isLegal({kPlay, 3, {C(kKing, kHearts)}}));
    CHECK(m->legalActions(3).size() == 1); // only picking up 8
    CHECK(m->apply({kDraw, 3, {}}));
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->scene(0, {}).sidebar.size() > 0);
    // Four Fours in a row: 16 to pick up.
    Position f;
    f.hands = {{C(4, kHearts), C(9, kClubs)}, {C(4, kClubs), C(9, kDiamonds)},
               {C(4, kSpades), C(9, kSpades)}, {C(4, kDiamonds), C(9, kHearts)}};
    f.pile = {C(5, kHearts)};
    f.stock = t.stock;
    m = shedding::crazyEightsAt(s, f);
    CHECK(m->apply({kPlay, 0, {C(4, kHearts)}}));
    CHECK(m->apply({kPlay, 1, {C(4, kClubs)}}));
    CHECK(m->apply({kPlay, 2, {C(4, kSpades)}}));
    CHECK(m->apply({kPlay, 3, {C(4, kDiamonds)}}));
    CHECK(m->apply({kDraw, 0, {}}));
    const Scene sa = m->scene(0, {});
    size_t held = 0;
    for (const Zone& z : sa.zones)
        if (z.id == kZoneHand) held = z.cards.size();
    CHECK(held == 17); // the 9 of Clubs and 16 picked up

    // No going out on a card that does something: A's last card is the
    // 7 of Hearts, so A must draw (until A can play).
    Position o;
    o.hands = {{C(7, kHearts)}, {C(9, kHearts)}, {C(5, kHearts)}, {C(6, kHearts)}};
    o.pile = {C(9, kHearts)};
    o.stock = {C(3, kHearts), C(kKing, kClubs)}; // the King comes first
    m = shedding::crazyEightsAt(s, o);
    CHECK(!m->isLegal({kPlay, 0, {C(7, kHearts)}}));
    CHECK(m->legalActions(0).size() == 1); // draw
    CHECK(m->apply({kDraw, 0, {}}));
    CHECK(m->waitingOn() == std::vector<int>{0});   // A plays on
    CHECK(m->isLegal({kPlay, 0, {C(7, kHearts)}})); // not the last card any more
    CHECK(!m->isLegal({kDraw, 0, {}}));
    // Only the 7 fits, and A can't go out on it next turn either.

    // A last card is announced to everyone.
    Position l;
    l.hands = {{C(5, kHearts), C(6, kHearts)}, {C(9, kClubs)}, {C(9, kSpades)}, {C(9, kDiamonds)}};
    l.pile = {C(9, kHearts)};
    l.stock = {C(3, kClubs)};
    m = shedding::crazyEightsAt(s, l);
    CHECK(m->apply({kPlay, 0, {C(5, kHearts)}}));
    bool told = false;
    for (const auto& e : m->log()) told = told || e.text.find("A has one card left!") != std::string::npos;
    CHECK(told);

    // Penalty points: Jack 50, Four 40, Two 20, Ace/Seven/Eight 10, King 10,
    // others their number. A goes out at once; B holds
    // J+4+2+A+7+8+K+5 = 50+40+20+10+10+10+10+5 = 155.
    Position pp;
    pp.hands = {{C(5, kHearts)},
                {C(kJack, kClubs), C(4, kClubs), C(2, kClubs), C(kAce, kClubs), C(7, kClubs), C(8, kClubs),
                 C(kKing, kClubs), C(5, kClubs)},
                {C(9, kSpades)}, {C(9, kDiamonds)}};
    pp.pile = {C(5, kDiamonds)};
    pp.stock = {C(3, kSpades)};
    m = shedding::crazyEightsAt(s, pp);
    CHECK(m->apply({kPlay, 0, {C(5, kHearts)}}));
    CHECK(m->over());
    CHECK(m->pauseText().find("B:  155 penalty") != std::string::npos);
    CHECK(m->pauseText().find("C:  9 penalty") != std::string::npos);

    // Two packs: four players get 7 each and one card is turned up, so the
    // stock holds 104 - 28 - 1 = 75.
    {
        auto d = createMatch(s);
        int stockCount = -1;
        for (const Zone& z : d->scene(0, {}).zones)
            if (z.id == 1) stockCount = z.count;
        CHECK(stockCount == 75);
    }

    // Nothing left to draw: no pile is shown and it can't be clicked, but a
    // player facing a pick-up can still go on (taking nothing).
    {
        Position e;
        e.hands = {{C(2, kHearts), C(9, kClubs)}, {C(kKing, kClubs), C(9, kDiamonds)}, {C(3, kSpades)}, {C(3, kHearts)}};
        e.pile = {C(5, kHearts)};
        Setup ns = s;
        ns.options[kOptEmpty] = 1; // no new stock from the discards
        auto em = shedding::crazyEightsAt(ns, e);
        CHECK(em->apply({kPlay, 0, {C(2, kHearts)}}));
        const Scene es = em->scene(1, {});
        for (const Zone& z : es.zones)
            if (z.id == 1) CHECK(z.cards.empty() && !z.target && z.count == 0);
        CHECK(em->apply({kDraw, 1, {}}));
        CHECK(em->log().back().text.find("there are no cards left to take") != std::string::npos);
        CHECK(em->waitingOn() == std::vector<int>{2});
    }

    // Two players: an Ace gives another go.
    Setup s2 = testSetup(g, 2, 1);
    s2.options[kOptSpecial] = 2;
    Position w;
    w.hands = {{C(kAce, kHearts), C(5, kHearts)}, {C(9, kClubs)}};
    w.pile = {C(9, kHearts)};
    w.stock = {C(3, kClubs)};
    m = shedding::crazyEightsAt(s2, w);
    CHECK(m->apply({kPlay, 0, {C(kAce, kHearts)}}));
    CHECK(m->waitingOn() == std::vector<int>{0});

    // Whole games of Derf's Choice at every table size, one hand and longer.
    SoakStats st;
    for (int n = 2; n <= 6; ++n)
        for (int k = 0; k < 8; ++k) {
            std::vector<int> opts = s.options;
            opts[kOptLength] = k % 2;
            soakOne(g, n, 500 + static_cast<std::uint64_t>(k) * 131 + static_cast<std::uint64_t>(n), k, st, &opts);
        }
}

void crazyEightsTests() {
    const GameInfo& g = crazyEightsInfo();
    Setup s = testSetup(g, 3, 1);

    // ---- Matching suit or rank; eights on anything -------------------------
    Position p;
    p.hands = {{C(7, kHearts), C(8, kClubs), C(kKing, kSpades), C(2, kDiamonds)},
               {C(9, kSpades), C(9, kDiamonds), C(3, kClubs)},
               {C(4, kClubs), C(5, kClubs), C(6, kClubs)}};
    p.pile = {C(9, kHearts)};
    p.stock = {C(10, kClubs), C(10, kDiamonds), C(10, kSpades)};
    p.turn = 0;
    auto m = shedding::crazyEightsAt(s, p);
    auto legal = m->legalActions(0);
    CHECK(legal.size() == 6); // 7H, the eight naming each of 4 suits, draw
    CHECK(has(legal, {kPlay, 0, {C(7, kHearts)}}));
    CHECK(!m->isLegal({kPlay, 0, {C(kKing, kSpades)}}));      // neither suit nor rank
    CHECK(!m->isLegal({kPlay, 0, {C(2, kDiamonds)}}));
    CHECK(!m->isLegal({kPlay, 0, {C(8, kClubs)}}));           // an eight must name a suit
    CHECK(m->isLegal({kDraw, 0, {}}));                        // drawing is always allowed
    CHECK(!m->isLegal({kPass, 0, {}}));                       // not while there is a stock
    CHECK(!m->isLegal({kPlay, 1, {C(9, kSpades)}}));          // not B's turn

    // The eight names Spades: B must play a spade (or an eight); the 9 of
    // Diamonds doesn't match an eight's rank.
    CHECK(m->apply({kPlay, 0, {C(8, kClubs), kSpades}}));
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->isLegal({kPlay, 1, {C(9, kSpades)}}));
    CHECK(!m->isLegal({kPlay, 1, {C(9, kDiamonds)}}));
    CHECK(!m->isLegal({kPlay, 1, {C(3, kClubs)}}));
    // Drawing one card ends the turn (standard rule).
    CHECK(m->apply({kDraw, 1, {}}));
    CHECK(m->waitingOn() == std::vector<int>{2});

    // ---- Going out and penalty points (one hand) -----------------------------
    Position q;
    q.hands = {{C(5, kHearts)},
               {C(8, kDiamonds), C(kKing, kClubs), C(kAce, kHearts), C(7, kSpades)}, // 50+10+1+7 = 68
               {C(2, kClubs), C(10, kDiamonds)}};                                    // 2+10 = 12
    q.pile = {C(5, kClubs)};
    q.stock = {C(3, kSpades)};
    auto o = shedding::crazyEightsAt(s, q);
    CHECK(o->apply({kPlay, 0, {C(5, kHearts)}})); // rank match
    CHECK(o->over());
    CHECK((o->standings() == std::vector<int>{0, 2, 1}));
    CHECK(o->pauseText().find("B:  68 penalty") != std::string::npos);
    CHECK(o->pauseText().find("C:  12 penalty") != std::string::npos);
    CHECK(o->resultText() == "A goes out and wins!");

    // ---- A longer game: totals add up; at 100 the lowest total wins ---------
    Setup lg = s;
    lg.options[kOptLength] = 1;
    q.scores = {30, 40, 50};
    auto l = shedding::crazyEightsAt(lg, q);
    CHECK(l->apply({kPlay, 0, {C(5, kHearts)}}));
    CHECK(l->over()); // B: 40 + 68 = 108
    CHECK((l->standings() == std::vector<int>{0, 2, 1})); // A 30, C 62, B 108
    CHECK(l->resultText() == "B reached 100: A wins with the fewest penalty points (30).");
    const auto ll = l->resultLines();
    CHECK(ll.size() == 3 && ll[0].who == "A" && ll[0].score == "30 penalty points" && ll[2].score == "108 penalty points");
    q.scores = {30, 10, 20};
    auto l2 = shedding::crazyEightsAt(lg, q);
    CHECK(l2->apply({kPlay, 0, {C(5, kHearts)}}));
    CHECK(!l2->over()); // B 78: nobody at 100, next hand dealt
    CHECK(l2->waitingOn().size() == 1);

    // ---- Drawing only when unable, then playing the drawn card -------------
    Setup du = s;
    du.options[kOptDrawing] = 1;
    Position d;
    d.hands = {{C(kKing, kSpades), C(7, kHearts)}, {C(4, kClubs)}, {C(5, kClubs)}};
    d.pile = {C(9, kHearts)};
    d.stock = {C(3, kClubs), C(9, kSpades)}; // 9S is drawn first
    auto dm = shedding::crazyEightsAt(du, d);
    CHECK(!dm->isLegal({kDraw, 0, {}})); // A can play the 7 of Hearts
    d.hands[0] = {C(kKing, kSpades)};
    dm = shedding::crazyEightsAt(du, d);
    CHECK(dm->isLegal({kDraw, 0, {}}));
    CHECK(dm->scene(0, {}).prompt == "Nothing fits: click Draw."); // every card greyed: point at Draw
    CHECK(dm->apply({kDraw, 0, {}}));
    legal = dm->legalActions(0);
    CHECK(legal.size() == 2 && has(legal, {kPlay, 0, {C(9, kSpades)}}) && has(legal, {kPass, 0, {}}));
    CHECK(!dm->isLegal({kPlay, 0, {C(kKing, kSpades)}})); // only the drawn card
    // Drawing until able: the 3 of Clubs doesn't fit, so A draws again.
    Setup dd = s;
    dd.options[kOptDrawing] = 2;
    d.stock = {C(9, kSpades), C(3, kClubs)};
    auto um = shedding::crazyEightsAt(dd, d);
    CHECK(um->apply({kDraw, 0, {}}));
    CHECK(um->waitingOn() == std::vector<int>{0});
    CHECK(um->isLegal({kDraw, 0, {}}));
    CHECK(um->apply({kDraw, 0, {}}));
    CHECK(!um->isLegal({kDraw, 0, {}})); // now A holds the 9 of Spades and must play
    CHECK(um->isLegal({kPlay, 0, {C(9, kSpades)}}));

    // ---- Empty stock ----------------------------------------------------------
    Position e;
    e.hands = {{C(kKing, kSpades)}, {C(4, kClubs)}, {C(5, kClubs)}};
    e.pile = {C(3, kHearts), C(4, kHearts), C(9, kHearts)};
    auto em = shedding::crazyEightsAt(s, e); // reshuffle: draw from the old discards
    CHECK(em->isLegal({kDraw, 0, {}}) && !em->isLegal({kPass, 0, {}}));
    CHECK(em->apply({kDraw, 0, {}}));
    Setup ns = s;
    ns.options[kOptEmpty] = 1;
    auto nm = shedding::crazyEightsAt(ns, e); // no new stock: pass
    CHECK(!nm->isLegal({kDraw, 0, {}}) && nm->isLegal({kPass, 0, {}}));
    // Everyone passes in turn: blocked, all score their cards (K=10, 4, 5).
    CHECK(nm->apply({kPass, 0, {}}) && nm->apply({kPass, 1, {}}) && nm->apply({kPass, 2, {}}));
    CHECK(nm->over());
    CHECK((nm->standings() == std::vector<int>{1, 2, 0}));

    // ---- Special cards ------------------------------------------------------------
    Setup sp = s;
    sp.options[kOptSpecial] = 1;
    Position t;
    t.hands = {{C(2, kHearts), C(kQueen, kHearts), C(kAce, kHearts), C(6, kClubs)},
               {C(2, kSpades), C(8, kHearts), C(5, kDiamonds)},
               {C(kKing, kClubs), C(6, kDiamonds)}};
    t.pile = {C(9, kHearts)};
    t.stock = {C(3, kClubs), C(4, kClubs), C(5, kClubs), C(6, kSpades), C(7, kClubs)};
    auto tm = shedding::crazyEightsAt(sp, t);
    CHECK(tm->apply({kPlay, 0, {C(2, kHearts)}}));
    legal = tm->legalActions(1); // a Two or draw two; no eight
    CHECK(legal.size() == 2 && has(legal, {kPlay, 1, {C(2, kSpades)}}) && has(legal, {kDraw, 1, {}}));
    CHECK(tm->apply({kPlay, 1, {C(2, kSpades)}})); // stacked: C draws four
    CHECK(tm->apply({kDraw, 2, {}}));
    CHECK(tm->waitingOn() == std::vector<int>{0}); // drawing the penalty ends C's turn
    CHECK(tm->scene(2, {}).tags[2].line2.rfind("6 cards", 0) == 0);
    auto tq = shedding::crazyEightsAt(sp, t); // Queen: B misses a turn
    CHECK(tq->apply({kPlay, 0, {C(kQueen, kHearts)}}));
    CHECK(tq->waitingOn() == std::vector<int>{2});
    auto ta = shedding::crazyEightsAt(sp, t); // Ace: play goes right, to C
    CHECK(ta->apply({kPlay, 0, {C(kAce, kHearts)}}));
    CHECK(ta->waitingOn() == std::vector<int>{2});
    CHECK(ta->apply({kPlay, 2, {C(6, kDiamonds)}}) == false); // C has no heart or Ace
    CHECK(ta->apply({kDraw, 2, {}}));
    CHECK(ta->waitingOn() == std::vector<int>{1});
    // Without the special-cards option a Two is ordinary.
    auto tn = shedding::crazyEightsAt(s, t);
    CHECK(tn->apply({kPlay, 0, {C(2, kHearts)}}));
    CHECK(tn->isLegal({kPlay, 1, {C(8, kHearts), kClubs}}));

    // ---- An eight turned up: the dealer names the suit ------------------------
    bool found = false;
    for (std::uint64_t seed = 1; seed < 400 && !found; ++seed) {
        auto f = createMatch(testSetup(g, 4, seed));
        if (f->waitingOn() == std::vector<int>{3}) { // seat 3 deals the first hand
            found = true;
            CHECK(f->legalActions(3).size() == 4);
            CHECK(f->apply({kNominate, 3, {kDiamonds}}));
            CHECK(f->waitingOn() == std::vector<int>{0});
        }
    }
    CHECK(found);

    // ---- Clicking: an eight then a suit button --------------------------------
    auto cm = shedding::crazyEightsAt(s, p);
    const Scene sc = cm->scene(0, {});
    const Zone* hand = nullptr;
    for (const Zone& z : sc.zones)
        if (z.id == kZoneHand) hand = &z;
    CHECK(hand && hand->cards.size() == 4);
    int idx = -1;
    for (int i = 0; hand && i < 4; ++i)
        if (hand->cards[static_cast<size_t>(i)].card == C(8, kClubs)) idx = i;
    std::vector<Pick> sel;
    PickResult r = cm->pick(0, sel, {Pick::CardPick, kZoneHand, idx, -1});
    CHECK(!r.act && sel.size() == 1);
    r = cm->pick(0, sel, {Pick::ButtonPick, -1, -1, 10 + kHearts});
    CHECK(r.act && r.action == (Action{kPlay, 0, {C(8, kClubs), kHearts}}));

    derfTests(g);
}

} // namespace

REGISTER_GAME_TEST("Crazy Eights", crazyEightsTests);
