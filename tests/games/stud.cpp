// Seven-Card Stud rule checks, worked out by hand from docs/rules/stud.md.
#include <algorithm>
#include <cstdlib>

#include "cards/table.hpp"
#include "families/poker/poker.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using poker::StudPosition;

namespace {

enum { kFold = 0, kCheck = 1, kCall = 2, kRaise = 3, kBringIn = 4 };
enum { kOptStakes = 0, kOptLength = 1, kOptChips = 2, kOptBetting = 3, kOptPairBig = 4 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

int chipsOf(const Match& m, int seat) {
    for (const SeatTag& t : m.scene(seat, {}).tags)
        if (t.seat == seat) return std::atoi(t.line2.c_str());
    return -1;
}

std::vector<int> raises(const Match& m, int seat) {
    std::vector<int> v;
    for (const Action& a : m.legalActions(seat))
        if (a.type == kRaise) v.push_back(a.args[0]);
    return v;
}

// Check (or bring in, or call) round by round until the hand is over.
void checkDown(Match& m) {
    const int pid = m.pauseId();
    int guard = 0;
    while (!m.over() && m.pauseId() == pid && ++guard < 100) {
        const int w = m.waitingOn()[0];
        const auto legal = m.legalActions(w);
        Action a = legal[0];
        if (a.type == kFold) a = {kCall, w, {}};
        CHECK(m.apply(a));
    }
}

void studTests() {
    const GameInfo& g = studInfo();
    CHECK(g.maxSeats == 7 && g.options[kOptBetting].key == "betting" && g.options[kOptBetting].def == 2);

    // ---- Antes, and the bring-in from the lowest card showing (Clubs lowest) -------------
    {
        const Setup s = testSetup(g, 3, 1);
        StudPosition p;
        // Third card up: A shows the Two of Hearts, B the Two of Clubs, C the Nine of Diamonds.
        p.cards = {{C(kAce, kSpades), C(kAce, kHearts), C(2, kHearts), C(2, kDiamonds), C(5, kSpades)},
                   {C(kKing, kSpades), C(kKing, kHearts), C(2, kClubs), C(kKing, kDiamonds), C(6, kSpades)},
                   {C(kQueen, kSpades), C(kQueen, kHearts), C(9, kDiamonds), C(kAce, kClubs), C(7, kSpades)}};
        auto m = poker::studAt(s, p);
        CHECK(chipsOf(*m, 0) == 990 && chipsOf(*m, 1) == 990 && chipsOf(*m, 2) == 990);
        CHECK(m->waitingOn() == std::vector<int>{1});
        CHECK(m->isLegal({kBringIn, 1, {}}) && !m->isLegal({kCheck, 1, {}}) && !m->isLegal({kFold, 1, {}}));
        CHECK(raises(*m, 1) == std::vector<int>{40}); // or complete the bet
        CHECK(!m->isLegal({kRaise, 1, {30}}));
        CHECK(m->scene(1, {}).prompt == "You have the lowest card showing: bring in for 20, or complete to a full bet of 40?");
        CHECK(m->apply({kBringIn, 1, {}}));
        CHECK(m->scene(2, {}).prompt == "20 to call (the bring-in). Fold, call or complete to a full bet of 40?");
        // The cards showing are named in full in the log.
        bool named = false;
        for (const LogLine& l : m->log())
            named = named || l.text == "Third street, face up: B gets the 2 of Clubs, C the 9 of Diamonds, A the 2 of Hearts."
;
        CHECK(named);
        // C may call the bring-in, complete to 40 or fold.

        CHECK(m->isLegal({kCall, 2, {}}) && m->isLegal({kFold, 2, {}}) && raises(*m, 2) == std::vector<int>{40});
        CHECK(m->apply({kRaise, 2, {40}}));
        CHECK(m->log().back().text == "C completes the bet to 40.");
        CHECK(m->apply({kCall, 0, {}}));
        // The completion reopens the betting for the bring-in.
        CHECK(raises(*m, 1) == std::vector<int>{80});
        CHECK(m->apply({kCall, 1, {}}));
        // Fourth street: A shows a pair of Twos and bets first; a pair showing allows the big bet.
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(raises(*m, 0) == (std::vector<int>{40, 80}));
        CHECK(m->apply({kRaise, 0, {80}}));
        CHECK(raises(*m, 1) == std::vector<int>{160}); // raises are big now
        CHECK(m->apply({kCall, 1, {}}) && m->apply({kCall, 2, {}}));
        // Fifth street: the big bet; A still shows the best (a pair of Twos).
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(raises(*m, 0) == std::vector<int>{80});
        // Nobody sees another's face-down cards.
        for (const Zone& z : m->scene(2, {}).zones)
            if (z.id == kZoneOpponent + 0) {
                int down = 0;
                for (const SceneCard& c : z.cards) {
                    if (!c.up) CHECK(c.card == kNoCard);
                    down += !c.up;
                }
                CHECK(down == 2 && z.cards.size() == 5);
            }
    }

    // ---- The option: small bet only on fourth street ---------------------------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptPairBig] = 1;
        StudPosition p;
        p.cards = {{C(kAce, kSpades), C(kAce, kHearts), C(2, kHearts), C(2, kDiamonds)},
                   {C(kKing, kSpades), C(kKing, kHearts), C(3, kClubs), C(kKing, kDiamonds)}};
        auto m = poker::studAt(s, p);
        CHECK(m->apply({kBringIn, 0, {}}) && m->apply({kCall, 1, {}}));
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(raises(*m, 0) == std::vector<int>{40});
    }

