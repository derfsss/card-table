// Durak: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& durakInfo() {
    static const GameInfo info{
        "durak",
        "Durak",
        "Shedding",
        "Fight off every attack; the last one holding cards is the fool.",
        2,
        6,
        3,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
