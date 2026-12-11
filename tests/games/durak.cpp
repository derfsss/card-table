// Durak rule checks, worked out by hand from docs/rules/durak.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/beatlay/beatlay.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using beatlay::DurakPosition;

namespace {

enum { kAttack = 0, kBeat = 1, kTake = 2, kDone = 3, kTransfer = 4 };
enum { kOptVariant = 0, kOptThrowIn = 1, kOptFirstBout = 2, kOptDeals = 3 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

bool has(const std::vector<Action>& v, const Action& a) { return std::find(v.begin(), v.end(), a) != v.end(); }

size_t handSize(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) return z.cards.size();
    return 0;
}

void durakTests() {
    const GameInfo& g = durakInfo();
    Setup s = testSetup(g, 3, 1);

    // ---- Attack, beat, throw in, beaten off --------------------------------
    // Trumps are Spades (the Nine of Spades under the stock).
    DurakPosition p;
    p.hands = {{C(7, kHearts), C(7, kClubs), C(9, kDiamonds), C(kKing, kClubs), C(6, kSpades), C(10, kHearts)},
               {C(8, kHearts), C(kAce, kClubs), C(6, kDiamonds), C(7, kSpades), C(kJack, kDiamonds), C(10, kClubs)},
               {C(7, kDiamonds), C(8, kClubs), C(kQueen, kHearts), C(8, kSpades), C(6, kHearts), C(9, kClubs)}};
    p.stock = {C(9, kSpades), C(kAce, kHearts), C(kKing, kHearts), C(kQueen, kDiamonds), C(kJack, kHearts)};
    p.attacker = 0;
    auto m = beatlay::durakAt(s, p);
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(!m->isLegal({kDone, 0, {}}));                  // the attacker must lead
    CHECK(m->legalActions(0).size() == 6);               // any card
    CHECK(m->apply({kAttack, 0, {C(7, kHearts)}}));
    CHECK(m->waitingOn() == std::vector<int>{1});        // B defends
    CHECK(!m->isLegal({kBeat, 1, {0, C(kAce, kClubs)}})); // wrong suit, not a trump
    CHECK(!m->isLegal({kBeat, 1, {0, C(6, kDiamonds)}}));
    CHECK(m->isLegal({kBeat, 1, {0, C(8, kHearts)}}));   // higher, same suit
    CHECK(m->isLegal({kBeat, 1, {0, C(7, kSpades)}}));   // any trump
    CHECK(!m->isLegal({kTransfer, 1, {C(7, kSpades)}})); // no passing on in the standard game
    CHECK(m->apply({kBeat, 1, {0, C(8, kHearts)}}));
    // Everything is beaten: A may throw in a Seven or an Eight first.
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->isLegal({kAttack, 0, {C(7, kClubs)}}) && !m->isLegal({kAttack, 0, {C(9, kDiamonds)}}));
    CHECK(m->apply({kAttack, 0, {C(7, kClubs)}}));
    CHECK(m->apply({kBeat, 1, {1, C(10, kClubs)}}));
    // A has no more Sevens, Eights or Tens... the Ten of Hearts: a Ten is on the table now.
    CHECK(m->isLegal({kAttack, 0, {C(10, kHearts)}}));
    CHECK(m->apply({kDone, 0, {}}));
    // C may throw in too (Sevens, Eights, Tens): the Seven of Diamonds.
    CHECK(m->waitingOn() == std::vector<int>{2});
    CHECK(m->isLegal({kAttack, 2, {C(7, kDiamonds)}}) && m->isLegal({kAttack, 2, {C(8, kClubs)}}));
    CHECK(m->apply({kAttack, 2, {C(7, kDiamonds)}}));
    CHECK(m->apply({kBeat, 1, {2, C(kJack, kDiamonds)}}));
    // The main attacker has first say again; both are done.
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->apply({kDone, 0, {}}));
    CHECK(m->waitingOn() == std::vector<int>{2});
    CHECK(m->apply({kDone, 2, {}}));
    // Beaten off: everyone draws back to six (A, then C, then B) while the
    // five-card stock lasts: B gets the last two, the Nine of Spades last.
    CHECK(handSize(*m, 0) == 6 && handSize(*m, 2) == 6 && handSize(*m, 1) == 5);
    CHECK(m->waitingOn() == std::vector<int>{1});
    bool told = false;
    for (const LogLine& l : m->log()) told = told || l.text == "B attacks C next.";
    CHECK(told);

    // ---- Taking: the attackers may add more, then the defender picks up ---
    auto t = beatlay::durakAt(s, p);
    CHECK(t->apply({kAttack, 0, {C(7, kHearts)}}));
    CHECK(t->apply({kTake, 1, {}}));
    CHECK(t->waitingOn() == std::vector<int>{0});
    CHECK(t->apply({kAttack, 0, {C(7, kClubs)}}));        // A gives more...
    CHECK(t->waitingOn() == std::vector<int>{2});        // ...and has no more Sevens: C's turn
    CHECK(t->apply({kAttack, 2, {C(7, kDiamonds)}}));   // nobody has another Seven: B picks up
    CHECK(handSize(*t, 1) == 9);                         // B picked up three
    CHECK(t->waitingOn() == std::vector<int>{2});        // B misses the attack: C attacks A
    // The picked-up cards are known: they stay with B in a hidden copy.
    tabletop::Rng r(5);
    auto hc = t->hiddenCopy(0, r);
    CHECK(hc->apply({kAttack, 2, hc->legalActions(2)[0].args}));

    // ---- The attack can't outnumber the defender's cards ----------------------
    DurakPosition q;
    q.hands = {{C(7, kHearts), C(7, kClubs), C(7, kDiamonds)}, {C(8, kHearts), C(kAce, kSpades)}, {C(6, kClubs)}};
    q.trump = kSpades;
    q.attacker = 0;
    auto qm = beatlay::durakAt(s, q);
    CHECK(qm->apply({kAttack, 0, {C(7, kHearts)}}) && qm->apply({kBeat, 1, {0, C(8, kHearts)}}));
    CHECK(qm->apply({kAttack, 0, {C(7, kClubs)}}) && qm->apply({kBeat, 1, {1, C(kAce, kSpades)}}));
    // B started with two cards and has beaten two: the bout is over (no stock): B is out.
    CHECK(qm->waitingOn() == std::vector<int>{0} || qm->waitingOn() == std::vector<int>{2});
    CHECK(handSize(*qm, 1) == 0);

    // ---- End: the last one holding cards is the fool ----------------------------
    DurakPosition e;
    e.hands = {{C(7, kHearts)}, {C(8, kHearts), C(6, kClubs)}, {}};
    e.trump = kSpades;
    e.attacker = 0;
    auto em = beatlay::durakAt(s, e); // C is already out
    CHECK(em->apply({kAttack, 0, {C(7, kHearts)}}));
    CHECK(em->apply({kBeat, 1, {0, C(8, kHearts)}}));
    // A is out of cards and can't throw in: beaten off, B holds the last card.
    CHECK(em->over());
    CHECK(em->resultText() == "B is the durak - the fool!");
    {
        // Said once in the end-of-deal box, not again at the bottom.
        const std::string pt = em->pauseText();
        const size_t at = pt.find("B is the durak - the fool!");
        CHECK(at != std::string::npos && pt.find("B is the durak - the fool!", at + 1) == std::string::npos);
        const auto rl = em->resultLines();
        CHECK(rl.size() == 3 && rl[0].score == "safe" && rl[1].place == 1 && rl[2].who == "B" && rl[2].score == "the fool");
        // No stock: the trump suit is still named on the table, by an outline.
        bool trumps = false;
        for (const Zone& z : em->scene(0, {}).zones) trumps = trumps || (z.label == "Trumps: Spades" && z.showEmpty);
        CHECK(trumps);
        const auto side = em->scene(0, {}).sidebar;
        CHECK(std::find(side.begin(), side.end(), "Variant: throw-in") != side.end());
    }
    CHECK(em->standings().back() == 1);
    CHECK((em->winners() == std::vector<int>{0, 2} || em->winners() == std::vector<int>{2, 0}));
    // Nobody left holding cards: a draw.
    DurakPosition d;
    d.hands = {{C(7, kHearts)}, {C(8, kHearts)}, {}};
    d.trump = kSpades;
    auto dm = beatlay::durakAt(s, d);
    CHECK(dm->apply({kAttack, 0, {C(7, kHearts)}}) && dm->apply({kBeat, 1, {0, C(8, kHearts)}}));
    CHECK(dm->over() && dm->resultText() == "A draw: nobody is left holding cards.");
    CHECK(dm->winners().size() == 3);

    // ---- Perevodnoy: passing the attack on -------------------------------------------
    Setup pv = s;
    pv.options[kOptVariant] = 1;
    auto pm = beatlay::durakAt(pv, p);
    CHECK(pm->apply({kAttack, 0, {C(7, kHearts)}}));
    CHECK(pm->isLegal({kTransfer, 1, {C(7, kSpades)}}));  // B's Seven passes it on to C
    CHECK(!pm->isLegal({kTransfer, 1, {C(8, kHearts)}}));
    CHECK(pm->apply({kTransfer, 1, {C(7, kSpades)}}));
    CHECK(pm->waitingOn() == std::vector<int>{2});        // C now defends two cards
    CHECK(pm->isLegal({kTransfer, 2, {C(7, kDiamonds)}})); // A holds 5 cards: enough for three
    CHECK(pm->apply({kBeat, 2, {0, C(kQueen, kHearts)}}));
    CHECK(!pm->isLegal({kTransfer, 2, {C(7, kDiamonds)}})); // not after beating a card
    // Too few cards to pass on to.
    DurakPosition f = q;
    f.hands = {{C(7, kHearts), C(7, kClubs)}, {C(7, kDiamonds), C(9, kClubs)}, {C(6, kClubs)}};
    auto fm = beatlay::durakAt(pv, f);
    CHECK(fm->apply({kAttack, 0, {C(7, kHearts)}}));
    CHECK(!fm->isLegal({kTransfer, 1, {C(7, kDiamonds)}})); // C has one card, would face two

    // ---- Throw-in by the defender's neighbours only (4 players) ------------------------
    Setup four = testSetup(g, 4, 1);
    four.options[kOptThrowIn] = 1;
    DurakPosition n4;
    n4.hands = {{C(7, kHearts), C(9, kClubs)}, {C(8, kHearts), C(10, kClubs)}, {C(7, kClubs)}, {C(7, kDiamonds)}};
    n4.trump = kSpades;
    auto nm = beatlay::durakAt(four, n4);
    CHECK(nm->apply({kAttack, 0, {C(7, kHearts)}}) && nm->apply({kBeat, 1, {0, C(8, kHearts)}}));
    CHECK(nm->waitingOn() == std::vector<int>{2});      // C sits left of B: may throw in
    CHECK(nm->apply({kDone, 2, {}}));
    CHECK(!nm->over() && nm->waitingOn() != std::vector<int>{3}); // D (opposite) may not

    // ---- Clicking: a card, then the card it beats ------------------------------------
    auto cm = beatlay::durakAt(s, p);
    CHECK(cm->apply({kAttack, 0, {C(7, kHearts)}}) && cm->apply({kBeat, 1, {0, C(8, kHearts)}}));
    CHECK(cm->apply({kAttack, 0, {C(7, kClubs)}}));
    std::vector<Pick> sel;
    const Scene sc = cm->scene(1, {});
    int ten = -1;
    for (const Zone& z : sc.zones)
        if (z.id == kZoneHand)
            for (int i = 0; i < static_cast<int>(z.cards.size()); ++i)
                if (z.cards[static_cast<size_t>(i)].card == C(10, kClubs)) ten = i;
    PickResult pr = cm->pick(1, sel, {Pick::CardPick, kZoneHand, ten, -1});
    // Only one card is unbeaten and the Ten can only beat it: played at once.
    CHECK(pr.act && pr.action == (Action{kBeat, 1, {1, C(10, kClubs)}}));
    CHECK(has(cm->legalActions(1), {kTake, 1, {}}));
}

} // namespace

REGISTER_GAME_TEST("Durak", durakTests);
