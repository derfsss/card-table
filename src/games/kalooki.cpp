// Kalooki (docs/rules/kalooki.md): the Jamaican contract game. Nine deals of
// 9 to 16 cards, each with its own contract of threes and fours; two packs
// and four jokers; calling discards out of turn; penalty points, lowest wins.
#include "families/contract/contract.hpp"
#include "games/games.hpp"

namespace ct {

namespace {

enum Opt { kOptShort, kOptMinFour, kOptJokers, kOptTack, kOptBend };

// Penalty points: joker 50, black ace 15, red ace 1, ten to king 10, others face value.
int kalookiValue(Card c) {
    if (isJoker(c)) return 50;
    const int r = rankOf(c);
    if (r == kAce) return isRed(c) ? 1 : 15;
    return r >= 10 ? 10 : r;
}

contract::Rules kalookiRules(const Setup& s) {
    contract::Rules r;
    r.name = "Kalooki";
    r.set = "three";
    r.sets = "threes";
    r.run = "four";
    r.runs = "fours";
    r.buy = "call";
    r.buys = "calls";
    const bool shortDeals = s.opt(kOptShort) == 1;
    r.deals = {
        {3, 0, shortDeals ? 12 : 9}, {2, 1, shortDeals ? 12 : 10}, {1, 2, shortDeals ? 12 : 11},
        {0, 3, 12}, {4, 0, 12}, {3, 1, 13}, {2, 2, 14}, {1, 3, 15}, {0, 4, 16},
    };
    r.packs = 2;
    r.jokers = s.opt(kOptJokers) == 1 ? 6 : 4;
    r.setMin = 3;
    r.runMin = 4;
    r.aceLow = true;
    r.maxJokers = 99;
    r.setNaturals = 2;
    r.noAdjacentJokers = true;
    r.oneJokerInShortRun = s.opt(kOptMinFour) == 1;
    r.highEndFirst = s.opt(kOptTack) == 0;
    r.jokerSwap = true;
    r.runsDistinctSuits = true;
    r.setsDistinctRanks = true;
    r.extraMelds = true;
    r.takeAfterDown = false;
    r.buyAfterDown = false;
    r.buyLimit = 3;
    r.buyExtra = 1;
    r.discardJokers = false;
    r.lastAllOut = false;
    r.bendDouble = s.opt(kOptBend) == 0;
    r.refills = 1;
    r.voidRedeal = true;
    r.value = &kalookiValue;
    r.notes = {"Three: 3+ of a rank, 2+ real cards", "Four: 4+ in a suit, no jokers side by side",
               r.highEndFirst ? "Fours grow upwards to the ace first" : "Fours grow at either end",
               "Jokers may not be discarded"};
    // The sidebar's line for each deal's contract: a four is a run.
    r.meldNotes = {"Three: 3+ of a rank, 2+ real cards", "Four: 4+ in a row in one suit",
                   "Three: 3+ of a rank; four: 4+ in a row, one suit"};
    r.valuesText = "Penalties: jokers 50, black aces 15, red aces 1, tens and pictures 10, the rest face value.";
    return r;
}

std::unique_ptr<Match> create(const Setup& s) { return contract::makeMatch(s, kalookiRules(s)); }

} // namespace

namespace contract {
std::unique_ptr<Match> makeKalookiTest(const Setup& s, const TestDeal& d) { return makeMatch(s, kalookiRules(s), &d); }
} // namespace contract

const GameInfo& kalookiInfo() {
    static const GameInfo info{
        "kalooki",
        "Kalooki",
        "Rummy",
        "Two packs, jokers and a new contract each deal.",
        2,
        6,
        4,
        false,
        {
            {"short", "Cards in the first deals", "How many cards are dealt in deals 1 to 3.",
             {"9, 10 and 11", "12 each"}, 0},
            {"minfour", "Jokers in a new four", "How many jokers a four of only four cards may hold when laid down.",
             {"Two (not side by side)", "One"}, 0},
            {"jokers", "Jokers", "Jokers in the two packs.", {"Four", "Six"}, 0},
            {"tackon", "Adding to fours", "Where cards may be added to a four on the table.",
             {"High end, then low after the ace", "Either end"}, 0},
            {"bend", "Down and out in one turn", "Going down and out on the same turn doubles the others' penalties.",
             {"Doubles penalties", "No extra"}, 0},
        },
        &create,
        62, // you play first and can go down within a few turns
    };
    return info;
}

} // namespace ct
