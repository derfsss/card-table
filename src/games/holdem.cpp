// Texas Hold'em: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& holdemInfo() {
    static const GameInfo info{
        "holdem",
        "Texas Hold'em",
        "Pub and casino",
        "Two cards each, five shared, and the chips.",
        2,
        8,
        6,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
