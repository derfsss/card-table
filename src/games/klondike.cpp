// Klondike: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& klondikeInfo() {
    static const GameInfo info{"klondike", "Klondike", "Solitaire", "The classic patience: build the foundations up.", 1, 1, 1, true, {}, nullptr};
    return info;
}

} // namespace ct
