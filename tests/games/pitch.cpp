// Pitch rule checks (docs/rules/pitch.md), worked out by hand.
#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kBid = 0, kPlay = 1 };
enum { kOptPoints = 0, kOptPartners = 1, kOptSmudge = 2, kOptLength = 3 };

void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

int handSize(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) return static_cast<int>(z.cards.size());
    return -1;
}

Card C(int suit, int rank) { return makeCard(suit, rank); }

// Two players, dealer seat 1, so seat 0 bids first and pitches the Ace of
// Hearts. Playing the first legal card each time: seat 0 wins the two heart
// tricks (High, and Low with the 2), then seat 1 wins every diamond trick
// and Game (10 + 3 + 4 + 2 = 19 card points against 4). No Jack of Hearts
// is dealt. Seat 0: 2 points, seat 1: 1.
classic::Rig splitHand(std::vector<int> scores) {
    classic::Rig r;
    r.dealer = 1;
    r.hands = {{C(kHearts, kAce), C(kHearts, 2), C(kDiamonds, 3), C(kDiamonds, 4), C(kDiamonds, 5), C(kDiamonds, 6)},
               {C(kClubs, 9), C(kClubs, 8), C(kDiamonds, 10), C(kDiamonds, kKing), C(kDiamonds, kAce), C(kDiamonds, kQueen)}};
    r.scores = std::move(scores);
    return r;
}

std::vector<int> bidAndPlay(int bid, std::vector<int> scores, bool* over = nullptr) {
    auto m = classic::rigPitch(testSetup(pitchInfo(), 2, 3), splitHand(std::move(scores)));
    CHECK(m->apply({kBid, 0, {bid}}));
    CHECK(m->apply({kBid, 1, {0}}));
    CHECK(m->waitingOn() == std::vector<int>{0});
    playOut(*m);
    if (over) *over = m->over();
    return classic::pitchScores(*m);
}

