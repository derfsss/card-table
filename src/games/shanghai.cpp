// Shanghai Rummy (docs/rules/shanghai.md): seven deals of 11 cards, each with
// a contract of sets and runs; buying the discard out of turn (twice a deal,
// with two cards from the stock); the last contract must take every card.
// Penalty points, lowest wins.
#include "families/contract/contract.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

enum Opt { kOptAces, kOptBuyCards, kOptBuys, kOptLast, kOptValues };

// Penalty points (pagat's Shanghai): 2-7 5, 8-K 10, aces 20, jokers 50.
int shanghaiValue(Card c) {
    if (isJoker(c)) return 50;
    const int r = rankOf(c);
    if (r == kAce) return 20;
    return r >= 8 ? 10 : 5;
}
// Contract Rummy's: pips face value, pictures 10, aces 15, jokers 15.
int contractValue(Card c) {
    if (isJoker(c)) return 15;
    const int r = rankOf(c);
    if (r == kAce) return 15;
    return r >= 10 ? 10 : r;
}

contract::Rules shanghaiRules(const Setup& s) {
    contract::Rules r;
    r.name = "Shanghai Rummy";
    r.deals = {{2, 0, 11}, {1, 1, 11}, {0, 2, 11}, {3, 0, 11}, {2, 1, 11}, {1, 2, 11}, {0, 3, 11}};
    const bool big = s.seats.size() >= 6;
    r.packs = big ? 3 : 2;
    r.jokers = big ? 6 : 4;
    r.setMin = 3;
    r.runMin = 4;
    r.aceLow = s.opt(kOptAces) == 1;
    r.maxJokers = 1;
    r.setNaturals = 2;
    r.jokerSwap = false;
    r.runsDistinctSuits = false;
    r.noTouchingRuns = true;
    r.setsDistinctRanks = true;
    r.extraMelds = false;
    r.takeAfterDown = true;
    r.buyAfterDown = true;
    r.buyLimit = s.opt(kOptBuys) == 1 ? 3 : 2;
    r.buyExtra = s.opt(kOptBuyCards) == 1 ? 1 : 2;
    r.discardJokers = true;
    r.lastAllOut = s.opt(kOptLast) == 0;
    r.bendDouble = false;
    r.refills = 2;
    r.voidRedeal = false;
    const bool cr = s.opt(kOptValues) == 1;
    r.value = cr ? &contractValue : &shanghaiValue;
    r.notes = {"Set: 3+ of a rank; run: 4+ in a row, one suit","One joker at most in a meld",
               r.aceLow ? "Aces high or low in runs" : "Aces high only (no A-2-3-4)"};
    if (r.lastAllOut) r.notes.push_back("Last deal: meld every card, no discard");
    r.valuesText = cr ? "Penalties: aces and jokers 15, pictures 10, the rest face value."
                      : "Penalties: jokers 50, aces 20, 8 to king 10, 2 to 7 five.";
    return r;
}

std::unique_ptr<Match> create(const Setup& s) { return contract::makeMatch(s, shanghaiRules(s)); }

} // namespace

namespace contract {
std::unique_ptr<Match> makeShanghaiTest(const Setup& s, const TestDeal& d) { return makeMatch(s, shanghaiRules(s), &d); }
} // namespace contract

const GameInfo& shanghaiInfo() {
    static const GameInfo info{
        "shanghai",
        "Shanghai Rummy",
        "Rummy",
        "Seven contracts, buying cards out of turn.",
        3,
        8,
        4,
        false,
        {
            {"aces", "Aces in runs", "Whether A-2-3-4 is a run as well as J-Q-K-A (never K-A-2).",
             {"High only", "High or low"}, 0},
            {"buycards", "Cards with a buy", "Stock cards a player takes with each discard bought.", {"Two", "One"}, 0},
            {"buys", "Buys per deal", "How many discards each player may buy in one deal.", {"Two", "Three"}, 0},
            {"last", "The last deal", "Whether the last contract must use every card, with no discard.",
             {"Meld every card", "Like the others"}, 0},
            {"values", "Penalty values", "What cards left in hand cost.",
             {"Shanghai (5/10/20/50)", "Contract Rummy (face, aces 15)"}, 0},
        },
        &create,
        8, // you play first and can go down on your second or third turn
    };
    return info;
}

} // namespace ct
