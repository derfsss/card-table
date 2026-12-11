// Blackjack rule checks, worked out by hand from docs/rules/blackjack.md.
#include <algorithm>
#include <cstdlib>

#include "families/chips/chips.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using chips::BlackjackPosition;

namespace {

enum { kBet = 0, kInsure = 1, kHit = 2, kStand = 3, kDouble = 4, kSplit = 5, kReady = 6 };
enum { kOptDecks = 0, kOptSoft17 = 1, kOptInsurance = 2, kOptRounds = 3, kOptDas = 4 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

// A seat's chips, read from its name plate ("1150 chips - ...").
int chipsOf(const Match& m, int seat) {
    for (const SeatTag& t : m.scene(seat, {}).tags)
        if (t.seat == seat) return std::atoi(t.line2.c_str());
    return -1;
}

std::unique_ptr<Match> at(const Setup& s, std::vector<Card> next, std::vector<int> chipsAt = {}) {
    BlackjackPosition p;
    p.next = std::move(next);
    p.chips = std::move(chipsAt);
    return chips::blackjackAt(s, p);
}

// Choose a bet, then press Deal.
bool bet(Match& m, int seat, int amount) { return m.apply({kBet, seat, {amount}}) && m.apply({kReady, seat, {}}); }

bool betting(const Match& m) {
    for (const Action& a : m.legalActions(m.waitingOn().empty() ? 0 : m.waitingOn()[0]))
        if (a.type == kBet) return true;
    return false;
}

void blackjackTests() {
    const GameInfo& g = blackjackInfo();
    const Setup s = testSetup(g, 1, 1);
    // One seat: the deal goes player, dealer's up card, player, hole card.

    // ---- A blackjack pays 3 to 2 at once ---------------------------------------
    {
        auto m = at(s, {C(kAce, kSpades), C(9, kHearts), C(kKing, kSpades), C(7, kClubs)});
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(!m->isLegal({kBet, 0, {15}}));   // not one of the bet amounts
        CHECK(!m->isLegal({kBet, 0, {2000}})); // more than the chips
        CHECK(!m->isLegal({kHit, 0, {}}));     // no cards yet
        CHECK(!m->isLegal({kReady, 0, {}}));   // no bet chosen yet
        CHECK(m->apply({kBet, 0, {50}}) && m->apply({kBet, 0, {100}})); // a bet may be changed before Deal
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->apply({kReady, 0, {}}));
        CHECK(chipsOf(*m, 0) == 1150);
        CHECK(betting(*m)); // the round is over: the next bet
        CHECK(m->pauseText().find("blackjack, wins 150") != std::string::npos);
    }

    // ---- The dealer stands on soft 17, or hits it (option) ---------------------
    {
        Setup ni = s;
        ni.options[kOptInsurance] = 1; // no insurance question under the Ace
        auto m = at(ni, {C(10, kSpades), C(kAce, kHearts), C(kQueen, kSpades), C(6, kClubs), C(4, kClubs)});
        CHECK(bet(*m, 0, 100));
        CHECK(m->legalActions(0).size() == 3); // hit, stand, double (no pair of ranks)
        // The Hit / Stand step: the prompt names the buttons that work.
        CHECK(m->scene(0, {}).prompt == "You have 20 against the dealer's Ace of Hearts. Hit, stand or double?");
        CHECK(!m->isLegal({kSplit, 0, {}}));   // ten and Queen: not a pair
        CHECK(m->apply({kStand, 0, {}}));
        CHECK(chipsOf(*m, 0) == 1100); // 20 beats the dealer's soft 17
        Setup h17 = ni;
        h17.options[kOptSoft17] = 1;
        auto h = at(h17, {C(10, kSpades), C(kAce, kHearts), C(kQueen, kSpades), C(6, kClubs), C(4, kClubs)});
        CHECK(bet(*h, 0, 100) && h->apply({kStand, 0, {}}));
        CHECK(chipsOf(*h, 0) == 900); // the dealer hits soft 17 and makes 21
        CHECK(h->pauseText().find("Dealer: Ace, 6, 4 = 21") != std::string::npos);
        CHECK(h->pauseText().find("A: 10, Queen = 20, loses 100. Now 900 chips.") != std::string::npos);
        // The next bets: the dealer's old cards are greyed, like the seats', and labelled.
        for (const Zone& z : h->scene(0, {}).zones)
            if (z.label.rfind("Last round", 0) == 0) {
                CHECK(z.label == "Last round: dealer 21");
                for (const SceneCard& c : z.cards) CHECK(c.dim);
            }
        CHECK(sceneText(h->scene(0, {})).find("Last round: dealer 21") != std::string::npos);
    }

