// Yukon: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& yukonInfo() {
    static const GameInfo info{
        "yukon",
        "Yukon",
        "Solitaire",
        "Like Klondike, but any face-up card can move.",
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
