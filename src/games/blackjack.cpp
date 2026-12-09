// Blackjack: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& blackjackInfo() {
    static const GameInfo info{
        "blackjack",
        "Blackjack",
        "Pub and casino",
        "Get closer to 21 than the dealer.",
        1,
        5,
        1,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
