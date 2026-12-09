// Crazy Eights: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& crazyEightsInfo() {
    static const GameInfo info{"crazyeights", "Crazy Eights", "Shedding", "Match the suit or rank; eights are wild.", 2, 6, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
