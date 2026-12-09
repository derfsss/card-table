// War: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& warInfo() {
    static const GameInfo info{
        "war",
        "War",
        "Family games",
        "Higher card wins; ties go to war.",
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
