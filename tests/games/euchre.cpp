// Euchre rule checks (docs/rules/euchre.md), worked out by hand.
#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kOrder = 0, kPass = 1, kCall = 2, kDiscard = 3, kDefend = 4, kPlay = 5 };

Card C(int suit, int rank) { return makeCard(suit, rank); }

// Plays the first legal action until the hand ends.
void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 200 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Dealer seat 3; the 9 of Hearts is turned up. Seat 0 holds the five best
// hearts (both bowers, A K Q) and so wins every trick it plays to.
tricks::Rig strongDeal(int a = 0, int b = 0) {
    tricks::Rig r;
    r.dealer = 3;
    r.hands = {{C(kHearts, kJack), C(kDiamonds, kJack), C(kHearts, kAce), C(kHearts, kKing), C(kHearts, kQueen)},
               {C(kClubs, 9), C(kClubs, 10), C(kClubs, kJack), C(kClubs, kQueen), C(kClubs, kKing)},
               {C(kSpades, 9), C(kSpades, 10), C(kSpades, kJack), C(kSpades, kQueen), C(kSpades, kKing)},
               {C(kDiamonds, 9), C(kDiamonds, 10), C(kDiamonds, kQueen), C(kDiamonds, kKing), C(kDiamonds, kAce)}};
    r.turnUp = C(kHearts, 9);
    r.scores = {a, b};
    return r;
}

