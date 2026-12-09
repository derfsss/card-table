// Whist: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& whistInfo() {
    static const GameInfo info{"whist", "Whist", "Trick-taking", "The classic partnership game of tricks and trumps.", 4, 4, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
