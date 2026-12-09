// Shanghai Rummy: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& shanghaiInfo() {
    static const GameInfo info{
        "shanghai",
        "Shanghai Rummy",
        "Rummy",
        "Seven contracts, buying cards out of turn.",
        3,
        8,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
