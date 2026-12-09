// Oh Hell: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& ohHellInfo() {
    static const GameInfo info{"ohhell", "Oh Hell", "Trick-taking", "Bid exactly how many tricks you will take.", 3, 7, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
