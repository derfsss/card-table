// Spite and Malice: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& spiteMaliceInfo() {
    static const GameInfo info{
        "spitemalice",
        "Spite and Malice",
        "Shedding",
        "Empty your pay-off pile first.",
        2,
        2,
        2,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
