// Go Fish rule checks, worked out by hand from docs/rules/gofish.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using shedding::Position;

namespace {

enum { kAsk = 0 };
enum { kOptEnding = 0, kOptAfterFail = 1, kOptAsking = 2 };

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

void goFishTests() {
    const GameInfo& g = goFishInfo();
    Setup s = testSetup(g, 3, 1);
    tabletop::Rng rng(3);

    Position p;
    p.hands = {{C(7, kClubs), C(7, kDiamonds), C(3, kHearts), C(kKing, kSpades)},
               {C(7, kHearts), C(5, kClubs), C(9, kDiamonds)},
               {C(2, kClubs), C(2, kDiamonds), C(kJack, kSpades)}};
    p.stock = {C(10, kClubs), C(4, kHearts), C(7, kSpades)}; // 7S is drawn first
    p.turn = 0;
    auto m = shedding::goFishAt(s, p);
    CHECK(m->isLegal({kAsk, 0, {1, 7}}));
    CHECK(!m->isLegal({kAsk, 0, {1, 5}}));  // A holds no Five
    CHECK(!m->isLegal({kAsk, 0, {0, 7}}));  // not yourself
    CHECK(!m->isLegal({kAsk, 1, {0, 5}}));  // not B's turn
    CHECK(m->legalActions(0).size() == 6);  // 2 players x 3 ranks (7, 3, K)

    // B has a Seven: B gives it, A asks again.
    CHECK(m->apply({kAsk, 0, {1, 7}}));
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(handOf(*m, 0).size() == 5 && handOf(*m, 1).size() == 2);
    // C (who saw it) knows A holds the 7 of Hearts: it is not shuffled away.
    for (int k = 0; k < 10; ++k) CHECK(hasCard(handOf(*m->hiddenCopy(2, rng), 0), C(7, kHearts)));
    // C has no Seven: Go fish! A draws the 7 of Spades, the card asked for:
    // the book of Sevens goes down and A goes again.
    CHECK(m->apply({kAsk, 0, {2, 7}}));
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(handOf(*m, 0).size() == 2); // 3H and KS left
    CHECK(m->scene(0, {}).tags[0].line2 == "2 cards  1 book");
    // The others see A's books by rank on A's plate; their own as a count.
    CHECK(m->scene(1, {}).tags[0].line2 == "2 cards  books: 7");
    CHECK(m->scene(1, {}).tags[2].line2 == "3 cards  no books");
    // Two to ask: the prompt names both steps.
    CHECK(m->scene(0, {}).prompt == "Your turn: click a card, then choose who to ask.");
    // A asks C for Kings: Go fish, draws the 4 of Hearts; the turn passes left to B.
    CHECK(m->apply({kAsk, 0, {2, kKing}}));
    CHECK(m->waitingOn() == std::vector<int>{1});
    // ... or, with the option, to the player asked (C).
    Setup af = s;
    af.options[kOptAfterFail] = 1;
    auto mf = shedding::goFishAt(af, p);
    CHECK(mf->apply({kAsk, 0, {2, kKing}}));
    CHECK(mf->waitingOn() == std::vector<int>{2});

    // ---- Computer players remember asks -------------------------------------
    Position q;
    q.hands = {{C(3, kHearts), C(kKing, kSpades)}, {C(3, kClubs), C(9, kDiamonds), C(9, kSpades)}, {C(2, kClubs), C(5, kDiamonds)}};
    q.stock = {C(10, kClubs), C(4, kHearts), C(6, kSpades)};
    auto qm = shedding::goFishAt(s, q);
    CHECK(qm->apply({kAsk, 0, {2, 3}})); // A asks C for Threes: so A holds a Three
    CHECK(qm->waitingOn() == std::vector<int>{1});
    for (int lvl = 2; lvl <= 3; ++lvl) {
        auto h = qm->hiddenCopy(1, rng);
        CHECK(h->aiAction(1, lvl, rng) == (Action{kAsk, 1, {0, 3}}));
    }

    // ---- The end: stock or a hand runs out ----------------------------------------
    Position e = p;
    e.stock = {C(4, kHearts)};
    auto em = shedding::goFishAt(s, e);
    CHECK(em->apply({kAsk, 0, {2, kKing}})); // draws the last card
    CHECK(em->over());
    Position h1;
    h1.hands = {{C(5, kHearts), C(9, kClubs)}, {C(5, kClubs)}, {C(2, kClubs), C(2, kDiamonds)}};
    h1.stock = {C(10, kClubs), C(4, kHearts)};
    auto hm = shedding::goFishAt(s, h1);
    CHECK(hm->apply({kAsk, 0, {1, 5}})); // B gives the last card: B's hand is empty
    CHECK(hm->over());
    CHECK(hm->pauseText().find("Game over: B has run out of cards.") != std::string::npos);
    // Playing on until all books are made: B draws a new hand instead.
    Setup ab = s;
    ab.options[kOptEnding] = 1;
    auto am = shedding::goFishAt(ab, h1);
    CHECK(am->apply({kAsk, 0, {1, 5}}));
    CHECK(!am->over());
    CHECK(handOf(*am, 1).size() == 2); // the whole stock (only 2 left)
    CHECK(am->waitingOn() == std::vector<int>{0});

    // Most books wins.
    Position w;
    w.hands = {{C(5, kHearts), C(5, kClubs), C(5, kDiamonds)}, {C(5, kSpades), C(9, kClubs)}, {C(2, kClubs)}};
    w.stock = {C(10, kClubs)};
    auto wm = shedding::goFishAt(s, w);
    CHECK(wm->apply({kAsk, 0, {1, 5}})); // book of Fives; A's hand is now empty: game over
    CHECK(wm->over());
    CHECK(wm->standings()[0] == 0 && wm->resultText() == "A wins with 1 book!");
    const auto wl = wm->resultLines();
    CHECK(wl.size() == 3 && wl[0].score == "1 book" && wl[1].score == "0 books" && wl[1].place == 2 && wl[2].place == 2);

    // ---- Asking for an exact card --------------------------------------------------
    Setup ex = s;
    ex.options[kOptAsking] = 1;
    auto xm = shedding::goFishAt(ex, p);
    CHECK(!xm->isLegal({kAsk, 0, {1, C(7, kClubs)}})); // A holds it already
    CHECK(!xm->isLegal({kAsk, 0, {1, C(5, kClubs)}})); // no Five in A's hand
    CHECK(xm->isLegal({kAsk, 0, {1, C(7, kHearts)}}));
    CHECK(xm->apply({kAsk, 0, {1, C(7, kHearts)}}));
    CHECK(xm->waitingOn() == std::vector<int>{0} && handOf(*xm, 1).size() == 2);
    CHECK(xm->apply({kAsk, 0, {2, C(7, kSpades)}})); // fishes the 7 of Spades itself: book, again
    CHECK(xm->waitingOn() == std::vector<int>{0} && handOf(*xm, 0).size() == 2);

    // ---- Clicking: a card, then a player's hand ---------------------------------------
    auto cm = shedding::goFishAt(s, p);
    const auto shown = handOf(*cm, 0);
    int idx = static_cast<int>(std::find(shown.begin(), shown.end(), C(kKing, kSpades)) - shown.begin());
    std::vector<Pick> sel;
    CHECK(!cm->pick(0, sel, {Pick::CardPick, kZoneHand, idx, -1}).act);
    const PickResult r = cm->pick(0, sel, {Pick::CardPick, kZoneOpponent + 2, 0, -1});
    CHECK(r.act && r.action == (Action{kAsk, 0, {2, kKing}}));
}

} // namespace

REGISTER_GAME_TEST("Go Fish", goFishTests);
