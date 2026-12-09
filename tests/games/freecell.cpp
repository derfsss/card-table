#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;

namespace {
void freecellTests() {
    const GameInfo& g = freecellInfo();
    const int n = 200;
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    std::printf("  FreeCell computer player: won %d of %d, %d cards on the foundations on average\n", w, n, cards);
}
} // namespace

REGISTER_GAME_TEST("FreeCell", freecellTests);
