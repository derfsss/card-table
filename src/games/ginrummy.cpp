// Gin Rummy: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& ginRummyInfo() {
    static const GameInfo info{"ginrummy", "Gin Rummy", "Rummy", "Two players form sets and runs and knock.", 2, 2, 2, false, {}, nullptr};
    return info;
}

} // namespace ct
