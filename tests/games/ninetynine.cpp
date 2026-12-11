// Ninety-Nine rule checks (docs/rules/ninetynine.md), worked out by hand.
#include "cards/table.hpp"
#include "families/classictricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

enum { kBidCards = 0, kPremium = 1, kPlay = 2 };
enum { kOptPremiums = 0, kOptMatch = 1 };

Card C(int suit, int rank) { return makeCard(suit, rank); }

bool sidebarHas(const Scene& sc, const std::string& line) {
    for (const std::string& l : sc.sidebar)
        if (l == line) return true;
    return false;
}

int handSize(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) return static_cast<int>(z.cards.size());
    return -1;
}

void playOut(Match& m) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() == startPause; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Three players, five cards each, no trumps, dealer seat 2. After the bids
// seat 0 holds the Ace and King of Spades and takes both tricks; seats 1
// and 2 must follow with low spades. Bids: seat 0 the Queen of Hearts and
// two diamonds (2: made), seat 1 three diamonds (0: made), seat 2 the Jack
// of Spades and two diamonds (1: failed). Two made it: 20 each, plus a
// point a trick: 22, 20, 0.
classic::Rig fiveCards(std::vector<int> scores = {}) {
    classic::Rig r;
    r.dealer = 2;
    r.hands = {{C(kSpades, kAce), C(kSpades, kKing), C(kHearts, kQueen), C(kDiamonds, 6), C(kDiamonds, 7)},
               {C(kSpades, 6), C(kSpades, 7), C(kDiamonds, 8), C(kDiamonds, 9), C(kDiamonds, 10)},
               {C(kSpades, 8), C(kSpades, 9), C(kSpades, kJack), C(kDiamonds, kJack), C(kDiamonds, kQueen)}};
    r.scores = std::move(scores);
    return r;
}

void bid(Match& m) {
    CHECK(m.apply({kBidCards, 0, {C(kHearts, kQueen), C(kDiamonds, 6), C(kDiamonds, 7)}}));
    CHECK(m.apply({kBidCards, 1, {C(kDiamonds, 8), C(kDiamonds, 9), C(kDiamonds, 10)}}));
    CHECK(m.apply({kBidCards, 2, {C(kSpades, kJack), C(kDiamonds, kJack), C(kDiamonds, kQueen)}}));
}

// Bids, then premiums {seat 0, seat 1, seat 2} (until the phase ends), then play.
std::vector<int> deal(std::vector<int> premiums, Setup s, std::vector<int> start = {}, Match** keep = nullptr) {
    static std::unique_ptr<Match> held;
    held = classic::rigNinetyNine(s, fiveCards(std::move(start)));
    Match& m = *held;
    bid(m);
    for (size_t i = 0; i < premiums.size() && m.waitingOn() == std::vector<int>{static_cast<int>(i)} &&
                       !m.legalActions(static_cast<int>(i)).empty() && m.legalActions(static_cast<int>(i))[0].type == kPremium;
         ++i)
        CHECK(m.apply({kPremium, static_cast<int>(i), {premiums[i]}}));
    playOut(m);
    if (keep) *keep = &m;
    return classic::ninetyNineScores(m);
}

