// Spades: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& spadesInfo() {
    static const GameInfo info{"spades", "Spades", "Trick-taking", "Partners bid and take tricks; spades are always trumps.", 4, 4, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
