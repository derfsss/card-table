// President: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& presidentInfo() {
    static const GameInfo info{"president", "President", "Shedding", "Climb the ranks by shedding your cards first.", 3, 7, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
