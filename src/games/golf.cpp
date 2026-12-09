// Golf: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& golfInfo() {
    static const GameInfo info{
        "golf",
        "Golf",
        "Solitaire",
        "Clear the columns one higher or one lower.",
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
