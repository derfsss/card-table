// Helpers for the rummy games' rule checks: cards by short name, and a
// level-against-level match-up run on demand (RUMMY_DUEL=1).
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cards/table.hpp"
#include "tests/game_tests.hpp"

namespace rt {

using namespace ct;

// "QS", "10H", "AC", "Jo"
inline Card C(const std::string& s) {
    if (s == "Jo") return kJoker;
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

inline std::vector<Card> H(const std::vector<std::string>& v) {
    std::vector<Card> out;
    for (const auto& s : v) out.push_back(C(s));
    return out;
}

// The first legal action of a type (and with args[k] == v if k >= 0).
inline bool findAction(const Match& m, int seat, int type, Action& out, int k = -1, int v = 0) {
    for (const Action& a : m.legalActions(seat))
        if (a.type == type && (k < 0 || (static_cast<int>(a.args.size()) > k && a.args[static_cast<size_t>(k)] == v))) {
            out = a;
            return true;
        }
    return false;
}

// Plays games with the given level per seat; prints how often each side
// (side = seat % sides) wins. Only when RUMMY_DUEL is set.
inline void duel(const GameInfo& g, const std::vector<int>& levels, int sides, int games, std::uint64_t seed0 = 500) {
    if (!std::getenv("RUMMY_DUEL")) return;
    const int n = static_cast<int>(levels.size());
    std::vector<int> wins(static_cast<size_t>(sides), 0);
    long actions = 0;
    for (int k = 0; k < games; ++k) {
        Setup s = testSetup(g, n, seed0 + static_cast<std::uint64_t>(k));
        for (int i = 0; i < n; ++i) s.seats[static_cast<size_t>(i)].level = levels[static_cast<size_t>((i + k) % n)];
        auto m = createMatch(s);
        tabletop::Rng ai(seed0 * 3 + static_cast<std::uint64_t>(k)), hide(seed0 + 7 + static_cast<std::uint64_t>(k));
        int guard = 0;
        while (!m->over() && ++guard < 30000) {
            const int who = m->waitingOn()[0];
            auto h = m->hiddenCopy(who, hide);
            m->apply(h->aiAction(who, s.seats[static_cast<size_t>(who)].level, ai));
        }
        actions += guard;
        const int w = m->standings()[0];
        // Which level list entry sat there: seat w had levels[(w + k) % n].
        ++wins[static_cast<size_t>(((w + k) % n) % sides)];
    }
    std::printf("  duel %s levels", g.id.c_str());
    for (int l : levels) std::printf(" %d", l);
    std::printf(":");
    for (int s = 0; s < sides; ++s) std::printf(" side %d (level %d) %d%%", s, levels[static_cast<size_t>(s)], 100 * wins[static_cast<size_t>(s)] / games);
    std::printf("  (%ld actions a game)\n", actions / games);
}

// Plays one game, printing each end-of-hand summary (RUMMY_TRACE=1).
inline void trace(const GameInfo& g, const std::vector<int>& levels, std::uint64_t seed) {
    if (!std::getenv("RUMMY_TRACE")) return;
    const int n = static_cast<int>(levels.size());
    Setup s = testSetup(g, n, seed);
    for (int i = 0; i < n; ++i) s.seats[static_cast<size_t>(i)].level = levels[static_cast<size_t>(i)];
    auto m = createMatch(s);
    tabletop::Rng ai(seed), hide(seed + 1);
    int pause = m->pauseId(), guard = 0, actions = 0;
    while (!m->over() && ++guard < 30000) {
        const int who = m->waitingOn()[0];
        auto h = m->hiddenCopy(who, hide);
        m->apply(h->aiAction(who, s.seats[static_cast<size_t>(who)].level, ai));
        ++actions;
        if (m->pauseId() != pause) {
            pause = m->pauseId();
            std::printf("--- after %d actions\n%s\n", actions, m->pauseText().c_str());
            actions = 0;
        }
    }
}

} // namespace rt
