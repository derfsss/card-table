// Forty Thieves: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& fortyThievesInfo() {
    static const GameInfo info{
        "fortythieves",
        "Forty Thieves",
        "Solitaire",
        "Two packs, ten columns, one card at a time.",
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
