// Whist rule checks (docs/rules/whist.md), worked out by hand.
#include "cards/table.hpp"
#include "families/tricks/rig.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"
#include "tests/games/duel.hpp"

using namespace ct;

namespace {

std::vector<Card> suitCards(int suit) {
    std::vector<Card> v;
    for (int r = 2; r <= kAce; ++r) v.push_back(makeCard(suit, r));
    return v;
}

// Plays the first legal card until the hand (or game) ends.
void playOut(Match& m, int hands = 1) {
    const int startPause = m.pauseId();
    for (int guard = 0; guard < 500 && !m.over() && m.pauseId() - startPause < hands; ++guard) {
        const int w = m.waitingOn()[0];
        CHECK(m.apply(m.legalActions(w)[0]));
    }
}

// Each seat holds one whole suit; the dealer (seat 3) holds hearts and turns
// up the 2 of Hearts. Seat 0 leads clubs, seat 3 trumps; then seat 3 leads
// hearts that nobody can follow. Seats 1 and 3 take all 13 tricks: 7 points,
// whatever anyone plays, and seat 3 was dealt all four honours.
tricks::Rig oneSuitEach(int scoreA, int scoreB) {
    tricks::Rig r;
    r.dealer = 3;
    r.hands = {suitCards(kClubs), suitCards(kDiamonds), suitCards(kSpades), suitCards(kHearts)};
    r.turnUp = makeCard(kHearts, 2);
    r.scores = {scoreA, scoreB};
    return r;
}

void whistTests() {
    const GameInfo& g = whistInfo();
    Setup s = testSetup(g, 4, 21);

    // A normal deal: 13 cards each; the turned-up card is in the dealer's hand.
    {
        auto m = createMatch(s);
        const Scene sc = m->scene(0, {});
        Card turned = kNoCard;
        for (const Zone& z : sc.zones)
            if (z.id == 1 && !z.cards.empty()) turned = z.cards[0].card;
        CHECK(turned != kNoCard);
        bool said = false;
        for (const std::string& l : sc.sidebar) said = said || l == std::string("Trumps: ") + suitName(suitOf(turned));
        CHECK(said);
        // The player on the dealer's left leads; anything may be led.
        const int leader = m->waitingOn()[0];
        CHECK(m->legalActions(leader).size() == 13);
        // Other seats' cards are face down and carry no value.
        for (const Zone& z : sc.zones)
            if (z.id >= kZoneOpponent && z.id < kZoneOpponent + 100) {
                CHECK(z.cards.size() == 13);
                for (const SceneCard& c : z.cards) CHECK(!c.up && c.card == kNoCard);
            }
    }

    // Following suit: seat 0 leads the 2 of Clubs; seat 1 holds two clubs and
    // must play one of them; seat 2 has none and may play anything.
    {
        tricks::Rig r;
        r.dealer = 3;
        auto spades = suitCards(kSpades), hearts = suitCards(kHearts), clubs = suitCards(kClubs),
             diamonds = suitCards(kDiamonds);
        // seat 0: clubs 2..10 + spades 2..5; seat 1: clubs J,Q + diamonds 2..A minus 2 (11)...
        r.hands.resize(4);
        for (int i = 0; i < 9; ++i) r.hands[0].push_back(clubs[static_cast<size_t>(i)]);       // 2..10 of clubs
        for (int i = 0; i < 4; ++i) r.hands[0].push_back(spades[static_cast<size_t>(i)]);      // 2..5 of spades
        r.hands[1] = {clubs[9], clubs[10]};                                                    // J, Q of clubs
        for (int i = 0; i < 11; ++i) r.hands[1].push_back(diamonds[static_cast<size_t>(i)]);  // 2..Q of diamonds
        r.hands[2] = {diamonds[11], diamonds[12]};                                             // K, A of diamonds
        for (int i = 4; i < 13; ++i) r.hands[2].push_back(spades[static_cast<size_t>(i)]);    // 6..A of spades
        r.hands[2].push_back(hearts[0]);
        r.hands[2].push_back(hearts[1]);
        r.hands[3] = {clubs[11], clubs[12]};                                                   // K, A of clubs
        for (int i = 2; i < 13; ++i) r.hands[3].push_back(hearts[static_cast<size_t>(i)]);
        r.turnUp = hearts[12];
        auto m = tricks::rigWhist(s, r);
        CHECK(m->waitingOn()[0] == 0);
        CHECK(m->apply({0, 0, {makeCard(kClubs, 2)}}));
        CHECK(!m->isLegal({0, 1, {makeCard(kDiamonds, 5)}})); // has clubs: must follow
        CHECK(m->legalActions(1).size() == 2);
        CHECK(m->apply({0, 1, {makeCard(kClubs, kJack)}}));
        CHECK(m->legalActions(2).size() == 13); // no clubs: anything
        CHECK(m->apply({0, 2, {makeCard(kHearts, 2)}})); // trumps (hearts) with the 2
        CHECK(m->apply({0, 3, {makeCard(kClubs, kAce)}}));
        CHECK(m->waitingOn()[0] == 2); // the little trump beat the Ace
        CHECK(!m->isLegal({0, 1, {makeCard(kClubs, kQueen)}})); // not seat 1's turn
    }

    // Seven tricks over six for seats 1 and 3: game to 5 is won 7 to 0.
    {
        auto m = tricks::rigWhist(s, oneSuitEach(0, 0));
        playOut(*m);
        CHECK(m->over());
        CHECK(tricks::whistScores(*m) == (std::vector<int>{0, 7, 0, 1}));
        CHECK(m->standings() == (std::vector<int>{3, 1, 0, 2}));
        CHECK(m->resultText() == "B and D win 7 to 0!");
        const auto rl = m->resultLines();
        CHECK(rl.size() == 2 && rl[0].who == "B and D" && rl[0].score == "7 points" && rl[1].score == "0 points");
    }
    // Honours on, game to 10: 7 for tricks, then 4 for holding all four
    // honours: 2 + 7 + 4 = 13, which wins the game.
    {
        Setup h = s;
        h.options[0] = 2; // game 10
        h.options[1] = 1; // honours counted
        auto m = tricks::rigWhist(h, oneSuitEach(0, 2));
        playOut(*m);
        CHECK(tricks::whistScores(*m)[1] == 13);
        CHECK(m->over());
        // With 0 to start, 7 + 4 = 11: honours alone carry them over 10.
        auto m2 = tricks::rigWhist(h, oneSuitEach(0, 0));
        playOut(*m2);
        CHECK(tricks::whistScores(*m2)[1] == 11 && m2->over());
    }
    // Honours on, game to 5: the tricks already win the game, so the honours
    // are not added (7, not 11).
    {
        Setup h = s;
        h.options[1] = 1;
        auto m = tricks::rigWhist(h, oneSuitEach(0, 0));
        playOut(*m);
        CHECK(tricks::whistScores(*m)[1] == 7);
    }
    // Honours off, game to 10: just the 7.
    {
        Setup h = s;
        h.options[0] = 2;
        auto m = tricks::rigWhist(h, oneSuitEach(0, 0));
        playOut(*m);
        CHECK(tricks::whistScores(*m)[1] == 7 && !m->over());
    }
    // Three honours, and the rule one point short of game. Seat 0 is dealt
    // the J, Q and K of Hearts (trumps) instead of its three lowest clubs,
    // which go to seat 3. Traced with the first legal card each time: seat 0
    // wins three trump tricks and three club tricks (seat 3 must follow with
    // its little clubs), then seat 3 trumps the 8 of Clubs and runs its
    // hearts: 7 tricks to seats 1 and 3 (1 point), 6 to seats 0 and 2.
    // Seats 0 and 2 held three honours: 2 points.
    {
        tricks::Rig r = oneSuitEach(3, 0);
        r.hands[0][0] = makeCard(kHearts, kJack);
        r.hands[0][1] = makeCard(kHearts, kQueen);
        r.hands[0][2] = makeCard(kHearts, kKing);
        r.hands[3][9] = makeCard(kClubs, 2);
        r.hands[3][10] = makeCard(kClubs, 3);
        r.hands[3][11] = makeCard(kClubs, 4);
        Setup h = s;
        h.options[1] = 1;
        auto m = tricks::rigWhist(h, r);
        playOut(*m);
        // 3 + 2 honours = 5: seats 0 and 2 win the game on honours.
        CHECK(tricks::whistScores(*m) == (std::vector<int>{5, 1, 1, 0}));
        CHECK(m->over());
        // Starting on 4 (one short of 5), they may not score honours.
        r.scores = {4, 0};
        auto m2 = tricks::rigWhist(h, r);
        playOut(*m2);
        CHECK(tricks::whistScores(*m2) == (std::vector<int>{4, 1, 0, 0}));
        CHECK(!m2->over());
    }
    // A rubber: winning one game is not the end; scores start again at 0.
    {
        Setup h = s;
        h.options[2] = 1;
        auto m = tricks::rigWhist(h, oneSuitEach(0, 0));
        playOut(*m);
        CHECK(!m->over());
        CHECK(tricks::whistScores(*m) == (std::vector<int>{0, 0, 0, 1}));
    }
    // Fixed rotation: hearts are trumps in the first hand and no card is turned up.
    {
        Setup h = s;
        h.options[3] = 1;
        auto m = createMatch(h);
        const Scene sc = m->scene(0, {});
        bool said = false;
        for (const std::string& l : sc.sidebar) said = said || l == "Trumps: Hearts";
        CHECK(said);
        for (const Zone& z : sc.zones) CHECK(z.id != 1);
    }
    // Clicking a card in the hand plays it.
    {
        auto m = createMatch(s);
        const int leader = m->waitingOn()[0];
        std::vector<Pick> sel;
        const PickResult r = m->pick(leader, sel, {Pick::CardPick, kZoneHand, 0, -1});
        CHECK(r.act && m->isLegal(r.action));
        CHECK(!m->tutorialHelp(leader).empty());
    }

    if (const int n = duelGames("whist")) {
        for (const auto& lv : std::vector<std::vector<int>>{{1, 2, 1, 2}, {1, 3, 1, 3}, {2, 3, 2, 3}}) {
            const auto w = duel(g, lv, n);
            printDuel("whist", lv, w);
        }
    }
}

} // namespace

REGISTER_GAME_TEST("Whist", whistTests);
