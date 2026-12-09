// Knockout Whist: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& knockoutWhistInfo() {
    static const GameInfo info{
        "knockoutwhist",
        "Knockout Whist",
        "Trick-taking",
        "Win a trick each hand or you are knocked out.",
        2,
        7,
        4,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
