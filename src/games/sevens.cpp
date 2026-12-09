// Sevens: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& sevensInfo() {
    static const GameInfo info{
        "sevens",
        "Sevens",
        "Shedding",
        "Build out from the sevens, suit by suit.",
        3,
        8,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
