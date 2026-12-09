// Cheat: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& cheatInfo() {
    static const GameInfo info{"cheat", "Cheat", "Shedding", "Play cards face down and call the bluffs.", 3, 6, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