void ninetyNineTests() {
    const GameInfo& g = ninetyNineInfo();
    const Setup s3 = testSetup(g, 3, 4);

    // The deal: 12 cards each from 36 (three players), 13 from 52 (four);
    // everyone chooses bid cards at once; no trumps in the first deal.
    {
        auto m = createMatch(s3);
        for (int s = 0; s < 3; ++s) CHECK(handSize(*m, s) == 12);
        CHECK(m->waitingOn().size() == 3);
        CHECK(m->legalActions(0).size() == 220); // 12 choose 3
        CHECK(sidebarHas(m->scene(0, {}), "Trumps: none"));
        for (const Zone& z : m->scene(0, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards) CHECK(rankOf(c.card) >= 6);
        auto m4 = createMatch(testSetup(g, 4, 4));
        CHECK(handSize(*m4, 2) == 13);
        CHECK(m4->legalActions(0).size() == 286);
    }

    // Bid cards: three different cards from the hand.
    {
        auto m = classic::rigNinetyNine(s3, fiveCards());
        CHECK(!m->isLegal({kBidCards, 0, {C(kHearts, kQueen), C(kHearts, kQueen), C(kDiamonds, 7)}}));
        CHECK(!m->isLegal({kBidCards, 0, {C(kHearts, kQueen), C(kDiamonds, 8), C(kDiamonds, 7)}}));
        bid(*m);
        // Premiums in turn from the dealer's left: seat 0 may pass, declare or reveal.
        CHECK(m->waitingOn() == std::vector<int>{0});
        CHECK(m->legalActions(0).size() == 3);
        CHECK(m->apply({kPremium, 0, {1}}));
        // After a declaration only a reveal (or pass) is left.
        CHECK(!m->isLegal({kPremium, 1, {1}}));
        CHECK(m->isLegal({kPremium, 1, {2}}));
        // Seat 1 sees seat 0's declared bid cards face up, seat 2's face down.
        for (const Zone& z : m->scene(1, {}).zones) {
            if (z.id == 10) CHECK(z.cards.size() == 3 && z.cards[0].up);
            if (z.id == 12) CHECK(z.cards.size() == 3 && !z.cards[0].up && z.cards[0].card == kNoCard);
        }
    }

    // Scoring, as traced above.
    CHECK(deal({0, 0, 0}, s3) == (std::vector<int>{22, 20, 0}));
    // Seat 0 declares and makes it: 30 more.
    CHECK(deal({1, 0, 0}, s3) == (std::vector<int>{52, 20, 0}));
    // Seat 1 reveals over the declaration and makes it: 60 to seat 1 only.
    CHECK(deal({1, 2}, s3) == (std::vector<int>{22, 80, 0}));
    // Seat 2 declares and fails: each other player scores the 30.
    CHECK(deal({0, 0, 1}, s3) == (std::vector<int>{52, 50, 0}));
    // Next deal's trumps: two made their bids, so hearts.
    {
        Match* m = nullptr;
        deal({0, 0, 0}, s3, {}, &m);
        CHECK(sidebarHas(m->scene(0, {}), "Trumps: Hearts"));
    }
    // A revealed hand is face up to the others during play.
    {
        auto m = classic::rigNinetyNine(s3, fiveCards());
        bid(*m);
        CHECK(m->apply({kPremium, 0, {2}}));
        CHECK(m->waitingOn() == std::vector<int>{0}); // a reveal ends the premiums; seat 0 leads
        bool seen = false;
        for (const Zone& z : m->scene(1, {}).zones)
            if (z.id == kZoneOpponent + 0) seen = z.cards.size() == 2 && z.cards[0].up;
        CHECK(seen);
    }
    // Options: declare only (no reveal); no premiums (straight to play).
    {
        Setup s = s3;
        s.options[kOptPremiums] = 1;
        auto m = classic::rigNinetyNine(s, fiveCards());
        bid(*m);
        CHECK(m->legalActions(0).size() == 2);
        s.options[kOptPremiums] = 2;
        auto n = classic::rigNinetyNine(s, fiveCards());
        bid(*n);
        CHECK(n->legalActions(0)[0].type == kPlay);
    }
    // 100 ends the game.
    {
        Match* m = nullptr;
        CHECK(deal({0, 0, 0}, s3, {90, 0, 0}, &m) == (std::vector<int>{112, 20, 0}));
        CHECK(m->over());
        CHECK(m->resultText() == "A wins with 112 points!");
    }
    // A rubber goes on after the first game.
    {
        Setup s = s3;
        s.options[kOptMatch] = 1;
        Match* m = nullptr;
        CHECK(deal({0, 0, 0}, s, {90, 0, 0}, &m) == (std::vector<int>{0, 0, 0}));
        CHECK(!m->over());
        CHECK(sidebarHas(m->scene(0, {}), "Game 2 of 3"));
        CHECK(sidebarHas(m->scene(0, {}), "A: 0, earlier games 212"));
    }
    // The end-of-deal box breaks each score down; C declared a bid of 1 and failed.
    {
        Match* m = nullptr;
        CHECK(deal({0, 0, 1}, s3, {}, &m) == (std::vector<int>{52, 50, 0}));
        CHECK(m->pauseText().find("2 tricks + 20 bonus + 30 (C failed) = +52") != std::string::npos);
        CHECK(m->pauseText().find("0 tricks + 20 bonus + 30 (C failed) = +50") != std::string::npos);
    }
    // Each bid lies by its owner, its value shown only to the owner; the
    // dealer is marked in words.
    {
        auto m = classic::rigNinetyNine(s3, fiveCards());
        bid(*m);
        const Scene sc = m->scene(0, {});
        for (const Zone& z : sc.zones) {
            if (z.id == 10) CHECK(z.label == "Your bid: 2" && z.y > 560);
            if (z.id == 11) CHECK(z.label == "Bid cards" && z.x < 300 && !z.cards[0].up);
            if (z.id == 12) CHECK(z.label == "Bid cards" && z.x > 900);
        }
        bool dealer = false;
        for (const SeatTag& t : sc.tags) dealer |= t.seat == 2 && t.line2.find("(dealer)") != std::string::npos;
        CHECK(dealer);
    }

    // Clicking three cards then Bid.
    {
        auto m = createMatch(s3);
        std::vector<Pick> sel;
        for (int i = 0; i < 3; ++i) m->pick(0, sel, {Pick::CardPick, kZoneHand, i, -1});
        const PickResult r = m->pick(0, sel, {Pick::ButtonPick, -1, -1, 1});
        CHECK(r.act && r.action.type == kBidCards && m->isLegal(r.action));
        CHECK(!m->tutorialHelp(0).empty());
    }

    if (const int n = duelGames("ninetynine")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1}, {2, 3, 2}, {1, 3, 1}})
            printDuel("ninetynine", lv, duel(g, lv, n));
    }
}

} // namespace

REGISTER_GAME_TEST("Ninety-Nine", ninetyNineTests);
