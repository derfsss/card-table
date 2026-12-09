// A strength check for the trick-taking games' computer players: plays
// whole games with the given level at each seat and counts how often each
// seat comes first. Run only when the CT_DUEL environment variable is set
// (e.g. CT_DUEL=200 cardtabletests 0 whist), as it is slow.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cards/match.hpp"
#include "tests/game_tests.hpp"

namespace ct {

inline int duelGames(const char* id) {
    const char* e = std::getenv("CT_DUEL");
    const char* only = std::getenv("CT_DUEL_GAME"); // e.g. CT_DUEL_GAME=spades
    if (only && std::string(only) != id) return 0;
    return e ? std::atoi(e) : 0;
}

// Wins of standings()[0] per seat over `games` games.
inline std::vector<int> duel(const GameInfo& g, const std::vector<int>& levels, int games, std::uint64_t seed0 = 500) {
    const int n = static_cast<int>(levels.size());
    std::vector<int> wins(static_cast<size_t>(n), 0);
    for (int k = 0; k < games; ++k) {
        Setup s = testSetup(g, n, seed0 + static_cast<std::uint64_t>(k) * 7919);
        for (int i = 0; i < n; ++i) s.seats[static_cast<size_t>(i)].level = levels[static_cast<size_t>(i)];
        auto m = createMatch(s);
        tabletop::Rng ai(seed0 * 3 + static_cast<std::uint64_t>(k)), hide(seed0 + 11 + static_cast<std::uint64_t>(k));
        int guard = 0;
        while (!m->over() && ++guard < 40000) {
            const int who = m->waitingOn()[0];
            auto h = m->hiddenCopy(who, hide);
            if (!m->apply(h->aiAction(who, levels[static_cast<size_t>(who)], ai))) break;
        }
        if (m->over()) ++wins[static_cast<size_t>(m->standings()[0])];
    }
    return wins;
}

inline void printDuel(const char* name, const std::vector<int>& levels, const std::vector<int>& wins) {
    std::printf("duel %s levels", name);
    for (int l : levels) std::printf(" %d", l);
    std::printf(": wins");
    for (int w : wins) std::printf(" %d", w);
    std::printf("\n");
}

} // namespace ct
