// Canasta: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& canastaInfo() {
    static const GameInfo info{"canasta", "Canasta", "Rummy", "Partners build melds of seven with two packs.", 4, 4, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