    // ---- Double: twice the bet and one card ----------------------------------------
    {
        auto m = at(s, {C(6, kSpades), C(6, kHearts), C(5, kSpades), C(10, kClubs), C(10, kDiamonds), C(9, kClubs)});
        CHECK(bet(*m, 0, 100));
        CHECK(m->apply({kDouble, 0, {}}));
        // 21 against the dealer's 16, who draws a Nine and busts.
        CHECK(chipsOf(*m, 0) == 1200);
        CHECK(m->pauseText().find("21, wins 200") != std::string::npos);
    }

    // ---- Split: two hands, each with the bet --------------------------------------
    {
        auto m = at(s, {C(8, kSpades), C(7, kHearts), C(8, kHearts), C(10, kClubs), C(3, kDiamonds), C(10, kHearts),
                        C(9, kClubs)});
        CHECK(bet(*m, 0, 100));
        CHECK(m->isLegal({kSplit, 0, {}}));
        CHECK(m->apply({kSplit, 0, {}}));
        CHECK(chipsOf(*m, 0) == 800); // two bets out
        // First hand 8 + 3 = 11: doubling after a split is allowed.
        CHECK(m->isLegal({kDouble, 0, {}}));
        CHECK(m->apply({kHit, 0, {}}));   // the Nine: 20
        CHECK(m->apply({kStand, 0, {}})); // on to the second hand, 8 + 10
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->apply({kStand, 0, {}}));
        CHECK(chipsOf(*m, 0) == 1200); // both beat the dealer's 17
        Setup nodas = s;
        nodas.options[kOptDas] = 1;
        auto n = at(nodas, {C(8, kSpades), C(7, kHearts), C(8, kHearts), C(10, kClubs), C(3, kDiamonds), C(10, kHearts)});
        CHECK(bet(*n, 0, 100) && n->apply({kSplit, 0, {}}));
        CHECK(!n->isLegal({kDouble, 0, {}}));
        // Split Aces take one card each and are done; 21 there is not a blackjack.
        auto a = at(s, {C(kAce, kSpades), C(7, kHearts), C(kAce, kHearts), C(10, kClubs), C(kKing, kDiamonds), C(5, kHearts)});
        CHECK(bet(*a, 0, 100));
        // The dealer shows a Seven: no insurance; the Aces may be split.
        CHECK(a->apply({kSplit, 0, {}}));
        CHECK(betting(*a)); // both hands done at once; the dealer stands on 17
        CHECK(chipsOf(*a, 0) == 1000); // 21 (paid 1 to 1) and soft 16 against 17: one win, one loss
        CHECK(a->pauseText().find("21, wins 100") != std::string::npos);
    }

    // ---- Insurance against the dealer's Ace ------------------------------------------
    {
        auto m = at(s, {C(10, kSpades), C(kAce, kHearts), C(9, kSpades), C(kKing, kClubs)});
        CHECK(bet(*m, 0, 100));
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(!m->isLegal({kHit, 0, {}})); // insurance first
        CHECK(m->isLegal({kInsure, 0, {1}}) && m->isLegal({kInsure, 0, {0}}));
        CHECK(m->apply({kInsure, 0, {1}}));
        // The dealer has blackjack: the insurance pays 100, the bet loses 100.
        CHECK(chipsOf(*m, 0) == 1000);
        CHECK(betting(*m));
        auto n = at(s, {C(10, kSpades), C(kAce, kHearts), C(9, kSpades), C(5, kClubs)});
        CHECK(bet(*n, 0, 100) && n->apply({kInsure, 0, {1}}));
        CHECK(chipsOf(*n, 0) == 850); // no dealer blackjack: the 50 is lost, the hand plays on
        CHECK(n->isLegal({kHit, 0, {}}));
    }

