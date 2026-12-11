// Cribbage rule checks (docs/rules/cribbage.md), worked out by hand.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "cards/table.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

namespace ct::cribtest {
int showScore(const std::vector<Card>& hand, Card starter, bool isCrib);
int pegScore(const std::vector<Card>& seq);
std::unique_ptr<Match> makeTest(const Setup& s, int dealer, const std::vector<std::vector<Card>>& hands,
                                const std::vector<Card>& stock, Card starter, const std::vector<int>& scores);
int score(const Match& m, int seat);
} // namespace ct::cribtest

using namespace ct;

namespace {

enum { kDiscard = 0, kCut = 1, kPlay = 2, kGo = 3, kClaim = 4 };
enum { kZPlay = 3, kZPlayed = 10 };

// "5H", "10C", "AS", "JD"
Card C(const std::string& s) {
    const char su = s.back();
    const std::string r = s.substr(0, s.size() - 1);
    int rank = 0;
    if (r == "A") rank = kAce;
    else if (r == "K") rank = kKing;
    else if (r == "Q") rank = kQueen;
    else if (r == "J") rank = kJack;
    else rank = std::atoi(r.c_str());
    const int suit = su == 'C' ? kClubs : su == 'D' ? kDiamonds : su == 'H' ? kHearts : kSpades;
    return makeCard(suit, rank);
}
std::vector<Card> H(std::initializer_list<const char*> l) {
    std::vector<Card> v;
    for (const char* s : l) v.push_back(C(s));
    return v;
}

// The rest of the pack, less the given cards.
std::vector<Card> stockWithout(const std::vector<std::vector<Card>>& used) {
    std::vector<Card> v;
    for (Card c : makeDeck()) {
        bool u = false;
        for (const auto& h : used) u = u || std::find(h.begin(), h.end(), c) != h.end();
        if (!u) v.push_back(c);
    }
    return v;
}

std::unique_ptr<Match> deal(const Setup& s, int dealer, const std::vector<std::vector<Card>>& hands, Card starter,
                            const std::vector<int>& scores = {}) {
    auto all = hands;
    return cribtest::makeTest(s, dealer, hands, stockWithout(all), starter, scores);
}

void play(Match& m, int seat, const char* card) {
    const Action a{kPlay, seat, {C(card)}};
    if (!m.isLegal(a)) std::printf("  cribbage: %s can't play %s\n", std::string(1, char('A' + seat)).c_str(), card);
    CHECK(m.apply(a));
}

void cribTests() {
    const GameInfo& g = cribbageInfo();
    using cribtest::pegScore;
    using cribtest::showScore;

    // ---- The show ----
    CHECK(showScore(H({"5C", "5D", "5S", "JH"}), C("5H"), false) == 29); // the best hand
    CHECK(showScore(H({"5C", "5D", "5S", "JH"}), C("5H"), true) == 29);
    CHECK(showScore(H({"5C", "5D", "5S", "JH"}), C("KC"), false) == 20); // 7 fifteens 14 + pair royal 6, no nob
    CHECK(showScore(H({"5C", "5D", "5S", "JH"}), C("KH"), false) == 21); // and his nob
    CHECK(showScore(H({"7C", "7D", "8S", "8H"}), C("9H"), false) == 24); // 4 fifteens, 2 pairs, 4 runs of 3
    CHECK(showScore(H({"AH", "3H", "7H", "9H"}), C("KS"), false) == 4);  // a flush in hand
    CHECK(showScore(H({"AH", "3H", "7H", "9H"}), C("KS"), true) == 0);   // but not in the crib
    CHECK(showScore(H({"AH", "3H", "7H", "9H"}), C("KH"), true) == 5);   // five in the crib
    CHECK(showScore(H({"AH", "3H", "7H", "9H"}), C("KH"), false) == 5);
    CHECK(showScore(H({"JH", "2C", "4D", "6S"}), C("9H"), false) == 5);  // 6+9, 2+4+9, his nob
    CHECK(showScore(H({"JH", "2C", "4D", "6S"}), C("9C"), false) == 4);  // no nob
    CHECK(showScore(H({"10C", "JD", "QS", "KH"}), C("5C"), false) == 4 * 2 + 4); // four fifteens, run of 4
    CHECK(showScore(H({"AC", "2D", "3S", "4H"}), C("5C"), false) == 2 + 5);       // 1+2+3+4+5, run of 5
    CHECK(showScore(H({"2C", "4D", "6S", "8H"}), C("QC"), false) == 0);           // all even: no fifteen
    // Nobody can hold 19, 25, 26 or 27; 29 is the most.
    {
        tabletop::Rng r(7);
        bool bad = false;
        int most = 0;
        for (int k = 0; k < 20000; ++k) {
            std::vector<Card> d = makeDeck();
            r.shuffle(d);
            const int v = showScore({d[0], d[1], d[2], d[3]}, d[4], false);
            bad = bad || v == 19 || v == 25 || v == 26 || v == 27 || v > 29;
            most = std::max(most, v);
        }
        CHECK(!bad);
        CHECK(most >= 16);
    }

    // ---- The play ----
    CHECK(pegScore(H({"4C", "6D", "5S"})) == 2 + 3);         // fifteen and a run of 3
    CHECK(pegScore(H({"3C", "3D", "3S"})) == 6);             // pair royal
    CHECK(pegScore(H({"2C", "2D", "2S", "2H"})) == 12);      // double pair royal
    CHECK(pegScore(H({"7C", "8D"})) == 2);                   // fifteen
    CHECK(pegScore(H({"5C", "3D", "4S", "2H"})) == 4);       // run of 4 in any order
    CHECK(pegScore(H({"5C", "3D", "3S", "4H"})) == 2);       // fifteen; 3 3 4 is no run
    CHECK(pegScore(H({"6C", "3D", "3S", "4H"})) == 0);       // nor here
    CHECK(pegScore(H({"10C", "JD", "QS"})) == 3);            // run, not a pair (10 and J are not alike)
    CHECK(pegScore(H({"KC", "KD", "AS", "10H"})) == 2);      // thirty-one
    CHECK(pegScore(H({"JC", "QD"})) == 0);

    // ---- A hand: thirty-one, last card, the show and the crib ----
    // Seat 1 deals; seat 0 (pone) keeps K Q A 2, seat 1 keeps K 10 9 8. The
    // starter is the 3 of diamonds.
    // Play: 0 KC 10, 1 KH 20 pair (1: 2), 0 AH 21, 1 10D 31 (1: 2); 0 leads
    // QD 10, 1 9S 19, 0 2H 21, 1 8S 29, last card (1: 1).
    // Show: seat 0: K+2+3, Q+2+3, A-2-3 = 7. Seat 1: 8-9-10 = 3. Crib 5S 5D
    // 4C 7C + 3D: 5+7+3 twice, a pair of fives, 3-4-5 twice = 12.
    auto hand1 = [&](Match& m) {
        CHECK(m.waitingOn().size() == 2);
        CHECK(!m.isLegal({kDiscard, 0, {C("KC")}}));           // two cards
        CHECK(!m.isLegal({kDiscard, 0, {C("KC"), C("KC")}}));  // the same card twice
        CHECK(!m.isLegal({kDiscard, 0, {C("KC"), C("KH")}}));  // not in the hand
        CHECK(m.apply({kDiscard, 0, {C("5S"), C("5D")}}));
        CHECK(!m.isLegal({kDiscard, 0, {C("KC"), C("QD")}}));  // already done
        CHECK(m.apply({kDiscard, 1, {C("4C"), C("7C")}}));
        CHECK(m.waitingOn() == std::vector<int>{0});           // the pone cuts
        CHECK(!m.isLegal({kCut, 1, {}}));
        CHECK(m.apply({kCut, 0, {}}));
        CHECK(m.waitingOn() == std::vector<int>{0});           // and leads
        CHECK(!m.isLegal({kPlay, 1, {C("KH")}}));
        play(m, 0, "KC");
        play(m, 1, "KH");
        CHECK(cribtest::score(m, 1) == 2);
        play(m, 0, "AH");
        CHECK(!m.isLegal({kPlay, 1, {C("KD")}}));
        play(m, 1, "10D");
        CHECK(cribtest::score(m, 1) == 4);
        CHECK(m.waitingOn() == std::vector<int>{0});
        play(m, 0, "QD");
        play(m, 1, "9S");
        play(m, 0, "2H");
    };
    {
        auto m = deal(testSetup(g, 2, 5), 1,
                      {H({"KC", "QD", "AH", "2H", "5S", "5D"}), H({"KH", "10D", "9S", "8S", "4C", "7C"})}, C("3D"));
        // Before any card is played: the play's label sits over its empty
        // slot, and "Played" isn't shown over nothing.
        for (const Zone& z : m->scene(0, {}).zones) {
            if (z.id == kZPlay) CHECK(z.cards.empty() && z.w == 72 && z.label == "The play");
            if (z.id == kZPlayed) CHECK(z.cards.empty() && z.label.empty());
        }
        for (const SeatTag& t : m->scene(0, {}).tags)
            CHECK(t.line2 == (t.seat == 1 ? "Score 0 (dealer)" : "Score 0"));
        hand1(*m);
        for (const Zone& z : m->scene(0, {}).zones)
            if (z.id == kZPlayed) CHECK(z.cards.size() == 4 && z.label == "Played");
        play(*m, 1, "8S"); // last card, then the show
        CHECK(cribtest::score(*m, 0) == 7);
        CHECK(cribtest::score(*m, 1) == 5 + 3 + 12);
        CHECK(m->pauseId() == 1);
        // The end-of-hand box: the hands counted as rows of cards, then how each scored.
        {
            const auto& rows = m->pauseRows();
            CHECK(rows.size() == 3);
            CHECK(rows.size() == 3 && rows[0].name == "A's hand" && rows[0].rest.size() == 4 && rows[0].text == "7 points");
            CHECK(rows.size() == 3 && rows[2].name == "B's crib" && rows[2].text == "12 points");
            CHECK(m->pauseText().find("The starter: the 3 of Diamonds") != std::string::npos);
            CHECK(m->pauseAfter().find("A's hand: ") != std::string::npos);
        }
        if (std::getenv("CRIB_DUMP")) {
            for (const LogLine& l : m->log()) std::printf("  log%s: %s\n", l.seat < 0 ? "" : l.seat ? " (B)" : " (A)", l.text.c_str());
            std::printf("  pause:\n%s\n", m->pauseText().c_str());
        }
        CHECK(m->waitingOn().size() == 2); // the next hand: seat 0 deals
    }

    // ---- Muggins: points overlooked go to the opponent; over-claims are cut ----
    {
        Setup s = testSetup(g, 2, 5);
        s.options[1] = 1;
        auto m = deal(s, 1, {H({"KC", "QD", "AH", "2H", "5S", "5D"}), H({"KH", "10D", "9S", "8S", "4C", "7C"})}, C("3D"));
        hand1(*m);
        play(*m, 1, "8S");
        CHECK(m->waitingOn() == std::vector<int>{0}); // the pone counts first
        CHECK(!m->isLegal({kClaim, 1, {3}}));
        CHECK(m->apply({kClaim, 0, {5}}));           // 7 in fact: seat 1 takes 2
        CHECK(cribtest::score(*m, 0) == 5);
        CHECK(cribtest::score(*m, 1) == 5 + 2);
        CHECK(m->apply({kClaim, 1, {3}}));
        CHECK(m->waitingOn() == std::vector<int>{1}); // then the crib
        CHECK(m->apply({kClaim, 1, {14}}));          // 12 in fact: seat 0 takes the 2 too many
        CHECK(cribtest::score(*m, 1) == 5 + 2 + 3 + 12);
        CHECK(cribtest::score(*m, 0) == 5 + 2);
        CHECK(m->waitingOn().size() == 2);
        if (std::getenv("CRIB_DUMP")) {
            for (const LogLine& l : m->log()) std::printf("  log%s: %s\n", l.seat < 0 ? "" : l.seat ? " (B)" : " (A)", l.text.c_str());
            std::printf("  pause:\n%s\n", m->pauseText().c_str());
        }
    }

    // ---- Go: the other player plays on; 31 after a go is 2, not 3 ----
    // Seat 0 keeps KC QC 9D AH, seat 1 KH 9S 8S 7S; starter 5H.
    // 0 KC 10, 1 KH 20 pair (1: 2), 0 QC 30, 1 can't: Go; 0 AH 31 (0: 2).
    // 1 leads 9S 9, 0 9D 18 pair (0: 2), 1 8S 26; seat 0 is out of cards and
    // 7S won't fit: 1 scores the go (1: 1), then leads 7S: last card (1: 1).
    auto goHand = [&](Match& m) {
        CHECK(m.apply({kDiscard, 0, {C("2D"), C("3D")}}));
        CHECK(m.apply({kDiscard, 1, {C("4S"), C("6C")}}));
        CHECK(m.apply({kCut, 0, {}}));
        play(m, 0, "KC");
        play(m, 1, "KH");
        play(m, 0, "QC");
        CHECK(m.waitingOn() == std::vector<int>{1});
        CHECK(!m.isLegal({kPlay, 1, {C("7S")}}));
        CHECK(m.isLegal({kGo, 1, {}}));
        CHECK(!m.isLegal({kGo, 0, {}}));
        CHECK(m.apply({kGo, 1, {}}));
        CHECK(m.waitingOn() == std::vector<int>{0});
        play(m, 0, "AH");
        CHECK(m.waitingOn() == std::vector<int>{1});
        play(m, 1, "9S");
        play(m, 0, "9D");
        play(m, 1, "8S");
        CHECK(m.waitingOn() == std::vector<int>{1});
        CHECK(!m.isLegal({kGo, 1, {}})); // a new count: 7S may be led
    };
    {
        auto m = deal(testSetup(g, 2, 6), 1,
                      {H({"KC", "QC", "9D", "AH", "2D", "3D"}), H({"KH", "9S", "8S", "7S", "4S", "6C"})}, C("5H"));
        goHand(*m);
        CHECK(cribtest::score(*m, 0) == 4);
        CHECK(cribtest::score(*m, 1) == 3);
        play(*m, 1, "7S");
        // Show: seat 0 K+5, Q+5, 9+A+5 = 6: 10. Seat 1 7+8, K+5, 7-8-9 = 7: 4 + 7.
        // Crib 2D 3D 4S 6C + 5H: 4+5+6, 2+3+4+6, run 2-3-4-5-6 = 9.
        CHECK(cribtest::score(*m, 0) == 10);
        CHECK(cribtest::score(*m, 1) == 4 + 7 + 9);
    }

    // ---- The pone counts first and can win before the dealer counts ----
    {
        auto m = deal(testSetup(g, 2, 6), 1,
                      {H({"KC", "QC", "9D", "AH", "2D", "3D"}), H({"KH", "9S", "8S", "7S", "4S", "6C"})}, C("5H"),
                      {112, 116});
        goHand(*m);
        play(*m, 1, "7S");
        CHECK(m->over());
        CHECK(cribtest::score(*m, 0) == 122);
        CHECK(cribtest::score(*m, 1) == 120);
        CHECK(m->standings().front() == 0);
    }

    // ---- His heels wins the game at the cut ----
    {
        auto m = deal(testSetup(g, 2, 6), 1,
                      {H({"KC", "QC", "9D", "AH", "2D", "3D"}), H({"KH", "9S", "8S", "7S", "4S", "6C"})}, C("JD"),
                      {100, 119});
        CHECK(m->apply({kDiscard, 0, {C("2D"), C("3D")}}));
        CHECK(m->apply({kDiscard, 1, {C("4S"), C("6C")}}));
        CHECK(m->apply({kCut, 0, {}}));
        CHECK(m->over());
        CHECK(cribtest::score(*m, 1) == 121);
        CHECK(m->winners() == std::vector<int>{1});
    }

    // ---- Game to 61 ----
    {
        Setup s = testSetup(g, 2, 6);
        s.options[0] = 1;
        auto m = deal(s, 1, {H({"KC", "QC", "9D", "AH", "2D", "3D"}), H({"KH", "9S", "8S", "7S", "4S", "6C"})}, C("5H"),
                      {50, 57});
        goHand(*m); // seat 1: 57 + 2 for the pair + 1 for the go
        CHECK(!m->over() && cribtest::score(*m, 1) == 60);
        play(*m, 1, "7S"); // the last card
        CHECK(m->over());
        CHECK(cribtest::score(*m, 1) == 61);
    }

    // ---- Three players: five cards each and one to the crib ----
    for (std::uint64_t seed = 1; seed < 4; ++seed) {
        auto m = createMatch(testSetup(g, 3, seed));
        CHECK(m->waitingOn().size() == 3);
        const auto acts = m->legalActions(0);
        CHECK(acts.size() == 5); // one card for the crib, from five
        Action a0 = acts[0];
        CHECK(a0.args.size() == 1);
        for (int s = 0; s < 3; ++s) CHECK(m->apply(m->legalActions(s).front()));
        const int cutter = m->waitingOn().front();
        CHECK(m->legalActions(cutter).size() == 1 && m->legalActions(cutter)[0].type == kCut);
        CHECK(m->apply(m->legalActions(cutter)[0]));
        CHECK(m->waitingOn() == std::vector<int>{cutter}); // the player left of the dealer cuts and leads
    }
    // Three players with muggins (the option soak plays two).
    {
        SoakStats st;
        std::vector<int> opts = {0, 1};
        for (int k = 0; k < 3; ++k) soakOne(g, 3, 4100 + static_cast<std::uint64_t>(k), k, st, &opts);
        CHECK(st.games == 3);
    }

    // Deals for the tutorial (CRIB_SEEDS=1): seat 0 not dealing, with a
    // fifteen and a pair or run among its six cards.
    if (std::getenv("CRIB_SEEDS"))
        for (std::uint64_t seed = 1; seed < 200; ++seed) {
            auto m = createMatch(testSetup(g, 2, seed));
            const Scene sc = m->scene(0, {});
            std::vector<Card> hand;
            for (const Zone& z : sc.zones)
                if (z.id == kZoneHand)
                    for (const SceneCard& c : z.cards) hand.push_back(c.card);
            if (sc.sidebar.size() < 2 || sc.sidebar[1] != "Dealer: B") continue;
            int best = 0;
            for (size_t i = 0; i < hand.size(); ++i)
                for (size_t j = i + 1; j < hand.size(); ++j) {
                    std::vector<Card> k;
                    for (size_t x = 0; x < hand.size(); ++x)
                        if (x != i && x != j) k.push_back(hand[x]);
                    best = std::max(best, showScore(k, kNoCard, false));
                }
            if (best >= 8) std::printf("  crib seed %llu: best four score %d\n", (unsigned long long)seed, best);
        }

    // Level against level (CT_DUEL=200 CT_DUEL_GAME=cribbage).
    if (const int n = duelGames("cribbage"))
        for (const auto& lv : std::vector<std::vector<int>>{{3, 1}, {1, 3}, {3, 2}, {2, 3}, {2, 1}, {1, 2}})
            printDuel("cribbage", lv, duel(g, lv, n));
}

} // namespace

REGISTER_GAME_TEST("Cribbage", cribTests);
