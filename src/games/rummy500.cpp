// Rummy 500: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& rummy500Info() {
    static const GameInfo info{"rummy500", "Rummy 500", "Rummy", "Meld from the discard pile; first to 500.", 2, 6, 3, false, {}, nullptr};
    return info;
}

} // namespace ct
