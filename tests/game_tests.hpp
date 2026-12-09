// Shared test helpers. Each game may add rule checks in tests/games/<id>.cpp,
// registered with REGISTER_GAME_TEST; core_tests.cpp runs them all, then
// soaks every available game.
#pragma once
#include <cstdio>
#include <string>
#include <vector>

#include "cards/match.hpp"

extern int g_fail;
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
void soakOne(const GameInfo& info, int n, std::uint64_t seed, int k, SoakStats& st, const std::vector<int>* opts = nullptr);

// A setup for tests: n seats named A, B, C..., all computer players at
// `level` unless humans says otherwise.
Setup testSetup(const GameInfo& info, int n, std::uint64_t seed, int level = 2);

// A text form of a scene for comparing (the leak check).
std::string sceneText(const Scene& sc);

using GameTestFn = void (*)();
struct GameTestReg {
    GameTestReg(const char* name, GameTestFn fn);
};
void runGameTests();

} // namespace ct

#define REGISTER_GAME_TEST(name, fn) static ::ct::GameTestReg g_reg_##fn(name, fn)
