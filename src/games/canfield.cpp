// Canfield: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& canfieldInfo() {
    static const GameInfo info{
        "canfield",
        "Canfield",
        "Solitaire",
        "A reserve of thirteen and a moving base card.",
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
