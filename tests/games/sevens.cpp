// Sevens rule checks, worked out by hand from docs/rules/sevens.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using beatlay::SevensPosition;

namespace {

enum { kPlay = 0, kPass = 1 };
enum { kOptPassing = 0, kOptChips = 1, kOptOpening = 2, kOptAces = 3, kOptLength = 4 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

bool has(const std::vector<Action>& v, const Action& a) { return std::find(v.begin(), v.end(), a) != v.end(); }

void sevensTests() {
    const GameInfo& g = sevensInfo();
    Setup s = testSetup(g, 3, 1);

    // ---- Sevens open a row; then one card out from either end ---------------
    SevensPosition p;
    p.hands = {{C(7, kHearts), C(6, kHearts), C(8, kClubs), C(kKing, kSpades)},
               {C(8, kHearts), C(5, kHearts), C(2, kClubs)},
               {C(7, kClubs), C(9, kHearts), C(kAce, kSpades)}};
    p.turn = 0;
    auto m = beatlay::sevensAt(s, p);
    auto legal = m->legalActions(0);
    CHECK(legal.size() == 1 && has(legal, {kPlay, 0, {C(7, kHearts)}})); // only the Seven
    CHECK(!m->isLegal({kPass, 0, {}}));                                    // must play when able
    CHECK(!m->isLegal({kPlay, 0, {C(6, kHearts)}}));                       // no row of hearts yet
    CHECK(!m->isLegal({kPlay, 1, {C(8, kHearts)}}));                       // not B's turn
    CHECK(m->apply({kPlay, 0, {C(7, kHearts)}}));
    CHECK(m->isLegal({kPlay, 1, {C(8, kHearts)}}));
    CHECK(!m->isLegal({kPlay, 1, {C(5, kHearts)}}));                       // the Six must come first
    CHECK(m->apply({kPlay, 1, {C(8, kHearts)}}));
    CHECK(m->isLegal({kPlay, 2, {C(9, kHearts)}}) && m->isLegal({kPlay, 2, {C(7, kClubs)}}));
    CHECK(m->apply({kPlay, 2, {C(7, kClubs)}}));
    CHECK(m->isLegal({kPlay, 0, {C(6, kHearts)}}) && m->isLegal({kPlay, 0, {C(8, kClubs)}}));
    CHECK(m->apply({kPlay, 0, {C(6, kHearts)}}));
    CHECK(m->isLegal({kPlay, 1, {C(5, kHearts)}}));
    CHECK(!m->isLegal({kPass, 1, {}}));
    CHECK(m->apply({kPlay, 1, {C(5, kHearts)}}));
    // C holds the Nine of hearts and the Ace of Spades: only the Nine fits.
    CHECK(m->legalActions(2).size() == 1);
    CHECK(m->apply({kPlay, 2, {C(9, kHearts)}}));
    CHECK(m->apply({kPlay, 0, {C(8, kClubs)}}));
    // B holds only the Two of clubs: a forced pass.
    CHECK((m->legalActions(1) == std::vector<Action>{{kPass, 1, {}}}));
    CHECK(m->apply({kPass, 1, {}}));
    // C has only the Ace of Spades: pass; A's King doesn't fit: pass.
    CHECK(m->apply({kPass, 2, {}}) && m->apply({kPass, 0, {}}));

    // ---- Going out; penalty points a card left; one-hand game ------------------
    SevensPosition e;
    e.hands = {{C(8, kHearts)}, {C(2, kClubs), C(3, kClubs)}, {C(kAce, kSpades)}};
    e.layout = {C(7, kHearts)};
    auto em = beatlay::sevensAt(s, e);
    CHECK(em->apply({kPlay, 0, {C(8, kHearts)}}));
    CHECK(em->over());
    CHECK((em->standings() == std::vector<int>{0, 2, 1}));
    CHECK(em->pauseText().find("B: 2 cards left  +2") != std::string::npos);
    CHECK(em->resultText() == "A wins!");
    const auto rl = em->resultLines();
    CHECK(rl.size() == 3 && rl[0].score == "0 penalty points" && rl[1].score == "1 penalty point" &&
          rl[2].score == "2 penalty points");
    CHECK(em->scene(0, {}).tags[2].line2.find("1 card   1 pt") == 0);
    // The layout's rows name their suits, and the Sevens' column is in the middle.
    for (const Zone& z : em->scene(0, {}).zones) {
        if (z.id == 1) CHECK(z.label == "Clubs" && z.cards.empty() && z.x + kCardW * z.scale / 2 == kScreenW / 2);
        if (z.id == 4) CHECK(z.label == "Hearts");
    }

    // Three hands: totals carry over, the next hand is dealt.
    Setup three = s;
    three.options[kOptLength] = 1;
    auto t3 = beatlay::sevensAt(three, e);
    CHECK(t3->apply({kPlay, 0, {C(8, kHearts)}}));
    CHECK(!t3->over());
    // The set-up hand's dealer is C (right of A); the deal moves on to A, so B starts.
    CHECK(t3->waitingOn() == std::vector<int>{1});

    // ---- Aces low: the Ace goes below the Two --------------------------------------
    SevensPosition a;
    a.hands = {{C(kAce, kClubs), C(kKing, kClubs), C(5, kHearts)}, {C(9, kHearts)}, {C(9, kSpades)}};
    a.layout = {C(7, kClubs), C(6, kClubs), C(5, kClubs), C(4, kClubs), C(3, kClubs), C(2, kClubs), C(8, kClubs),
                C(9, kClubs), C(10, kClubs), C(kJack, kClubs), C(kQueen, kClubs)};
    auto ah = beatlay::sevensAt(s, a);
    CHECK(ah->isLegal({kPlay, 0, {C(kKing, kClubs)}}) && !ah->isLegal({kPlay, 0, {C(kAce, kClubs)}}));
    Setup low = s;
    low.options[kOptAces] = 1;
    auto al = beatlay::sevensAt(low, a);
    CHECK(al->isLegal({kPlay, 0, {C(kKing, kClubs)}}) && al->isLegal({kPlay, 0, {C(kAce, kClubs)}}));
    a.layout.push_back(C(kKing, kClubs));
    a.hands[0] = {C(kAce, kClubs), C(5, kHearts)};
    auto ah2 = beatlay::sevensAt(s, a);
    CHECK(ah2->isLegal({kPlay, 0, {C(kAce, kClubs)}})); // aces high: after the King

    // ---- Passing allowed: by choice, but not when everyone else just passed ----
    Setup opt = s;
    opt.options[kOptPassing] = 1;
    SevensPosition q;
    q.hands = {{C(7, kHearts), C(2, kClubs)}, {C(7, kClubs), C(3, kClubs)}, {C(7, kSpades), C(4, kClubs)}};
    auto qm = beatlay::sevensAt(opt, q);
    CHECK(qm->isLegal({kPass, 0, {}}));
    CHECK(qm->apply({kPass, 0, {}}) && qm->apply({kPass, 1, {}}));
    CHECK(!qm->isLegal({kPass, 2, {}})); // A and B passed: C must play
    CHECK(qm->apply({kPlay, 2, {C(7, kSpades)}}));
    CHECK(qm->isLegal({kPass, 0, {}}));

    // ---- Chips: a chip a pass, the winner takes the pot and a chip a card left --
    Setup ch = s;
    ch.options[kOptChips] = 1;
    SevensPosition c = e;
    c.hands = {{C(8, kHearts), C(9, kHearts)}, {C(2, kClubs), C(3, kClubs)}, {C(kAce, kSpades)}};
    c.pot = 3;
    c.scores = {-1, -1, -1};
    auto cm = beatlay::sevensAt(ch, c);
    CHECK(cm->apply({kPlay, 0, {C(8, kHearts)}}));
    CHECK(cm->apply({kPass, 1, {}}) && cm->apply({kPass, 2, {}})); // pot 5
    CHECK(cm->apply({kPlay, 0, {C(9, kHearts)}}));
    // A: -1 + 5 (pot) + 2 (B) + 1 (C) = 7; B: -1 -1 -2 = -4; C: -1 -1 -1 = -3.
    CHECK(cm->over());
    CHECK(cm->resultText() == "A wins, up 7 chips!");
    CHECK((cm->standings() == std::vector<int>{0, 2, 1}));

    // ---- The Seven of Diamonds opens ---------------------------------------------
    Setup sd = testSetup(g, 4, 5);
    sd.options[kOptOpening] = 1;
    auto dm = createMatch(sd);
    const int first = dm->waitingOn()[0];
    const auto dl = dm->legalActions(first);
    CHECK(dl.size() == 1 && dl[0].args[0] == C(7, kDiamonds));

    // ---- Clicking a bright card plays it ---------------------------------------------
    auto km = beatlay::sevensAt(s, p);
    std::vector<Pick> sel;
    const Scene sc = km->scene(0, {});
    int idx = -1;
    for (const Zone& z : sc.zones)
        if (z.id == kZoneHand)
            for (int i = 0; i < static_cast<int>(z.cards.size()); ++i) {
                const bool seven = z.cards[static_cast<size_t>(i)].card == C(7, kHearts);
                if (seven) idx = i;
                CHECK(z.cards[static_cast<size_t>(i)].dim != seven);
            }
    const PickResult r = km->pick(0, sel, {Pick::CardPick, kZoneHand, idx, -1});
    CHECK(r.act && r.action == (Action{kPlay, 0, {C(7, kHearts)}}));
}

} // namespace

REGISTER_GAME_TEST("Sevens", sevensTests);