    // ---- The dealer peeks under a ten; a bust loses at once; a push ----------------------
    {
        auto m = at(s, {C(10, kSpades), C(kKing, kHearts), C(9, kSpades), C(kAce, kClubs)});
        CHECK(bet(*m, 0, 50));
        CHECK(betting(*m)); // dealer blackjack: no play
        CHECK(chipsOf(*m, 0) == 950);
        auto b = at(s, {C(10, kSpades), C(7, kHearts), C(6, kSpades), C(10, kClubs), C(kKing, kDiamonds)});
        CHECK(bet(*b, 0, 100) && b->apply({kHit, 0, {}}));
        CHECK(chipsOf(*b, 0) == 900);
        auto p = at(s, {C(10, kSpades), C(kKing, kHearts), C(8, kSpades), C(8, kClubs)});
        CHECK(bet(*p, 0, 100) && p->apply({kStand, 0, {}}));
        CHECK(chipsOf(*p, 0) == 1000);
        CHECK(p->pauseText().find("18, push") != std::string::npos);
    }

    // ---- Several players bet at once, in secret -------------------------------------------
    {
        const Setup three = testSetup(g, 3, 5);
        auto m = at(three, {});
        CHECK(m->waitingOn() == (std::vector<int>{0, 1, 2}));
        CHECK(m->apply({kBet, 2, {50}})); // C is still choosing
        CHECK(bet(*m, 1, 200));
        CHECK(m->waitingOn() == (std::vector<int>{0, 2}));
        // A sees that B is ready and C is choosing, but not their amounts.
        const std::string a = sceneText(m->scene(0, {}));
        CHECK(a.find("Bet placed:") != std::string::npos && a.find("Choosing a bet:") != std::string::npos);
        CHECK(a.find("Bet 200:") == std::string::npos && a.find("Bet 50?") == std::string::npos);
        CHECK(sceneText(m->scene(1, {})).find("Bet 200:") != std::string::npos);
        CHECK(!m->isLegal({kBet, 1, {10}})); // B is ready: the bet is final
        CHECK(m->apply({kReady, 2, {}}));
        CHECK(bet(*m, 0, 10));
        CHECK(!betting(*m) || m->pauseId() > 0); // dealt (unless the dealer had blackjack)
    }

    // ---- Going broke, and the end of the game ------------------------------------------
    {
        Setup two = testSetup(g, 2, 3);
        two.options[kOptRounds] = 1; // 5 rounds
        // A has 10 chips and loses them: out. B plays on alone.
        auto m = at(two, {C(10, kSpades), C(10, kHearts), C(10, kClubs), C(6, kSpades), C(7, kHearts), C(9, kClubs)},
                    {10, 1000});
        CHECK(bet(*m, 0, 10) && bet(*m, 1, 10));
        CHECK(m->apply({kStand, 0, {}}) && m->apply({kStand, 1, {}}));
        // The dealer's 19 beats 16 and 17.
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->standings() == (std::vector<int>{1, 0}));
        int guard = 0;
        while (!m->over() && ++guard < 200) {
            const int w = m->waitingOn()[0];
            const auto legal = m->legalActions(w);
            Action a = legal[0];
            for (const Action& x : legal)
                if (x.type == kStand) a = x;
            CHECK(m->apply(a));
        }
        CHECK(m->over());
        CHECK(!m->resultText().empty());
        const auto lines = m->resultLines();
        CHECK(lines.size() == 2 && lines[1].score == "0 chips (out)");
        CHECK(lines[0].score.find(" chips") != std::string::npos);
    }
}

} // namespace

REGISTER_GAME_TEST("Blackjack", blackjackTests);
