// Casino: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& casinoInfo() {
    static const GameInfo info{
        "casino",
        "Casino",
        "Family games",
        "Capture cards from the table by pairing and building.",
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
