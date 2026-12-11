// Old Maid rule checks, worked out by hand from docs/rules/oldmaid.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using family::Position;

namespace {

enum { kDraw = 0 };
enum { kOptOdd = 0, kOptPairs = 1, kOptResult = 2 };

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

void oldMaidTests() {
    const GameInfo& g = oldMaidInfo();
    tabletop::Rng rng(5);

    // ---- The deal: 51 cards, pairs put down, nobody keeps a pair -------------
    for (int n = 3; n <= 6; ++n) {
        Setup s = testSetup(g, n, 40 + static_cast<std::uint64_t>(n));
        auto m = createMatch(s);
        size_t held = 0;
        for (int k = 0; k < n; ++k) {
            const auto h = handOf(*m, k);
            held += h.size();
            for (size_t i = 0; i < h.size(); ++i)
                for (size_t j = i + 1; j < h.size(); ++j) CHECK(rankOf(h[i]) != rankOf(h[j]));
            CHECK(!hasCard(h, C(kQueen, kClubs))); // taken out
        }
        CHECK(held % 2 == 1); // pairs gone from 51 cards: an odd number left
        CHECK(m->waitingOn() == std::vector<int>{0}); // seat 0 draws first, from the dealer
    }

    // ---- Drawing from the player on the right --------------------------------
    Setup s = testSetup(g, 3, 1);
    Position p;
    p.hands = {{C(5, kClubs), C(9, kHearts)},
               {C(5, kSpades), C(kQueen, kHearts), C(7, kDiamonds)},
               {C(9, kSpades), C(kQueen, kSpades), C(7, kClubs)}};
    p.turn = 0;
    auto m = family::oldMaidAt(s, p);
    CHECK(m->legalActions(0).size() == 3); // three cards in C's hand (the seat on A's right)
    CHECK(!m->isLegal({kDraw, 0, {3}}));
    CHECK(!m->isLegal({kDraw, 1, {0}}));   // not B's turn
    // A draws C's 9 of Spades: it pairs A's 9 of Hearts.
    CHECK(m->apply({kDraw, 0, {0}}));
    CHECK(handOf(*m, 0) == std::vector<Card>{C(5, kClubs)});
    CHECK(handOf(*m, 2).size() == 2);
    // Then B draws from A, A's last card: A is safe; it pairs B's 5.
    CHECK(m->waitingOn() == std::vector<int>{1});
    CHECK(m->legalActions(1).size() == 1);
    CHECK(m->apply({kDraw, 1, {0}}));
    CHECK(handOf(*m, 0).empty() && handOf(*m, 1).size() == 2);
    CHECK(m->scene(2, {}).tags[0].line2 == "Safe");
    // Your hand is shown sorted by rank (the order held is unchanged).
    {
        Position q;
        q.hands = {{C(9, kClubs), C(kKing, kHearts), C(5, kSpades)}, {C(2, kClubs)}, {C(3, kClubs)}};
        auto qm = family::oldMaidAt(s, q);
        CHECK(handOf(*qm, 0) == (std::vector<Card>{C(5, kSpades), C(9, kClubs), C(kKing, kHearts)}));
    }
    // C draws from B (A is out, so B is the nearest holder on C's right).
    CHECK(m->waitingOn() == std::vector<int>{2});
    CHECK(m->legalActions(2).size() == 2);
    // C's hidden copy keeps C's own hand.
    for (int k = 0; k < 5; ++k) CHECK(handOf(*m->hiddenCopy(2, rng), 2) == handOf(*m, 2));

    // ---- The end: the holder of the last Queen loses --------------------------
    Position e;
    e.hands = {{C(kQueen, kHearts)}, {C(kQueen, kSpades), C(kQueen, kDiamonds)}};
    e.turn = 0;
    Setup s2 = testSetup(g, 2, 1);
    auto em = family::oldMaidAt(s2, e);
    // A draws one of B's Queens: it pairs and A is out. B keeps the other.
    CHECK(em->apply({kDraw, 0, {0}}));
    CHECK(em->over());
    CHECK(em->standings() == (std::vector<int>{0, 1}));
    CHECK(em->winners() == std::vector<int>{0});
    CHECK(em->resultText() == "B is left with the Old Maid and loses!");
    CHECK(em->resultLines()[0].score == "went out 1st" && em->resultLines()[1].score == "left with the Old Maid");
    // Reversed: the holder wins.
    Setup rv = s2;
    rv.options[kOptResult] = 1;
    auto rm = family::oldMaidAt(rv, e);
    CHECK(rm->apply({kDraw, 0, {1}}));
    CHECK(rm->over() && rm->standings().front() == 1 && rm->winners() == std::vector<int>{1});

    // ---- Pairs by colour: the Queen of Hearts doesn't pair the Queen of Spades --
    Setup col = s2;
    col.options[kOptPairs] = 1;
    Position cp;
    cp.hands = {{C(kQueen, kHearts), C(4, kClubs)}, {C(kQueen, kSpades), C(kQueen, kDiamonds), C(4, kSpades)}};
    cp.turn = 0;
    auto cm = family::oldMaidAt(col, cp);
    CHECK(cm->apply({kDraw, 0, {0}})); // the Queen of Spades: no pair for a red Queen
    CHECK(handOf(*cm, 0).size() == 3);
    // Black Peter: the Jack of Spades is the odd card.
    Setup bp = testSetup(g, 3, 9);
    bp.options[kOptOdd] = 1;
    bp.options[kOptPairs] = 1;
    auto bm = createMatch(bp);
    CHECK(bm != nullptr);
    if (bm)
        for (int k = 0; k < 3; ++k) CHECK(!hasCard(handOf(*bm, k), C(kJack, kClubs)));

    // ---- Six players with Black Peter, colour pairs and the reversed rule ---------------
    {
        SoakStats st;
        const std::vector<int> all = {1, 1, 1};
        soakOne(g, 6, 801, 1, st, &all);
        soakOne(g, 3, 802, 0, st, &all);
        CHECK(st.games == 2 && st.unfinished == 0);
    }

    // ---- Clicking a card in the giver's hand -----------------------------------
    auto km = family::oldMaidAt(s, p);
    std::vector<Pick> sel;
    CHECK(!km->pick(0, sel, {Pick::CardPick, kZoneOpponent + 1, 0, -1}).act); // B isn't on A's right
    const PickResult r = km->pick(0, sel, {Pick::CardPick, kZoneOpponent + 2, 2, -1});
    CHECK(r.act && r.action == (Action{kDraw, 0, {2}}));
}

} // namespace

REGISTER_GAME_TEST("Old Maid", oldMaidTests);
