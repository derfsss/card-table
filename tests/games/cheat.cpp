// Cheat rule checks, worked out by hand from docs/rules/cheat.md.
#include <algorithm>

#include "cards/table.hpp"
#include "families/shedding/shedding.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;
using shedding::Position;

namespace {

enum { kPlay = 0, kRespond = 1 };
enum { kOptOrder = 0, kOptCount = 1 };

Card C(int rank, int suit) { return makeCard(suit, rank); }

size_t handSize(const Match& m, int seat) {
    for (const Zone& z : m.scene(seat, {}).zones)
        if (z.id == kZoneHand) return z.cards.size();
    return 0;
}
std::vector<Card> shownCards(const Match& m) {
    std::vector<Card> v;
    for (const Zone& z : m.scene(0, {}).zones)
        if (z.id == 2)
            for (const SceneCard& c : z.cards) v.push_back(c.card);
    return v;
}

void cheatTests() {
    const GameInfo& g = cheatInfo();
    Setup s = testSetup(g, 4, 1);
    tabletop::Rng rng(4);

    Position p;
    p.hands = {{C(7, kClubs), C(7, kDiamonds), C(3, kHearts), C(kKing, kSpades)},
               {C(7, kHearts), C(5, kClubs)},
               {C(2, kClubs), C(9, kDiamonds)},
               {C(4, kSpades), C(6, kHearts)}};
    p.turn = 0;
    p.rank = 7;
    auto m = shedding::cheatAt(s, p);
    CHECK(m->isLegal({kPlay, 0, {7, C(7, kClubs), C(7, kDiamonds)}}));
    CHECK(m->isLegal({kPlay, 0, {7, C(3, kHearts)}}));             // a lie is a legal play
    CHECK(!m->isLegal({kPlay, 0, {8, C(3, kHearts)}}));            // the call must be Sevens
    CHECK(!m->isLegal({kPlay, 0, {7}}));                           // at least one card
    CHECK(!m->isLegal({kPlay, 0, {7, C(7, kHearts)}}));            // not A's card
    CHECK(m->legalActions(0).size() == 15);                        // 4+6+4+1 sets of cards
    // The hand is shown by rank (Cheat is about ranks), Aces first.
    {
        std::vector<Card> shown;
        for (const Zone& z : m->scene(0, {}).zones)
            if (z.id == kZoneHand)
                for (const SceneCard& c : z.cards) shown.push_back(c.card);
        CHECK((shown == std::vector<Card>{C(3, kHearts), C(7, kClubs), C(7, kDiamonds), C(kKing, kSpades)}));
    }
    // A big hand stays on the screen: the fan draws only the backs that fit.
    {
        Position big = p;
        big.hands = {{C(2, kClubs)}, {}, {C(3, kClubs)}};
        for (int r = 4; r <= kAce; ++r)
            for (int su = 0; su < 4; ++su) big.hands[1].push_back(C(r, su));
        auto bm = shedding::cheatAt(testSetup(g, 3, 1), big);
        bool seen = false;
        for (const Zone& z : bm->scene(0, {}).zones)
            if (z.id == kZoneOpponent + 1) {
                seen = true;
                const Rect r = zoneRect(z);
                CHECK(r.x >= 0 && r.x + r.w <= kScreenW && z.cards.size() < 44);
            }
        CHECK(seen);
        CHECK(bm->scene(0, {}).tags[1].line2 == "44 cards");
    }
    // Same, up or down: the first play has only Aces, and the sidebar says a choice comes later.
    {
        Setup so = s;
        so.options[kOptOrder] = 3;
        Position first = p;
        first.rank = 0; // the opening play: Aces
        auto om = shedding::cheatAt(so, first);
        const auto side = om->scene(0, {}).sidebar;
        CHECK(std::find(side.begin(), side.end(), "Order: Aces, then a choice") != side.end());
    }

    // A truthful play, challenged: the challenger nearest A's left (B) picks up.
    CHECK(m->apply({kPlay, 0, {7, C(7, kClubs), C(7, kDiamonds)}}));
    CHECK((m->waitingOn() == std::vector<int>{1, 2, 3}));          // everyone else decides at once
    CHECK(!m->isLegal({kRespond, 0, {1}}));
    CHECK(m->apply({kRespond, 3, {1}}) && m->apply({kRespond, 2, {0}}));
    CHECK(m->scene(0, {}).tags.size() == 4);
    CHECK(m->apply({kRespond, 1, {1}}));
    CHECK(handSize(*m, 1) == 4 && handSize(*m, 3) == 2);
    CHECK((shownCards(*m) == std::vector<Card>{C(7, kClubs), C(7, kDiamonds)}));
    CHECK(m->waitingOn() == std::vector<int>{1}); // the player left of A goes on
    CHECK(m->isLegal({kPlay, 1, {8, C(5, kClubs)}}) && !m->isLegal({kPlay, 1, {7, C(5, kClubs)}}));

    // A lie, challenged: the liar picks up.
    auto l = shedding::cheatAt(s, p);
    CHECK(l->apply({kPlay, 0, {7, C(3, kHearts)}}));
    CHECK(l->apply({kRespond, 1, {0}}) && l->apply({kRespond, 2, {1}}) && l->apply({kRespond, 3, {0}}));
    CHECK(handSize(*l, 0) == 4 && handSize(*l, 2) == 2);
    CHECK(l->waitingOn() == std::vector<int>{1});
    // Nobody challenges: the next player calls the next rank.
    auto n = shedding::cheatAt(s, p);
    CHECK(n->apply({kPlay, 0, {7, C(3, kHearts)}}));
    CHECK(n->apply({kRespond, 1, {0}}) && n->apply({kRespond, 2, {0}}) && n->apply({kRespond, 3, {0}}));
    CHECK(handSize(*n, 0) == 3 && n->waitingOn() == std::vector<int>{1});
    CHECK(n->isLegal({kPlay, 1, {8, C(5, kClubs)}}));

    // ---- Going out --------------------------------------------------------------
    Position o = p;
    o.hands[0] = {C(kKing, kSpades)};
    auto o1 = shedding::cheatAt(s, o); // a lie nobody challenges: A wins
    CHECK(o1->apply({kPlay, 0, {7, C(kKing, kSpades)}}));
    CHECK(o1->apply({kRespond, 1, {0}}) && o1->apply({kRespond, 2, {0}}) && o1->apply({kRespond, 3, {0}}));
    CHECK(o1->over() && o1->standings()[0] == 0);
    auto o2 = shedding::cheatAt(s, o); // challenged and caught: A picks up, play goes on
    CHECK(o2->apply({kPlay, 0, {7, C(kKing, kSpades)}}));
    CHECK(o2->apply({kRespond, 1, {0}}) && o2->apply({kRespond, 2, {0}}) && o2->apply({kRespond, 3, {1}}));
    CHECK(!o2->over() && handSize(*o2, 0) == 1);
    o.hands[0] = {C(7, kSpades)};
    auto o3 = shedding::cheatAt(s, o); // true and challenged: D picks up, A still wins
    CHECK(o3->apply({kPlay, 0, {7, C(7, kSpades)}}));
    CHECK(o3->apply({kRespond, 1, {0}}) && o3->apply({kRespond, 2, {0}}) && o3->apply({kRespond, 3, {1}}));
    CHECK(o3->over() && o3->standings()[0] == 0 && handSize(*o3, 3) == 3);

    // ---- Hidden: the truth of a play is known only to its player -------------------
    auto h = shedding::cheatAt(s, p);
    CHECK(h->apply({kPlay, 0, {7, C(3, kHearts), C(kKing, kSpades)}}));
    int differs = 0;
    for (int k = 0; k < 20; ++k) {
        auto mine = h->hiddenCopy(0, rng);  // A knows what it played
        auto theirs = h->hiddenCopy(2, rng); // C doesn't
        for (auto* x : {mine.get(), theirs.get()})
            for (int s2 = 1; s2 <= 3; ++s2) x->apply({kRespond, s2, {s2 == 1 ? 1 : 0}});
        auto sm = shownCards(*mine), st = shownCards(*theirs);
        std::sort(sm.begin(), sm.end());
        CHECK((sm == std::vector<Card>{C(kKing, kSpades), C(3, kHearts)}) || (sm == std::vector<Card>{C(3, kHearts), C(kKing, kSpades)}));
        std::sort(st.begin(), st.end());
        if (!(hasCard(st, C(3, kHearts)) && hasCard(st, C(kKing, kSpades)))) ++differs;
    }
    CHECK(differs > 0);

    // ---- Computer players --------------------------------------------------------------
    Position c = p;
    c.hands[0] = {C(7, kClubs), C(3, kHearts), C(kKing, kSpades)};
    c.hands[1] = {C(7, kHearts), C(7, kSpades), C(7, kDiamonds), C(5, kClubs)};
    auto cm = shedding::cheatAt(s, c);
    CHECK(cm->apply({kPlay, 0, {7, C(7, kClubs), C(3, kHearts)}})); // two Sevens? B holds three: only one is left
    for (int lvl = 2; lvl <= 3; ++lvl) {
        auto hc = cm->hiddenCopy(1, rng);
        CHECK(hc->aiAction(1, lvl, rng) == (Action{kRespond, 1, {1}})); // certainly a lie
    }
    auto tm = shedding::cheatAt(s, p); // a computer that holds the rank tells the truth
    auto ht = tm->hiddenCopy(0, rng);
    const Action a = ht->aiAction(0, 2, rng);
    CHECK(a.args.size() == 3 && a.args[0] == 7 && rankOf(a.args[1]) == 7 && rankOf(a.args[2]) == 7);

    // ---- Options: order and count ------------------------------------------------------------
    auto fresh = createMatch(testSetup(g, 4, 9));
    const int first = fresh->waitingOn()[0];
    for (const Action& x : fresh->legalActions(first)) CHECK(x.args[0] == kAce); // the first call is Aces
    Setup dn = s;
    dn.options[kOptOrder] = 1;
    Position d = p;
    d.rank = kAce;
    auto dm = shedding::cheatAt(dn, d);
    CHECK(dm->apply({kPlay, 0, {kAce, C(3, kHearts)}}));
    for (int s2 = 1; s2 <= 3; ++s2) CHECK(dm->apply({kRespond, s2, {0}}));
    CHECK(dm->isLegal({kPlay, 1, {kKing, C(5, kClubs)}}) && !dm->isLegal({kPlay, 1, {2, C(5, kClubs)}}));
    Setup ud = s;
    ud.options[kOptOrder] = 2;
    auto um = shedding::cheatAt(ud, d);
    CHECK(um->apply({kPlay, 0, {kAce, C(3, kHearts)}}));
    for (int s2 = 1; s2 <= 3; ++s2) CHECK(um->apply({kRespond, s2, {0}}));
    CHECK(um->isLegal({kPlay, 1, {kKing, C(5, kClubs)}}) && um->isLegal({kPlay, 1, {2, C(5, kClubs)}}));
    CHECK(!um->isLegal({kPlay, 1, {kAce, C(5, kClubs)}}));
    Setup sn = s;
    sn.options[kOptOrder] = 3;
    auto snm = shedding::cheatAt(sn, d);
    CHECK(snm->apply({kPlay, 0, {kAce, C(3, kHearts)}}));
    for (int s2 = 1; s2 <= 3; ++s2) CHECK(snm->apply({kRespond, s2, {0}}));
    CHECK(snm->isLegal({kPlay, 1, {kAce, C(5, kClubs)}}) && !snm->isLegal({kPlay, 1, {3, C(5, kClubs)}}));
    Position big = p;
    big.hands[0] = {C(2, kClubs), C(3, kClubs), C(4, kClubs), C(5, kClubs), C(6, kClubs), C(9, kClubs)};
    big.hands[2] = {C(2, kHearts)};
    auto b4 = shedding::cheatAt(s, big);
    const Action five{kPlay, 0, {7, C(2, kClubs), C(3, kClubs), C(4, kClubs), C(5, kClubs), C(6, kClubs)}};
    CHECK(!b4->isLegal(five));
    Setup any = s;
    any.options[kOptCount] = 1;
    CHECK(shedding::cheatAt(any, big)->isLegal(five));

    // ---- Clicking: select two cards, Play as Sevens; then Cheat! from B ------------------
    auto k = shedding::cheatAt(s, p);
    std::vector<Pick> sel;
    k->pick(0, sel, {Pick::CardPick, kZoneHand, 1, -1}); // the two Sevens (shown by rank: 3, 7, 7, K)
    k->pick(0, sel, {Pick::CardPick, kZoneHand, 2, -1});
    PickResult r = k->pick(0, sel, {Pick::ButtonPick, -1, -1, 10 + 7});
    CHECK(r.act && r.action == (Action{kPlay, 0, {7, C(7, kClubs), C(7, kDiamonds)}}));
    CHECK(k->apply(r.action));
    std::vector<Pick> none;
    r = k->pick(1, none, {Pick::ButtonPick, -1, -1, 1});
    CHECK(r.act && r.action == (Action{kRespond, 1, {1}}));
}

} // namespace

REGISTER_GAME_TEST("Cheat", cheatTests);
