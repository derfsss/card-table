// Pinochle: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& pinochleInfo() {
    static const GameInfo info{
        "pinochle",
        "Pinochle",
        "Trick-taking",
        "Partners meld and take tricks with a 48-card pack.",
        4,
        4,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