void pitchTests() {
    const GameInfo& g = pitchInfo();

    // Six cards each; nine in the 10-point game (seven with seven players).
    {
        auto m = createMatch(testSetup(g, 4, 9));
        for (int s = 0; s < 4; ++s) CHECK(handSize(*m, s) == 6);
        Setup s = testSetup(g, 4, 9);
        s.options[kOptPoints] = 1;
        auto t = createMatch(s);
        CHECK(handSize(*t, 0) == 9);
        Setup s7 = testSetup(g, 7, 9);
        s7.options[kOptPoints] = 1;
        CHECK(handSize(*createMatch(s7), 3) == 7);
    }

    // Bidding: one round, each bid higher; the dealer may take the bid at
    // the same number, and must bid if everyone else passed.
    {
        classic::Rig r = splitHand({});
        r.dealer = 3;
        r.hands = {r.hands[0], r.hands[1], r.hands[0], r.hands[1]};
        auto m = classic::rigPitch(testSetup(g, 4, 3), r);
        CHECK(m->legalActions(0).size() == 5); // pass, 2, 3, 4, Smudge
        CHECK(m->apply({kBid, 0, {3}}));
        CHECK(!m->isLegal({kBid, 1, {3}}));
        CHECK(!m->isLegal({kBid, 1, {2}}));
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->apply({kBid, 2, {0}}));
        CHECK(m->isLegal({kBid, 3, {3}})); // the dealer steals
        CHECK(m->apply({kBid, 3, {3}}));
        CHECK(m->waitingOn() == std::vector<int>{3}); // and pitches
        // Everyone passes: the dealer must bid.
        auto p = classic::rigPitch(testSetup(g, 4, 3), r);
        for (int s = 0; s < 3; ++s) CHECK(p->apply({kBid, s, {0}}));
        CHECK(!p->isLegal({kBid, 3, {0}}));
        CHECK(p->isLegal({kBid, 3, {2}}));
        // Smudge off: bids 2 to 4 only.
        Setup ns = testSetup(g, 4, 3);
        ns.options[kOptSmudge] = 1;
        CHECK(classic::rigPitch(ns, r)->legalActions(0).size() == 4);
    }

    // The dealer's prompt says it may take the bid at the same number (its
    // buttons include it); the others' says "more than". Smudge is explained.
    {
        classic::Rig r = splitHand({});
        r.dealer = 3;
        r.hands = {r.hands[0], r.hands[1], r.hands[0], r.hands[1]};
        auto m = classic::rigPitch(testSetup(g, 4, 3), r);
        bool smudge = false;
        for (const Button& b : m->scene(0, {}).buttons) smudge |= b.label == "Smudge (all 6 tricks)";
        CHECK(smudge);
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(m->scene(1, {}).prompt == "Your bid: more than 2, or pass.");
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->apply({kBid, 2, {0}}));
        const Scene sc = m->scene(3, {});
        CHECK(sc.prompt == "You are the dealer: take the bid at 2, bid higher, or pass.");
        CHECK(!sc.buttons.empty() && sc.buttons[1].label == "2");
        bool dealer = false;
        for (const SeatTag& t : sc.tags) dealer |= t.seat == 3 && t.line2.find("(dealer)") != std::string::npos;
        CHECK(dealer);
    }

    // The result box: a score on every line, the winner (who went out) first.
    {
        bool over = false;
        auto m = classic::rigPitch(testSetup(g, 2, 3), splitHand({9, 10}));
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(m->apply({kBid, 1, {0}}));
        playOut(*m);
        over = m->over();
        CHECK(over);
        const auto lines = m->resultLines();
        CHECK(lines.size() == 2 && lines[0].score == "11 points" && lines[0].place == 1);
        CHECK(lines.size() == 2 && lines[1].score == "11 points" && lines[1].place == 2);
        CHECK(m->resultText().find("made the bid to reach 11") != std::string::npos);
    }

    // Scoring as traced above: bid 2 made, bid 3 set back.
    CHECK(bidAndPlay(2, {}) == (std::vector<int>{2, 1}));
    CHECK(bidAndPlay(3, {}) == (std::vector<int>{-3, 1}));
    // Only the bidder can go out: 10 + 2 wins; the other side's 11 doesn't.
    {
        bool over = false;
        CHECK(bidAndPlay(2, {10, 10}, &over) == (std::vector<int>{12, 11}));
        CHECK(over);
        CHECK(bidAndPlay(3, {0, 10}, &over) == (std::vector<int>{-3, 11}));
        CHECK(!over);
    }

    // Following: with trumps led you must follow trumps; with another suit
    // led you may follow it or trump, but not throw a third suit.
    {
        classic::Rig r;
        r.dealer = 1;
        r.hands = {{C(kSpades, kAce), C(kDiamonds, 3), C(kClubs, 2)},
                   {C(kSpades, 2), C(kSpades, 3), C(kDiamonds, 4)}};
        auto m = classic::rigPitch(testSetup(g, 2, 3), r);
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->apply({kPlay, 0, {C(kSpades, kAce)}}));
        CHECK(m->legalActions(1).size() == 2);
        CHECK(!m->isLegal({kPlay, 1, {C(kDiamonds, 4)}}));
        CHECK(m->apply({kPlay, 1, {C(kSpades, 2)}}));
        CHECK(m->apply({kPlay, 0, {C(kDiamonds, 3)}}));
        CHECK(m->isLegal({kPlay, 1, {C(kSpades, 3)}}));
        CHECK(m->isLegal({kPlay, 1, {C(kDiamonds, 4)}}));
    }

    // Trumping a plain lead while holding that suit proves no void: the
    // others' guesses may still put a diamond in seat 1's hand.
    {
        classic::Rig r;
        r.dealer = 3;
        r.hands = {{C(kSpades, kAce), C(kDiamonds, 2), C(kHearts, 4)},
                   {C(kSpades, 3), C(kSpades, 6), C(kDiamonds, kKing)},
                   {C(kSpades, 4), C(kClubs, 7), C(kClubs, 8)},
                   {C(kSpades, 5), C(kClubs, 9), C(kClubs, 10)}};
        auto m = classic::rigPitch(testSetup(g, 4, 3), r);
        CHECK(m->apply({kBid, 0, {2}}));
        for (int s = 1; s < 4; ++s) CHECK(m->apply({kBid, s, {0}}));
        for (int s = 0; s < 4; ++s) CHECK(m->apply(m->legalActions(s)[0])); // spades: seat 0 wins
        CHECK(m->apply({kPlay, 0, {C(kDiamonds, 2)}}));
        CHECK(m->apply({kPlay, 1, {C(kSpades, 6)}})); // trumps, still holding the King of Diamonds
        tabletop::Rng rng(3);
        int diamonds = 0;
        for (int k = 0; k < 40; ++k)
            for (const Zone& z : m->hiddenCopy(2, rng)->scene(1, {}).zones)
                if (z.id == kZoneHand)
                    for (const SceneCard& c : z.cards) diamonds += suitOf(c.card) == kDiamonds;
        CHECK(diamonds > 0);
        CHECK(m->tutorialHelp(2).find("you may always trump") != std::string::npos ||
              m->tutorialHelp(2).find("You have no") != std::string::npos);
    }

    // 10 points: the off-jack and the jokers are trumps, ranked Jack,
    // off-jack, jokers, 10. Seat 0 pitches the Jack of Hearts; seat 1 must
    // follow with the Jack of Diamonds (the off-jack) or a joker. Seat 0
    // takes Jack and off-jack; seat 1's joker beats the 10 of Hearts.
    // Seat 0: High (Jack), Low (held: the 10), Jack, off-jack = 4.
    // Seat 1: the joker and Game (10 against 2) = 2.
    {
        Setup s = testSetup(g, 2, 3);
        s.options[kOptPoints] = 1;
        classic::Rig r;
        r.dealer = 1;
        r.hands = {{C(kHearts, kJack), C(kHearts, 10)}, {C(kDiamonds, kJack), kJoker}};
        auto m = classic::rigPitch(s, r);
        CHECK(m->legalActions(0).size() == 10); // pass, 2..10
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(!m->isLegal({kBid, 1, {2}})); // no stealing in the 10-point game
        CHECK(m->apply({kBid, 1, {0}}));
        CHECK(m->apply({kPlay, 0, {C(kHearts, kJack)}}));
        CHECK(m->legalActions(1).size() == 2);
        playOut(*m);
        CHECK(classic::pitchScores(*m) == (std::vector<int>{4, 2}));
    }

    // 9 points: the five of trumps is worth 5 to whoever wins it.
    {
        Setup s = testSetup(g, 2, 3);
        s.options[kOptPoints] = 2;
        classic::Rig r;
        r.dealer = 1;
        r.hands = {{C(kHearts, 5), C(kClubs, 2)}, {C(kHearts, 6), C(kClubs, 3)}};
        auto m = classic::rigPitch(s, r);
        CHECK(m->apply({kBid, 0, {2}}));
        CHECK(m->apply({kBid, 1, {0}}));
        playOut(*m);
        // Seat 1 wins both tricks: High (6), Low (the 5, captured), the 5 (5);
        // Game is tied at 0. Seat 0 bid 2 and won nothing: -2.
        CHECK(classic::pitchScores(*m) == (std::vector<int>{-2, 7}));
    }

    // Partners: two sides, scores per side; the winners are a pair.
    {
        Setup s = testSetup(g, 4, 5);
        s.options[kOptPartners] = 1;
        auto m = createMatch(s);
        CHECK(classic::pitchScores(*m).size() == 2);
        CHECK(m->winners().size() == 2);
        CHECK(classic::pitchScores(*createMatch(testSetup(g, 4, 5))).size() == 4);
    }

    // Clicking a bid button bids.
    {
        auto m = createMatch(testSetup(g, 4, 9));
        const int w = m->waitingOn()[0];
        std::vector<Pick> sel;
        const PickResult r = m->pick(w, sel, {Pick::ButtonPick, -1, -1, 102});
        CHECK(r.act && r.action.type == kBid && r.action.args[0] == 2);
        CHECK(!m->tutorialHelp(w).empty());
    }

    if (const int n = duelGames("pitch")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {2, 3, 2, 3}, {1, 3, 1, 3}})
            printDuel("pitch", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Pitch", pitchTests);
