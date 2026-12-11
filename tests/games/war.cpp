// War rule checks, worked out by hand from docs/rules/war.md.
#include "cards/table.hpp"
#include "families/familygames/familygames.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using family::Position;

namespace {

enum { kTurn = 0 };
enum { kOptWar = 0, kOptShort = 1, kOptLength = 2 };
enum { kZonePile = 100, kZonePlayed = 200 };
enum { kBtnTurn = 1 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

int pileCount(const Match& m, int seat) {
    for (const Zone& z : m.scene(-1, {}).zones)
        if (z.id == kZonePile + seat) return z.count;
    return -1;
}

void turnAll(Match& m) {
    const auto w = m.waitingOn();
    for (int s : w) CHECK(m.apply({kTurn, s, {}}));
}

void warTests() {
    const GameInfo& g = warInfo();
    Setup s = testSetup(g, 2, 1);

    {
        auto m = createMatch(s);
        CHECK(pileCount(*m, 0) == 26 && pileCount(*m, 1) == 26);
        CHECK(m->waitingOn() == (std::vector<int>{0, 1})); // both turn at once
        Setup s3 = testSetup(g, 3, 1);
        auto m3 = createMatch(s3);
        CHECK(pileCount(*m3, 0) == 17 && pileCount(*m3, 2) == 17); // one card set aside
    }

    // A simple battle: the King beats the Seven.
    Position p;
    p.hands = {{C(kKing, kClubs), C(5, kHearts)}, {C(7, kSpades), C(9, kDiamonds)}};
    auto m = family::warAt(s, p);
    CHECK(m->apply({kTurn, 1, {}}));
    CHECK(!m->isLegal({kTurn, 1, {}})); // B has turned already
    CHECK(m->waitingOn() == std::vector<int>{0});
    CHECK(m->apply({kTurn, 0, {}}));
    CHECK(pileCount(*m, 0) == 3 && pileCount(*m, 1) == 1);
    CHECK(m->waitingOn() == (std::vector<int>{0, 1}));
    // The winning card is highlighted until the next card is turned.
    bool glow = false;
    for (const Zone& z : m->scene(0, {}).zones)
        if (z.id == kZonePlayed)
            for (const SceneCard& c : z.cards) glow = glow || (c.glow && c.card == C(kKing, kClubs));
    CHECK(glow);

    // A war: Eights tie; one card down each, then the Queen beats the Ten.
    Position w;
    w.hands = {{C(8, kClubs), C(2, kHearts), C(kQueen, kClubs), C(4, kSpades)},
               {C(8, kHearts), C(3, kHearts), C(10, kClubs), C(6, kSpades)}};
    auto wm = family::warAt(s, w);
    turnAll(*wm);
    CHECK(wm->waitingOn() == (std::vector<int>{0, 1})); // the war
    turnAll(*wm);
    CHECK(pileCount(*wm, 0) == 7 && pileCount(*wm, 1) == 1);

    // Three cards down.
    Setup three = s;
    three.options[kOptWar] = 1;
    Position t;
    t.hands = {{C(5, kClubs), C(2, kHearts), C(3, kClubs), C(4, kClubs), C(kAce, kHearts)},
               {C(5, kHearts), C(2, kSpades), C(3, kSpades), C(4, kSpades), C(kKing, kHearts), C(9, kClubs)}};
    auto tm = family::warAt(three, t);
    turnAll(*tm);
    turnAll(*tm);
    CHECK(pileCount(*tm, 0) == 10 && pileCount(*tm, 1) == 1);

    // Short of cards for a war: the player loses (and B wins every card)...
    Position sh;
    sh.hands = {{C(8, kClubs), C(2, kHearts)}, {C(8, kHearts), C(3, kHearts), C(10, kClubs), C(4, kSpades)}};
    // A has 1 card left, a war needs 2.
    auto sm = family::warAt(s, sh);
    turnAll(*sm);
    CHECK(sm->over() && sm->standings().front() == 1);
    CHECK(sm->resultText() == "B wins all the cards!");
    // ... or with the other rule, A's last card is turned up for the war.
    Setup lc = s;
    lc.options[kOptShort] = 1;
    auto lm = family::warAt(lc, sh);
    turnAll(*lm);
    CHECK(!lm->over() && lm->waitingOn() == (std::vector<int>{0, 1}));
    turnAll(*lm); // A turns the 2, B puts the 3 down and turns the 10
    CHECK(lm->over() && lm->standings().front() == 1);
    // Both last cards tie: a draw.
    Position dr;
    dr.hands = {{C(8, kClubs), C(5, kHearts)}, {C(8, kHearts), C(5, kSpades)}};
    auto dm = family::warAt(lc, dr);
    turnAll(*dm);
    turnAll(*dm);
    CHECK(dm->over() && dm->winners() == (std::vector<int>{0, 1}));
    CHECK(dm->resultText() == "A draw between A and B: nobody can finish the war.");

    // Three players: everyone takes part in a war, not only the tied two.
    Setup s3 = testSetup(g, 3, 1);
    Position th;
    th.hands = {{C(kKing, kClubs), C(2, kClubs), C(3, kClubs), C(6, kClubs)},
                {C(kKing, kHearts), C(2, kHearts), C(4, kHearts), C(6, kHearts)},
                {C(7, kSpades), C(2, kSpades), C(kAce, kSpades), C(6, kSpades)}};
    auto hm = family::warAt(s3, th);
    turnAll(*hm);
    CHECK(hm->waitingOn() == (std::vector<int>{0, 1, 2}));
    turnAll(*hm); // C's Ace wins the war
    CHECK(pileCount(*hm, 2) == 10 && pileCount(*hm, 0) == 1);

    // Stopping after a set number of battles: the most cards wins.
    Setup lim = s;
    lim.options[kOptLength] = 1;
    auto bm = createMatch(lim);
    int guard = 0;
    while (!bm->over() && ++guard < 2000) turnAll(*bm);
    CHECK(bm->over());
    const auto st = bm->standings();
    CHECK(pileCount(*bm, st[0]) >= pileCount(*bm, st[1]));
    // The result box gives each player's cards, and the text says why it stopped.
    CHECK(bm->resultLines()[0].score == std::to_string(pileCount(*bm, st[0])) + " cards");
    CHECK(bm->resultText().find("after 100 battles") != std::string::npos);
    // Running out: the result box says who went out when.
    CHECK(sm->resultLines().size() == 2 && sm->resultLines()[1].score == "went out 1st");

    // The options with three and four players (the soak's option sweep uses two).
    {
        SoakStats st;
        const std::vector<std::vector<int>> optSets = {{1, 0, 0}, {0, 1, 0}, {1, 1, 2}};
        for (size_t o = 0; o < optSets.size(); ++o)
            for (int n = 3; n <= 4; ++n) soakOne(g, n, 500 + o * 10 + static_cast<std::uint64_t>(n), n, st, &optSets[o]);
        CHECK(st.games == 6 && st.unfinished == 0);
    }

    // Clicking: the Turn button or your own pile. Every pile is drawn face
    // down, its owner's too (only the owner's scene holds the top card's value).
    auto cm = family::warAt(s, p);
    std::vector<Pick> sel;
    CHECK(!cm->pick(0, sel, {Pick::ZonePick, kZonePile + 1, -1, -1}).act);
    CHECK(cm->pick(0, sel, {Pick::ZonePick, kZonePile, -1, -1}).act);
    const PickResult r = cm->pick(1, sel, {Pick::ButtonPick, -1, -1, kBtnTurn});
    CHECK(r.act && r.action == (Action{kTurn, 1, {}}));
    for (const Zone& z : cm->scene(1, {}).zones)
        if (z.id == kZonePile) CHECK(z.cards.back().card == kNoCard);
    for (const Zone& z : cm->scene(0, {}).zones)
        if (z.id == kZonePile) CHECK(z.cards.back().card == kNoCard && !z.cards.back().up); // not even its owner sees it
}

} // namespace

REGISTER_GAME_TEST("War", warTests);
