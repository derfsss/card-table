// TriPeaks: not written yet. The launcher lists it as "(soon)".
#include "games/games.hpp"

namespace ct {

const GameInfo& triPeaksInfo() {
    static const GameInfo info{
        "tripeaks",
        "TriPeaks",
        "Solitaire",
        "Clear three peaks one higher or one lower.",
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
