// Every game's GameInfo. A new game is a new file under src/games (or
// its own folder) defining one of these, plus a line in registry.cpp.
#pragma once
#include "cards/match.hpp"

namespace ct {

const GameInfo& heartsInfo();
const GameInfo& spadesInfo();
const GameInfo& ohHellInfo();
const GameInfo& whistInfo();
const GameInfo& euchreInfo();
const GameInfo& ginRummyInfo();
const GameInfo& rummy500Info();
const GameInfo& canastaInfo();
const GameInfo& klondikeInfo();
const GameInfo& freecellInfo();
const GameInfo& spiderInfo();
const GameInfo& crazyEightsInfo();
const GameInfo& goFishInfo();
const GameInfo& cheatInfo();
const GameInfo& presidentInfo();

} // namespace ct
