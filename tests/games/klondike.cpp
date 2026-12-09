#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;

namespace {
void klondikeTests() {
    const GameInfo& g = klondikeInfo();
    const int n = 200;
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    std::printf("  Klondike computer player: won %d of %d, %d cards on the foundations on average\n", w, n, cards);
    std::vector<int> o = {1, 0, 1, 0};
    const int w3 = soloWinRate(g, n, &o, &cards);
    std::printf("  Klondike draw 3: won %d of %d, %d cards\n", w3, n, cards);
}
} // namespace

REGISTER_GAME_TEST("Klondike", klondikeTests);
