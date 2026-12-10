// Omaha: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& omahaInfo() {
    static const GameInfo info{
        "omaha",
        "Omaha",
        "Pub and casino",
        "Four hole cards; use exactly two of them.",
        2,
        8,
        6,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
