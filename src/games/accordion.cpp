// Accordion: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& accordionInfo() {
    static const GameInfo info{
        "accordion",
        "Accordion",
        "Solitaire",
        "Squeeze a row of 52 cards into one pile.",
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