void euchreTests() {
    const GameInfo& g = euchreInfo();
    const Setup s = testSetup(g, 4, 61);

    // A normal deal: five cards each from 24 (9 to Ace), and an up-card.
    {
        auto m = createMatch(s);
        for (const Zone& z : m->scene(0, {}).zones) {
            if (z.id == kZoneHand) {
                CHECK(z.cards.size() == 5);
                for (const SceneCard& c : z.cards) CHECK(rankOf(c.card) >= 9);
            }
            if (z.id == 1) CHECK(z.cards.size() == 1 && z.cards[0].up && rankOf(z.cards[0].card) >= 9);
        }
    }

    // Maker alone wins all five: 4 points. Seat 0 orders up alone; the dealer
    // (seat 3) takes the 9 of Hearts and throws a card away; seat 2 sits out;
    // seat 1 (left of the lone maker) leads.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        CHECK(m->waitingOn()[0] == 0);
        CHECK(m->apply({kOrder, 0, {1}}));
        CHECK(m->waitingOn()[0] == 3);
        CHECK(m->legalActions(3).size() == 6); // five cards and the 9 of Hearts
        CHECK(m->apply({kDiscard, 3, {C(kDiamonds, 9)}}));
        CHECK(m->apply({kDefend, 1, {0}}));
        CHECK(m->apply({kDefend, 3, {0}}));
        CHECK(m->waitingOn()[0] == 1);
        playOut(*m);
        CHECK(tricks::euchreScores(*m) == (std::vector<int>{4, 0}));
    }
    // With the partner: the same five tricks are a march, 2 points.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        CHECK(m->apply({kOrder, 0, {0}}));
        playOut(*m);
        CHECK(tricks::euchreScores(*m) == (std::vector<int>{2, 0}));
    }
    // Euchred: seat 1 orders up hearts, but seat 0 wins every trick:
    // the defenders score 2; with super euchre (no tricks at all) 4; and
    // a lone defender 4.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        CHECK(m->apply({kPass, 0, {}}));
        CHECK(m->apply({kOrder, 1, {0}}));
        playOut(*m);
        CHECK(tricks::euchreScores(*m) == (std::vector<int>{2, 0}));
        Setup sup = s;
        sup.options[5] = 1;
        auto m2 = tricks::rigEuchre(sup, strongDeal());
        CHECK(m2->apply({kPass, 0, {}}));
        CHECK(m2->apply({kOrder, 1, {0}}));
        playOut(*m2);
        CHECK(tricks::euchreScores(*m2) == (std::vector<int>{4, 0}));
        auto m3 = tricks::rigEuchre(s, strongDeal());
        CHECK(m3->apply({kPass, 0, {}}));
        CHECK(m3->apply({kOrder, 1, {0}}));
        CHECK(m3->apply({kDiscard, 3, {C(kDiamonds, 9)}}));
        CHECK(m3->waitingOn()[0] == 2); // the defender on the maker's left is asked first
        CHECK(m3->apply({kDefend, 2, {0}}));
        CHECK(m3->waitingOn()[0] == 0);
        CHECK(m3->apply({kDefend, 0, {1}})); // seat 0 defends alone; seat 2 sits out
        CHECK(m3->waitingOn()[0] == 1);      // the player on the lone player's left leads
        playOut(*m3);
        CHECK(tricks::euchreScores(*m3) == (std::vector<int>{4, 0}));
    }
    // Three tricks for the makers: 1 point. Traced by hand with the first
    // legal card each time: seat 0 wins with the right bower, the left
    // bower and the Ace of Hearts, then loses two club tricks to seat 1.
    {
        tricks::Rig r;
        r.dealer = 3;
        r.hands = {{C(kHearts, kJack), C(kDiamonds, kJack), C(kHearts, kAce), C(kClubs, 9), C(kSpades, 9)},
                   {C(kClubs, kAce), C(kClubs, kKing), C(kClubs, kQueen), C(kClubs, kJack), C(kClubs, 10)},
                   {C(kDiamonds, 9), C(kDiamonds, 10), C(kDiamonds, kQueen), C(kDiamonds, kKing), C(kDiamonds, kAce)},
                   {C(kSpades, kAce), C(kSpades, kKing), C(kSpades, kQueen), C(kSpades, kJack), C(kSpades, 10)}};
        r.turnUp = C(kHearts, 9);
        auto m = tricks::rigEuchre(s, r);
        CHECK(m->apply({kOrder, 0, {0}}));
        CHECK(m->apply({kDiscard, 3, {C(kSpades, 10)}}));
        CHECK(m->apply({kDefend, 1, {0}}));
        CHECK(m->apply({kDefend, 3, {0}}));
        CHECK(m->waitingOn()[0] == 0);
        // Trick 1: the right bower led; seat 3 must follow with the 9 of Hearts.
        CHECK(m->apply({kPlay, 0, {C(kHearts, kJack)}}));
        CHECK(m->legalActions(1).size() == 5);
        CHECK(m->apply({kPlay, 1, {C(kClubs, kAce)}}));
        CHECK(m->apply({kPlay, 2, {C(kDiamonds, 9)}}));
        CHECK(m->legalActions(3).size() == 1 && m->isLegal({kPlay, 3, {C(kHearts, 9)}}));
        CHECK(m->apply({kPlay, 3, {C(kHearts, 9)}}));
        CHECK(m->waitingOn()[0] == 0);
        // Trick 2: the left bower (Jack of Diamonds) is led: it is a heart, so
        // seat 2's diamonds don't have to follow it.
        CHECK(m->apply({kPlay, 0, {C(kDiamonds, kJack)}}));
        CHECK(m->apply({kPlay, 1, {C(kClubs, kKing)}}));
        CHECK(m->legalActions(2).size() == 4);
        playOut(*m);
        CHECK(tricks::euchreScores(*m) == (std::vector<int>{1, 0}));
    }
    // The left bower must follow a trump lead: hearts trumps, seat 1 holds
    // the Jack of Diamonds and no hearts.
    {
        tricks::Rig r = strongDeal();
        std::swap(r.hands[0][1], r.hands[1][0]); // seat 0 gets the 9 of Clubs, seat 1 the left bower
        auto m = tricks::rigEuchre(s, r);
        CHECK(m->apply({kOrder, 0, {0}}));
        CHECK(m->apply({kDiscard, 3, {C(kDiamonds, 9)}}));
        CHECK(m->apply({kDefend, 1, {0}}));
        CHECK(m->apply({kDefend, 3, {0}}));
        CHECK(m->apply({kPlay, 0, {C(kHearts, kAce)}}));
        CHECK(m->legalActions(1).size() == 1 && m->isLegal({kPlay, 1, {C(kDiamonds, kJack)}}));
        CHECK(!m->isLegal({kPlay, 1, {C(kClubs, 10)}}));
        CHECK(m->apply({kPlay, 1, {C(kDiamonds, kJack)}}));
        CHECK(m->apply({kPlay, 2, {C(kSpades, 9)}}));
        CHECK(m->apply({kPlay, 3, {C(kHearts, 9)}}));
        CHECK(m->waitingOn()[0] == 1); // the left bower beat the Ace
    }
    // Second round: everyone passes; the up-card's suit can't be named; if
    // the dealer passes too, the next player deals.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        for (int p = 0; p < 4; ++p) CHECK(m->apply({kPass, p, {}}));
        CHECK(!m->isLegal({kCall, 0, {kHearts, 0}}));
        CHECK(m->isLegal({kCall, 0, {kSpades, 0}}));
        for (int p = 0; p < 3; ++p) CHECK(m->apply({kPass, p, {}}));
        CHECK(m->isLegal({kPass, 3, {}}));
        CHECK(m->apply({kPass, 3, {}}));
        CHECK(m->waitingOn()[0] == 1); // seat 0 deals now; seat 1 bids first
        // Stick the dealer: the dealer may not pass in the second round.
        Setup st = s;
        st.options[1] = 1;
        auto m2 = tricks::rigEuchre(st, strongDeal());
        for (int p = 0; p < 4; ++p) CHECK(m2->apply({kPass, p, {}}));
        for (int p = 0; p < 3; ++p) CHECK(m2->apply({kPass, p, {}}));
        CHECK(!m2->isLegal({kPass, 3, {}}));
        CHECK(m2->legalActions(3).size() == 6); // three suits, alone or not
    }
    // Options on going alone.
    {
        Setup noAlone = s;
        noAlone.options[2] = 1;
        auto m = tricks::rigEuchre(noAlone, strongDeal());
        CHECK(!m->isLegal({kOrder, 0, {1}}));
        CHECK(m->legalActions(0).size() == 2);
        Setup must = s;
        must.options[4] = 1; // the dealer's partner (seat 1) must go alone
        auto m2 = tricks::rigEuchre(must, strongDeal());
        CHECK(m2->apply({kPass, 0, {}}));
        CHECK(!m2->isLegal({kOrder, 1, {0}}));
        CHECK(m2->apply({kOrder, 1, {1}}));
        // The dealer sits out and doesn't take the card: straight to defending.
        CHECK(m2->waitingOn()[0] == 2);
    }
    // Reaching 10 ends the game.
    {
        auto m = tricks::rigEuchre(s, strongDeal(8, 5));
        CHECK(m->apply({kOrder, 0, {0}}));
        playOut(*m);
        CHECK(m->over());
        CHECK(m->standings() == (std::vector<int>{0, 2, 1, 3}));
        CHECK(m->resultText() == "A and C win 10 to 5!");
        const auto rl = m->resultLines();
        CHECK(rl.size() == 2 && rl[0].who == "A and C" && rl[0].score == "10 points" && rl[1].score == "5 points");
    }
    // Plates show who has passed in this round of bidding.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        auto plate = [&](int seat) {
            for (const SeatTag& t : m->scene(0, {}).tags)
                if (t.seat == seat) return t.line2;
            return std::string("?");
        };
        CHECK(m->apply({kPass, 0, {}}));
        CHECK(m->apply({kPass, 1, {}}));
        CHECK(plate(0) == "passed" && plate(1) == "passed" && plate(2).empty() && plate(3) == "(dealer)");
        CHECK(m->apply({kPass, 2, {}}));
        CHECK(m->apply({kPass, 3, {}})); // the second round: nobody has passed in it yet
        CHECK(plate(0).empty() && plate(3) == "(dealer)");
    }
    // Clicking: Go alone, then Order up gives an alone order.
    {
        auto m = tricks::rigEuchre(s, strongDeal());
        std::vector<Pick> sel;
        CHECK(m->scene(0, sel).buttons.size() == 3);
        CHECK(m->scene(0, sel).buttons[2].label == "Go alone");
        CHECK(!m->pick(0, sel, {Pick::ButtonPick, -1, -1, 3}).act);
        CHECK(m->scene(0, sel).buttons[1].label == "Order up, alone");
        CHECK(m->scene(0, sel).buttons[2].label == "Play with partner");
        const PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 2});
        CHECK(r.act && r.action == (Action{kOrder, 0, {1}}));
        CHECK(!m->tutorialHelp(0).empty());
    }

    if (const int n = duelGames("euchre")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {1, 3, 1, 3}, {2, 3, 2, 3}}) {
            const auto w = duel(g, lv, n);
            printDuel("euchre", lv, w);
        }
    }
}

} // namespace

REGISTER_GAME_TEST("Euchre", euchreTests);
