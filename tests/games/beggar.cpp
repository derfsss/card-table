// Beggar My Neighbour rule checks, worked out by hand from docs/rules/beggar.md.
#include <string>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using family::Position;

namespace {

enum { kTurn = 0 };
enum { kZoneCentrePile = 1, kZonePile = 100 };
enum { kBtnTurn = 1 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

int pileCount(const Match& m, int seat) {
    for (const Zone& z : m.scene(-1, {}).zones)
        if (z.id == kZonePile + seat) return z.count;
    return -1;
}
int centreCount(const Match& m) {
    for (const Zone& z : m.scene(-1, {}).zones)
        if (z.id == kZoneCentrePile) return std::stoi(z.label.substr(z.label.find(':') + 2));
    return -1;
}

void beggarTests() {
    const GameInfo& g = beggarInfo();
    Setup s = testSetup(g, 2, 1);

    // The deal: 26 each, seat 0 starts.
    {
        auto m = createMatch(s);
        CHECK(pileCount(*m, 0) == 26 && pileCount(*m, 1) == 26);
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->legalActions(0).size() == 1);
        CHECK(!m->isLegal({kTurn, 1, {}}));
    }

    // pagat's example: A plays a Queen, B plays a Six and then a Jack, A plays
    // an Ace, B plays 3, 7, King, and A plays 10, 4, 6. B takes the pile.
    Position p;
    p.hands = {{C(kQueen, kHearts), C(kAce, kSpades), C(10, kClubs), C(4, kClubs), C(6, kDiamonds), C(2, kHearts)},
               {C(6, kClubs), C(kJack, kDiamonds), C(3, kClubs), C(7, kSpades), C(kKing, kHearts), C(9, kHearts)}};
    p.turn = 0;
    auto m = family::beggarAt(s, p);
    // The tutorial tip doesn't name the face-down card; it says who would pay.
    CHECK(m->tutorialHelp(0).find("Queen of Hearts") == std::string::npos);
    CHECK(m->tutorialHelp(0).find("If you turn an Ace or court card, B must pay you") != std::string::npos);
    CHECK(m->apply({kTurn, 0, {}}));             // A: Queen, B owes 2
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->apply({kTurn, 1, {}}));             // B: 6 (1 more)
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->apply({kTurn, 1, {}}));             // B: Jack - A must pay 1
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->apply({kTurn, 0, {}}));             // A: Ace - B must pay 4
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->apply({kTurn, 1, {}}));             // 3
    CHECK(m->apply({kTurn, 1, {}}));             // 7
    CHECK(m->apply({kTurn, 1, {}}));             // King - A must pay 3
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->apply({kTurn, 0, {}}));             // 10
    CHECK(m->apply({kTurn, 0, {}}));             // 4
    CHECK(centreCount(*m) == 9);
    CHECK(m->apply({kTurn, 0, {}}));             // 6: the King is paid for
    CHECK(centreCount(*m) == 0);
    CHECK(pileCount(*m, 1) == 11 && pileCount(*m, 0) == 1);
    CHECK(m->waitingOn() == std::vector<int>{1}); // the taker starts again

    // Running out: A turns its last card, an ordinary one: A is out, B wins.
    Position e;
    e.hands = {{C(5, kHearts)}, {C(6, kClubs), C(9, kHearts)}};
    auto em = family::beggarAt(s, e);
    CHECK(em->apply({kTurn, 0, {}}));
    CHECK(em->over());
    CHECK(em->standings() == (std::vector<int>{1, 0}));
    CHECK(em->resultText() == "B wins all the cards!");
    // A turns a Jack as its last card: B must pay. B's payment is ordinary,
    // so A takes the pile back and plays on.
    Position j;
    j.hands = {{C(kJack, kHearts)}, {C(6, kClubs), C(9, kHearts)}};
    auto jm = family::beggarAt(s, j);
    CHECK(jm->apply({kTurn, 0, {}}));
    CHECK(!jm->over());
    CHECK(jm->apply({kTurn, 1, {}}));
    CHECK(!jm->over() && pileCount(*jm, 0) == 2 && jm->waitingOn() == std::vector<int>{0});
    // ... but if the payer has nothing to pay with, the player owed takes the pile and wins.
    Position k;
    k.hands = {{C(kKing, kHearts)}, {C(6, kClubs)}};
    auto km = family::beggarAt(s, k);
    CHECK(km->apply({kTurn, 0, {}}));
    CHECK(km->apply({kTurn, 1, {}}));
    CHECK(km->over() && km->standings().front() == 0 && pileCount(*km, 0) == 2);

    // Three players: the next player pays, and a pay card passes it on.
    Setup s3 = testSetup(g, 3, 1);
    Position t;
    t.hands = {{C(kJack, kHearts), C(2, kClubs)}, {C(kQueen, kClubs), C(3, kClubs)}, {C(4, kClubs), C(5, kClubs), C(8, kHearts)}};
    auto tm = family::beggarAt(s3, t);
    CHECK(tm->apply({kTurn, 0, {}}));             // Jack: B pays 1
    CHECK(tm->waitingOn() == std::vector<int>{1});
    CHECK(tm->apply({kTurn, 1, {}}));             // Queen: C pays 2
    CHECK(tm->waitingOn() == std::vector<int>{2});
    CHECK(tm->apply({kTurn, 2, {}}));
    CHECK(tm->apply({kTurn, 2, {}}));             // paid: B takes 4 cards
    CHECK(pileCount(*tm, 1) == 5 && tm->waitingOn() == std::vector<int>{1});

    // Stopping after a set number of cards: the most cards wins.
    Setup lim = s;
    lim.options[0] = 1; // 300 cards
    auto lm = createMatch(lim);
    int guard = 0;
    while (!lm->over() && ++guard < 2000) CHECK(lm->apply({kTurn, lm->waitingOn()[0], {}}));
    CHECK(lm->over());
    CHECK(pileCount(*lm, lm->standings()[0]) >= pileCount(*lm, lm->standings()[1]));
    // The result box gives each player's cards, and the text says why it stopped.
    CHECK(lm->resultLines()[0].score == std::to_string(pileCount(*lm, lm->standings()[0])) + " cards");
    if (pileCount(*lm, lm->standings()[1]) > 0) // stopped by the limit, not won outright
        CHECK(lm->resultText().find(" cards turned") != std::string::npos);

    // The card limit with three and four players (the soak's option sweep uses two).
    {
        SoakStats st;
        const std::vector<int> o1 = {1}, o2 = {2};
        soakOne(g, 3, 601, 1, st, &o1);
        soakOne(g, 4, 602, 0, st, &o2);
        CHECK(st.games == 2 && st.unfinished == 0);
    }

    // Clicking: the Turn button or your own pile.
    auto cm = family::beggarAt(s, p);
    std::vector<Pick> sel;
    CHECK(!cm->pick(0, sel, {Pick::ZonePick, kZonePile + 1, -1, -1}).act);
    CHECK(cm->pick(0, sel, {Pick::ZonePick, kZonePile, -1, -1}).act);
    const PickResult r = cm->pick(0, sel, {Pick::ButtonPick, -1, -1, kBtnTurn});
    CHECK(r.act && r.action == (Action{kTurn, 0, {}}));
    // Every pile is drawn face down, its owner's too (only the owner's scene
    // holds the top card's value).
    for (const Zone& z : cm->scene(1, {}).zones)
        if (z.id == kZonePile) CHECK(z.cards.back().card == kNoCard);
    for (const Zone& z : cm->scene(0, {}).zones)
        if (z.id == kZonePile) CHECK(z.cards.back().card == C(kQueen, kHearts) && !z.cards.back().up);
}

} // namespace

REGISTER_GAME_TEST("Beggar", beggarTests);
