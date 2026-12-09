// Go Fish: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& goFishInfo() {
    static const GameInfo info{"gofish", "Go Fish", "Shedding", "Ask for cards and collect books of four.", 2, 6, 4, false, {}, nullptr};
    return info;
}

} // namespace ct
