// Cribbage: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& cribbageInfo() {
    static const GameInfo info{
        "cribbage",
        "Cribbage",
        "Pub and casino",
        "Peg your way round the board to 121.",
        2,
        3,
        2,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
