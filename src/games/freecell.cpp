// FreeCell: not written yet (the launcher shows it as coming soon).
#include "games/games.hpp"

namespace ct {

const GameInfo& freecellInfo() {
    static const GameInfo info{"freecell", "FreeCell", "Solitaire", "Every card face up and four free cells.", 1, 1, 1, true, {}, nullptr};
    return info;
}

} // namespace ct
