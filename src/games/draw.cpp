// Five-Card Draw: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& drawInfo() {
    static const GameInfo info{
        "draw",
        "Five-Card Draw",
        "Pub and casino",
        "Bet, change up to three cards, bet again.",
        2,
        6,
        5,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
