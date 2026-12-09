// Clock: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& clockInfo() {
    static const GameInfo info{
        "clock",
        "Clock",
        "Solitaire",
        "Go round the clock before the Kings come up.",
        1,
        1,
        1,
        true,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
