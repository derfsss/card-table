// Pyramid: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& pyramidInfo() {
    static const GameInfo info{
        "pyramid",
        "Pyramid",
        "Solitaire",
        "Pair cards that add up to thirteen.",
        1,
        1,
        1,
        true,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
