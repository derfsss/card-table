// Contract rummy: a new contract each deal (so many sets and so many runs to
// lay down before anything else), then laying off, buying the discard out of
// turn, and penalty points for what is left in your hand. Kalooki and
// Shanghai Rummy are this one engine with different rule tables.
//
// Melds in actions: [kind, start, n, cards...]: kind 0 a set (start = its
// rank, 2..14), kind 1 a run (start = the place of its first card, 1..14,
// the ace 1 low or 14 high; the cards in order, a joker standing for the
// place it is at).
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"

namespace ct::contract {

struct Contract {
    int sets = 0, runs = 0;
    int deal = 10; // cards dealt to each player
};

struct Rules {
    std::string name;                                // "Kalooki"
    std::string set = "set", sets = "sets";          // "three", "threes" in Kalooki
    std::string run = "run", runs = "runs";
    std::string buy = "buy", buys = "buys";          // "call" in Kalooki
    std::vector<Contract> deals;                     // one per deal, in order
    int packs = 2, jokers = 4;
    int setMin = 3, runMin = 4;
    bool aceLow = true;                              // A-2-3-4 (aces are always high too)
    int maxJokers = 99;                              // in one meld
    int setNaturals = 2;                             // real cards a set needs
    bool noAdjacentJokers = false;                   // in a run
    bool oneJokerInShortRun = false;                 // a new run of runMin cards: one joker at most
    bool highEndFirst = false;                       // a run grows upwards until it reaches the ace
    bool jokerSwap = false;                          // the real card replaces a run's joker, which moves to the end
    bool runsDistinctSuits = false;                  // one player's runs: all different suits
    bool noTouchingRuns = false;                     // a contract's runs of one suit may not join up
    bool setsDistinctRanks = true;                   // one player's sets: all different ranks
    bool extraMelds = false;                         // new melds after going down
    bool takeAfterDown = true;                       // may take the discard in turn once down
    bool buyAfterDown = true;
    int buyLimit = 2;                                // buys per player per deal
    int buyExtra = 2;                                // stock cards taken with each buy
    bool discardJokers = true;
    bool lastAllOut = false;                         // the last deal: meld every card at once, no discard
    bool bendDouble = false;                         // out on the turn you go down: others pay double
    int refills = 2;                                 // times one deal may rebuild the stock from the pile
    bool voidRedeal = false;                         // then the deal is void and dealt again (once)
    int (*value)(Card) = nullptr;                    // penalty points
    std::vector<std::string> notes;                  // rule notes: the first is shown in the sidebar
    std::vector<std::string> meldNotes;              // instead, by contract: sets only, runs only, both
    std::string valuesText;                          // "Jokers 50, ..." for the tutorial
};

// A position to start from (tests): this deal of the table uses these cards
// instead of a shuffle; later deals are shuffled as usual.
struct TestDeal {
    int deal = 0;                                    // index into Rules::deals
    int dealer = 0;
    std::vector<std::vector<Card>> hands;
    std::vector<Card> discard;                       // bottom first
    std::vector<Card> stock;                         // back() is the top card
    std::vector<int> scores;                         // empty: zeros
};

enum ActType {
    kDraw = 0,    // []: the top of the stock (others may then buy the discard)
    kTake = 1,    // []: the top discard
    kBuy = 2,     // []: out of turn, the discard plus Rules::buyExtra stock cards
    kPass = 3,    // []: not buying
    kGoDown = 4,  // [count, meld...]: the contract
    kMeld = 5,    // [meld]: another meld once down (Kalooki)
    kLayoff = 6,  // [meld index, card, place]: place = the set's rank, or the run's new end
    kSwap = 7,    // [meld index, card]: the real card for a run's joker
    kDiscard = 8, // [card]
    kView = 9,    // [mode]: sort the hand by suit (0) or rank (1)
};

std::unique_ptr<Match> makeMatch(const Setup& s, const Rules& r, const TestDeal* test = nullptr);

// Appends a meld to action args.
void addMeld(std::vector<int>& args, bool run, int start, const std::vector<Card>& cards);

// Test hooks: a seat's running penalty score, whether it has gone down, and
// the deal being played (0-based); 0 / false for another game.
int testScore(const Match& m, int seat);
bool testDown(const Match& m, int seat);
int testDeal(const Match& m);
int testHandSize(const Match& m, int seat);
// The cards of a meld on the table, in order (empty if none).
std::vector<Card> testMeld(const Match& m, int meld);

// The games (defined in src/games/kalooki.cpp and shanghai.cpp).
std::unique_ptr<Match> makeKalookiTest(const Setup& s, const TestDeal& d);
std::unique_ptr<Match> makeShanghaiTest(const Setup& s, const TestDeal& d);

} // namespace ct::contract
