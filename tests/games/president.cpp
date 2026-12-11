// President rule checks, worked out by hand from docs/rules/president.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using shedding::Position;

namespace {

enum { kPlay = 0, kPass = 1, kGive = 2 };
enum { kOptTwos = 0, kOptJokers = 1, kOptExchange = 2, kOptPassing = 3, kOptLength = 4 };

Card C(int rank, int suit) { return makeCard(suit, rank); }
int power(Card c) { return rankOf(c) == 2 ? 15 : rankOf(c); }

void presidentTests() {
    const GameInfo& g = presidentInfo();
    Setup s = testSetup(g, 4, 1);

    // ---- Leading and beating with the same number of higher cards ----------
    Position p;
    p.hands = {{C(3, kClubs), C(3, kDiamonds), C(7, kHearts), C(kKing, kSpades), C(2, kClubs)},
               {C(4, kClubs), C(4, kDiamonds), C(9, kHearts), C(kAce, kSpades)},
               {C(5, kClubs), C(5, kDiamonds), C(5, kHearts), C(kQueen, kSpades)},
               {C(6, kClubs), C(8, kDiamonds), C(kJack, kHearts), C(2, kDiamonds)}};
    p.turn = 0;
    auto m = shedding::presidentAt(s, p);
    CHECK(!m->isLegal({kPass, 0, {}}));                                 // the leader must play
    CHECK(!m->isLegal({kPlay, 0, {C(3, kClubs), C(7, kHearts)}}));       // not a set
    CHECK(m->legalActions(0).size() == 6); // 3C, 3D, the pair, 7, K, 2
    CHECK(m->apply({kPlay, 0, {C(3, kClubs), C(3, kDiamonds)}}));
    // B may only beat the pair with a higher pair (4s), or pass.
    auto legal = m->legalActions(1);
    CHECK(legal.size() == 2);
    CHECK(!m->isLegal({kPlay, 1, {C(kAce, kSpades)}}));                // a single can't beat a pair
    CHECK(m->apply({kPlay, 1, {C(4, kClubs), C(4, kDiamonds)}}));
    CHECK(m->legalActions(2).size() == 4);                             // three pairs of 5s, or pass
    CHECK(!m->isLegal({kPlay, 2, {C(5, kClubs), C(5, kDiamonds), C(5, kHearts)}})); // three can't beat two
    CHECK(m->apply({kPlay, 2, {C(5, kClubs), C(5, kDiamonds)}}));
    // Everyone else passes: the trick is cleared and C leads again.
    CHECK(m->apply({kPass, 3, {}}) && m->apply({kPass, 0, {}}));
    CHECK(m->waitingOn() == std::vector<int>{1}); // B passed nothing yet: still in
    CHECK(m->apply({kPass, 1, {}}));
    CHECK(m->waitingOn() == std::vector<int>{2});
    CHECK(!m->isLegal({kPass, 2, {}}));
    CHECK(m->isLegal({kPlay, 2, {C(kQueen, kSpades)}}));

    // ---- Twos high (standard) or low -------------------------------------------
    Position t;
    t.hands = {{C(9, kClubs), C(2, kClubs), C(3, kHearts)}, {C(kAce, kSpades), C(4, kClubs)}, {C(6, kHearts)}, {C(7, kHearts)}};
    auto th = shedding::presidentAt(s, t);
    CHECK(th->apply({kPlay, 0, {C(9, kClubs)}}) && th->apply({kPlay, 1, {C(kAce, kSpades)}}));
    CHECK(th->apply({kPass, 2, {}}) && th->apply({kPass, 3, {}}));
    CHECK(th->scene(0, {}).tags[2].line2 == "1 card  0 pts  passed");
    CHECK(th->isLegal({kPlay, 0, {C(2, kClubs)}})); // the 2 beats the Ace
    Setup lo = s;
    lo.options[kOptTwos] = 1;
    auto tl = shedding::presidentAt(lo, t);
    CHECK(tl->apply({kPlay, 0, {C(9, kClubs)}}) && tl->apply({kPlay, 1, {C(kAce, kSpades)}}));
    CHECK(tl->apply({kPass, 2, {}}) && tl->apply({kPass, 3, {}}));
    CHECK(!tl->isLegal({kPlay, 0, {C(2, kClubs)}})); // twos low: the 2 is the lowest card

    // ---- Passing: may play again, or out until the next lead -----------------------
    Position q;
    q.hands = {{C(9, kClubs), C(kKing, kClubs)}, {C(3, kClubs), C(kAce, kClubs)}, {C(10, kClubs), C(4, kClubs)}, {C(5, kClubs), C(6, kClubs)}};
    auto qa = shedding::presidentAt(s, q);
    CHECK(qa->apply({kPlay, 0, {C(9, kClubs)}}) && qa->apply({kPass, 1, {}}) && qa->apply({kPlay, 2, {C(10, kClubs)}}));
    CHECK(qa->apply({kPass, 3, {}}) && qa->apply({kPass, 0, {}}));
    CHECK(qa->waitingOn() == std::vector<int>{1}); // B passed before, may play now
    CHECK(qa->isLegal({kPlay, 1, {C(kAce, kClubs)}}));
    Setup po = s;
    po.options[kOptPassing] = 1;
    auto qb = shedding::presidentAt(po, q);
    CHECK(qb->apply({kPlay, 0, {C(9, kClubs)}}) && qb->apply({kPass, 1, {}}) && qb->apply({kPlay, 2, {C(10, kClubs)}}));
    CHECK(qb->apply({kPass, 3, {}}) && qb->apply({kPass, 0, {}}));
    CHECK(qb->waitingOn() == std::vector<int>{2}); // B is out of this trick: cleared, C leads
    CHECK(!qb->isLegal({kPass, 2, {}}));

    // ---- Going out, titles, points and the exchange ----------------------------
    Position e;
    e.hands = {{C(3, kClubs)}, {C(4, kClubs)}, {C(5, kClubs)}, {C(6, kClubs), C(7, kClubs)}};
    auto em = shedding::presidentAt(s, e);
    CHECK(em->apply({kPlay, 0, {C(3, kClubs)}}));   // A out: President
    CHECK(em->apply({kPlay, 1, {C(4, kClubs)}}));   // B out: Vice-President
    CHECK(em->apply({kPlay, 2, {C(5, kClubs)}}));   // C out; D is left: Scum
    CHECK(em->pauseText().find("1. A - President:  +2") != std::string::npos);
    CHECK(em->pauseText().find("2. B - Vice-President:  +1") != std::string::npos);
    CHECK(em->pauseText().find("4. D - Scum:  +0") != std::string::npos);
    CHECK(!em->over());
    // Next hand: the Scum (D) has given their best card to the President (A),
    // who now gives one back; nobody else waits.
    CHECK(em->waitingOn() == std::vector<int>{0});
    const Scene a = em->scene(0, {}), d = em->scene(3, {});
    size_t aCards = 0, dCards = 0;
    std::vector<Card> dHand;
    for (const Zone& z : a.zones)
        if (z.id == kZoneHand) aCards = z.cards.size();
    for (const Zone& z : d.zones)
        if (z.id == kZoneHand) {
            dCards = z.cards.size();
            for (const SceneCard& c : z.cards) dHand.push_back(c.card);
        }
    CHECK(aCards == 14 && dCards == 12);
    Card given = kNoCard;
    for (const LogLine& l : em->log())
        if (l.seat == 3 && l.text.rfind("You gave ", 0) == 0)
            for (Card c = 0; c < 52; ++c)
                if (l.text == "You gave " + cardName(c) + " to A.") given = c;
    CHECK(given != kNoCard);
    for (Card c : dHand) CHECK(power(c) <= power(given)); // it was D's highest
    CHECK(em->legalActions(0).size() == 14);
    CHECK(em->apply(em->legalActions(0)[0]));
    CHECK(em->waitingOn() == std::vector<int>{0}); // the President leads
    CHECK(em->scene(3, {}).zones.size() > 0);

    // The two-card exchange: two from the Scum, one from the Vice-Scum.
    Setup two = s;
    two.options[kOptExchange] = 1;
    auto e2 = shedding::presidentAt(two, e);
    CHECK(e2->apply({kPlay, 0, {C(3, kClubs)}}) && e2->apply({kPlay, 1, {C(4, kClubs)}}) && e2->apply({kPlay, 2, {C(5, kClubs)}}));
    CHECK((e2->waitingOn() == std::vector<int>{0, 1}));     // President and Vice-President at once
    CHECK(!e2->isLegal(e2->legalActions(1)[0].args.size() == 1 ? Action{kGive, 1, {}} : Action{kGive, 1, {0, 1}}));
    CHECK(e2->legalActions(0)[0].args.size() == 2 && e2->legalActions(1)[0].args.size() == 1);

    // One-hand game: over after the hand; ties at 0 go by finishing place.
    Setup one = s;
    one.options[kOptLength] = 3;
    auto o = shedding::presidentAt(one, e);
    CHECK(o->apply({kPlay, 0, {C(3, kClubs)}}) && o->apply({kPlay, 1, {C(4, kClubs)}}) && o->apply({kPlay, 2, {C(5, kClubs)}}));
    CHECK(o->over());
    CHECK((o->standings() == std::vector<int>{0, 1, 2, 3}));
    // Tied on points: the last hand decides, and both share first place in the box.
    Position et = e;
    et.scores = {0, 1, 0, 0};
    auto ot = shedding::presidentAt(one, et);
    CHECK(ot->apply({kPlay, 0, {C(3, kClubs)}}) && ot->apply({kPlay, 1, {C(4, kClubs)}}) && ot->apply({kPlay, 2, {C(5, kClubs)}}));
    CHECK(ot->over() && ot->resultText() == "A wins on the last hand, tied on 2 points.");
    const auto tie = ot->resultLines();
    CHECK(tie.size() == 4 && tie[0].who == "A" && tie[0].place == 1 && tie[1].place == 1 && tie[1].score == "2 points");
    // First to 11: A at 10 becomes President again and wins.
    e.scores = {10, 9, 0, 0};
    auto w = shedding::presidentAt(s, e);
    CHECK(w->apply({kPlay, 0, {C(3, kClubs)}}) && w->apply({kPlay, 1, {C(4, kClubs)}}) && w->apply({kPlay, 2, {C(5, kClubs)}}));
    CHECK(w->over() && w->resultText() == "A wins with 12 points (game to 11)!");
    const auto wl = w->resultLines();
    CHECK(wl.size() == 4 && wl[0].score == "12 points" && wl[1].score == "10 points");
    CHECK(wl[2].score == "0 points" && wl[2].place == 3 && wl[3].place == 3); // equal scores share a place
    // The plates: one short line each (no role in brackets, no "1 cards").
    for (const SeatTag& t : w->scene(0, {}).tags) CHECK(t.line2.find('(') == std::string::npos);

    // ---- The player whose play stands has gone out: the next player leads ----
    Position x;
    x.hands = {{C(kKing, kClubs)}, {C(3, kClubs), C(4, kClubs)}, {C(5, kClubs), C(6, kClubs)}, {C(7, kClubs), C(8, kClubs)}};
    auto xm = shedding::presidentAt(s, x);
    CHECK(xm->apply({kPlay, 0, {C(kKing, kClubs)}})); // A is out
    CHECK(xm->apply({kPass, 1, {}}) && xm->apply({kPass, 2, {}}) && xm->apply({kPass, 3, {}}));
    CHECK(xm->waitingOn() == std::vector<int>{1});
    CHECK(!xm->isLegal({kPass, 1, {}}));

    // ---- Clicking: two cards of a rank, then Play --------------------------------
    auto cm = shedding::presidentAt(s, p);
    std::vector<Pick> sel;
    const Scene sc = cm->scene(0, {});
    for (const Zone& z : sc.zones)
        if (z.id == kZoneHand) {
            CHECK(z.cards.size() == 5 && z.cards[0].card == C(3, kClubs) && z.cards[1].card == C(3, kDiamonds));
        }
    cm->pick(0, sel, {Pick::CardPick, kZoneHand, 0, -1});
    cm->pick(0, sel, {Pick::CardPick, kZoneHand, 1, -1});
    const PickResult r = cm->pick(0, sel, {Pick::ButtonPick, -1, -1, 1});
    CHECK(r.act && r.action.args.size() == 2);
}

} // namespace

REGISTER_GAME_TEST("President", presidentTests);
