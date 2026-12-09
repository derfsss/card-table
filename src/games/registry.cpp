#include "games/games.hpp"

namespace ct {

const std::vector<const GameInfo*>& allGames() {
    static const std::vector<const GameInfo*> games = {
        &heartsInfo(),
        &spadesInfo(),
        &ohHellInfo(),
        &whistInfo(),
        &euchreInfo(),
        &ginRummyInfo(),
        &rummy500Info(),
        &canastaInfo(),
        &klondikeInfo(),
        &freecellInfo(),
        &spiderInfo(),
        &crazyEightsInfo(),
        &goFishInfo(),
        &cheatInfo(),
        &presidentInfo(),
    };
    return games;
}

} // namespace ct
