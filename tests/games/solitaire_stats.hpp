// Shared by the solitaire tests: plays computer games and reports how often
// the computer player wins (a measure, not a check).
#pragma once
#include <cstdio>
#include <cstdlib>

#include "families/solitaire/solitaire.hpp"
#include "tests/game_tests.hpp"

namespace ct {

// Win rates are measured with SOLITAIRE_STATS set (slow); otherwise a few
// games just check the computer player finishes.
inline int statsGames(int full) { return std::getenv("SOLITAIRE_STATS") ? full : 3; }

// Plays `games` games with the given options; returns wins. Checks each ends.
inline int soloWinRate(const GameInfo& g, int games, const std::vector<int>* opts = nullptr, int* cardsOut = nullptr) {
    int wins = 0, cards = 0;
    tabletop::Rng rng(1);
    for (int k = 0; k < games; ++k) {
        Setup s = testSetup(g, 1, 5000 + static_cast<std::uint64_t>(k));
        if (opts) s.options = *opts;
        auto m = createMatch(s);
        int guard = 0;
        while (!m->over() && ++guard < 30000) {
            auto h = m->hiddenCopy(0, rng);
            if (!m->apply(h->aiAction(0, 2, rng))) break;
        }
        CHECK(m->over());
        const auto* sm = dynamic_cast<const solitaire::Solitaire*>(m.get());
        if (sm && sm->won()) ++wins;
        if (sm) cards += sm->onFoundations();
    }
    if (cardsOut) *cardsOut = games ? cards / games : 0;
    return wins;
}

} // namespace ct

namespace ct {

inline solitaire::Solitaire& sol(Match& m) { return dynamic_cast<solitaire::Solitaire&>(m); }

// Empties every pile (tests then set the ones they need).
inline void clearPiles(Match& m) {
    auto& s = sol(m);
    for (size_t i = 0; i < s.piles().size(); ++i) s.testSetPile(static_cast<int>(i), {}, 0);
}

inline Action mv(int from, int count, int to) { return {solitaire::kMove, 0, {from, count, to}}; }

// Every card of a suit, Ace to `top`, as a foundation pile.
inline std::vector<Card> suitUpTo(int suit, int top) {
    std::vector<Card> v;
    for (int r = 1; r <= top; ++r) v.push_back(makeCard(suit, r == 1 ? kAce : r));
    return v;
}

inline Card C(int suit, int rank) { return makeCard(suit, rank == 1 ? kAce : rank); }

} // namespace ct
