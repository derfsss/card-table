// Pitch: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& pitchInfo() {
    static const GameInfo info{
        "pitch",
        "Pitch",
        "Trick-taking",
        "Bid for High, Low, Jack and Game.",
        2,
        7,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
