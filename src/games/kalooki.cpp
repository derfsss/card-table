// Kalooki: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& kalookiInfo() {
    static const GameInfo info{
        "kalooki",
        "Kalooki",
        "Rummy",
        "Two packs, jokers and a new contract each deal.",
        2,
        6,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
