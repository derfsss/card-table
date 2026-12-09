// Euchre: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& euchreInfo() {
    static const GameInfo info{"euchre", "Euchre", "Trick-taking", "Partners, a short deck and the bowers.", 4, 4, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
