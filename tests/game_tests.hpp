// Shared test helpers. Each game may add rule checks in tests/games/<id>.cpp,
// registered with REGISTER_GAME_TEST; core_tests.cpp runs them all, then
// soaks every available game.
#pragma once
#include <atomic>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "cards/match.hpp"

// Failed checks: the total over every thread, and (read as an int) this
// thread's own count, so a test can compare before and after while other
// games' tests run on other threads.
struct FailCount {
    std::atomic<int> total{0};
    static int& mine() {
        thread_local int n = 0;
        return n;
    }
    FailCount& operator+=(int k) {
        total += k;
        mine() += k;
        return *this;
    }
    FailCount& operator++() { return *this += 1; }
    operator int() const { return mine(); }
};
extern FailCount g_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                                   \
            ++g_fail;                                                                                                  \
        }                                                                                                              \
    } while (0)

namespace ct {

struct SoakStats {
    int games = 0, actions = 0, clicked = 0, clickMisses = 0, unfinished = 0;
    std::vector<int> winsByLevel = std::vector<int>(4, 0), seatsByLevel = std::vector<int>(4, 0);
    void print(const GameInfo& g) const;
};

// Plays one game of `info` with n seats (computer players of mixed levels;
// on odd k seat 0 is driven by the clicker), checking everything listed in
// core_tests.cpp. opts: option choices (nullptr: the defaults).
// Merges another part's counts into this one (soaks run in parts, in parallel).
void mergeStats(SoakStats& into, const SoakStats& part);

// Runs the jobs on a pool of threads (CT_JOBS sets how many; default: one
// per processor; 1 on AmigaOS). Each job runs whole on one thread.
void runJobs(const std::vector<std::function<void()>>& jobs);

void soakOne(const GameInfo& info, int n, std::uint64_t seed, int k, SoakStats& st, const std::vector<int>* opts = nullptr);

// A setup for tests: n seats named A, B, C..., all computer players at
// `level` unless humans says otherwise.
Setup testSetup(const GameInfo& info, int n, std::uint64_t seed, int level = 2);

// A text form of a scene for comparing (the leak check).
std::string sceneText(const Scene& sc);
// The whole end-of-hand box as text: pauseText, each card row as
// "Name: [lit] rest - hand" (short card names, "*" after a winner), pauseAfter.
std::string pauseAll(const Match& m);

using GameTestFn = void (*)();
struct GameTestReg {
    GameTestReg(const char* name, GameTestFn fn);
};
// The game-specific rule checks, in parallel; only: a game id (nullptr: all).
void runGameTests(const char* only = nullptr);

} // namespace ct

#define REGISTER_GAME_TEST(name, fn) static ::ct::GameTestReg g_reg_##fn(name, fn)
