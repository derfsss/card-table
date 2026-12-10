// Seven-Card Stud: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& studInfo() {
    static const GameInfo info{
        "stud",
        "Seven-Card Stud",
        "Pub and casino",
        "Three cards down, four up, best five wins.",
        2,
        7,
        5,
        false,
        {},
        nullptr,
    };
    return info;
}

} // namespace ct
