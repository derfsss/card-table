// Ninety-Nine: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& ninetyNineInfo() {
    static const GameInfo info{
        "ninetynine",
        "Ninety-Nine",
        "Trick-taking",
        "Bid with three of your own cards.",
        3,
        4,
        3,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
