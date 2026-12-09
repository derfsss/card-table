// Beggar My Neighbour: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& beggarInfo() {
    static const GameInfo info{
        "beggar",
        "Beggar My Neighbour",
        "Family games",
        "Turn cards over and win the pile with court cards.",
        2,
        4,
        2,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