    // ---- Too few cards for seventh street: one shared card for everyone ----------------
    {
        const Setup s = testSetup(g, 2, 1);
        StudPosition p;
        p.cards = {{C(kAce, kSpades), C(kAce, kHearts), C(kAce, kDiamonds), C(kAce, kClubs), C(2, kSpades), C(3, kSpades)},
                   {C(kKing, kSpades), C(kKing, kHearts), C(kKing, kDiamonds), C(kKing, kClubs), C(2, kClubs), C(3, kClubs)}};
        p.stock = {C(9, kHearts)};
        auto m = poker::studAt(s, p);
        CHECK(m->waitingOn() == std::vector<int>{1}); // the King showing is lower than the Ace
        checkDown(*m);
        const std::string t = pauseAll(*m);
        // The shared card is in every row, with the face-up cards; face-down ones first.
        CHECK(t.find("A: [AS AH AD AC 9H] 3S 2S - four Aces (2+3) *") != std::string::npos);
        CHECK(t.find("B: [KS KH KD KC 9H] 3C 2C - four Kings (2+3)\n") != std::string::npos);

        CHECK(t.find("A wins the pot") != std::string::npos && t.find("four Aces") != std::string::npos);
        bool said = false;
        for (const LogLine& l : m->log()) said = said || l.text.find("one shared card") != std::string::npos;
        CHECK(said);
    }

    // ---- No limit: the bring-in may be completed to any amount ------------------------------
    {
        Setup s = testSetup(g, 2, 1);
        s.options[kOptBetting] = 0;
        StudPosition p;
        p.cards = {{C(kAce, kSpades), C(kAce, kHearts), C(2, kHearts)}, {C(kKing, kSpades), C(kKing, kHearts), C(3, kClubs)}};
        auto m = poker::studAt(s, p);
        CHECK(m->isLegal({kRaise, 0, {40}}) && m->isLegal({kRaise, 0, {300}}) && !m->isLegal({kRaise, 0, {39}}));
        CHECK(m->isLegal({kRaise, 0, {990}})); // all in
    }

    // ---- Seven players: every up card is on the table ------------------------------------
    {
        const Setup s = testSetup(g, 7, 3);
        auto m = createMatch(s);
        int ups = 0;
        for (const Zone& z : m->scene(-1, {}).zones)
            for (const SceneCard& c : z.cards) ups += c.up && c.card != kNoCard;
        CHECK(ups == 7);
    }
}

} // namespace

REGISTER_GAME_TEST("Seven-Card Stud", studTests);
