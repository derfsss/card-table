// Contract Bridge: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& bridgeInfo() {
    static const GameInfo info{
        "bridge",
        "Contract Bridge",
        "Trick-taking",
        "Partners bid a contract, then make it.",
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
