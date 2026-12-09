// Shared by the solitaire tests: plays computer games and reports how often
// the computer player wins (a measure, not a check).
#pragma once
#include <cstdio>

#include "families/solitaire/solitaire.hpp"
#include "tests/game_tests.hpp"

namespace ct {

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
