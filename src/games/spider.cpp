// Spider: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& spiderInfo() {
    static const GameInfo info{"spider", "Spider", "Solitaire", "Build runs from King to Ace in two packs.", 1, 1, 1, true, {}, nullptr};
    return info;
}

} // namespace ct
