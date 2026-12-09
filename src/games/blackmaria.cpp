// Black Maria: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& blackMariaInfo() {
    static const GameInfo info{
        "blackmaria",
        "Black Maria",
        "Trick-taking",
        "Hearts the British way: dodge the Queen of Spades.",
        3,
        7,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
