#include "games/games.hpp"
#include "tests/games/solitaire_stats.hpp"

using namespace ct;

namespace {
void spiderTests() {
    const GameInfo& g = spiderInfo();
    const int n = 40;
    int cards = 0;
    const int w = soloWinRate(g, n, nullptr, &cards);
    std::printf("  Spider computer player: won %d of %d, %d cards on the foundations on average\n", w, n, cards);
    for (int suits = 1; suits <= 2; ++suits) {
        std::vector<int> o = {suits, 0, 1};
        const int w2 = soloWinRate(g, n, &o, &cards);
        std::printf("  Spider (option %d) computer player: won %d of %d, %d cards\n", suits, w2, n, cards);
    }
}
} // namespace

REGISTER_GAME_TEST("Spider", spiderTests);
