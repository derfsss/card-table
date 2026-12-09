// Scorpion: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& scorpionInfo() {
    static const GameInfo info{
        "scorpion",
        "Scorpion",
        "Solitaire",
        "Build whole suits in the columns, King down to Ace.",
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
