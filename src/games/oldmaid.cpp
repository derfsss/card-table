// Old Maid: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& oldMaidInfo() {
    static const GameInfo info{
        "oldmaid",
        "Old Maid",
        "Family games",
        "Pair your cards and don't be left with the Old Maid.",
        2,
        6,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
