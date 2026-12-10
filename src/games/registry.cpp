#include "games/games.hpp"

namespace ct {

// In launcher order: each family together, one page of the game list each.
const std::vector<const GameInfo*>& allGames() {
    static const std::vector<const GameInfo*> games = {
        // Trick-taking
        &heartsInfo(),
        &blackMariaInfo(),
        &spadesInfo(),
        &whistInfo(),
        &knockoutWhistInfo(),
        &ohHellInfo(),
        &euchreInfo(),
        &pitchInfo(),
        &ninetyNineInfo(),
        &pinochleInfo(),
        &bridgeInfo(),
        // Rummy
        &ginRummyInfo(),
        &rummy500Info(),
        &canastaInfo(),
        &kalookiInfo(),
        &shanghaiInfo(),
        // Shedding
        &crazyEightsInfo(),
        &cheatInfo(),
        &presidentInfo(),
        &durakInfo(),
        &sevensInfo(),
        &spiteMaliceInfo(),
        // Solitaire
        &klondikeInfo(),
        &freecellInfo(),
        &spiderInfo(),
        &yukonInfo(),
        &canfieldInfo(),
        &fortyThievesInfo(),
        &scorpionInfo(),
        &pyramidInfo(),
        &golfInfo(),
        &triPeaksInfo(),
        &clockInfo(),
        &accordionInfo(),
        // Family games
        &goFishInfo(),
        &oldMaidInfo(),
        &beggarInfo(),
        &warInfo(),
        &casinoInfo(),
        // Pub and casino
        &cribbageInfo(),
        &blackjackInfo(),
        &holdemInfo(),
        &omahaInfo(),
        &studInfo(),
        &drawInfo(),
    };
    return games;
}

} // namespace ct
