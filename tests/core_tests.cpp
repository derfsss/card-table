// Card Table core tests: card and layout helpers, game-specific rule
// checks, and a soak test that plays every available game many times,
// computer against computer, checking after every action:
// - the computer's action (chosen on a hiddenCopy) is legal in the real game;
// - legalActions() agrees with isLegal();
// - every viewer's scene shows nobody else's hidden cards face up (checked
//   where the game says which cards are whose: opponent zones);
// - the game can be driven by clicks: a "clicker" that clicks cards and
//   buttons in the scene reaches legal actions;
// - the game ends, and a save replays to the same state.
// Run: cardtabletests [games-per-setup] [only-game-id]
// The games are played on every processor at once (CT_JOBS=n to change).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#if !defined(__amigaos4__)
#include <mutex>
#endif
#include <set>
#include <string>

#include "cards/table.hpp"
#include "games/games.hpp"
#include "tests/game_tests.hpp"

using namespace ct;

#if defined(__amigaos4__)
struct TestMutex { // the tests run on one thread there
    void lock() {}
    void unlock() {}
};
#else
using TestMutex = std::mutex;
#endif

FailCount g_fail;

static void testCards() {
    CHECK(makeDeck().size() == 52);
    CHECK(makeDeck(2, 4).size() == 108);
    CHECK(rankOf(makeCard(kSpades, kQueen)) == kQueen && suitOf(makeCard(kSpades, kQueen)) == kSpades);
    CHECK(cardName(makeCard(kHearts, kAce)) == "Ace of Hearts");
    CHECK(shortName(makeCard(kClubs, 10)) == "10C");
    CHECK(lowRank(makeCard(kClubs, kAce)) == 1);
    Action a{3, 1, {5, -2, 40}}, b;
    CHECK(decodeAction(encodeAction(a), b) && a == b);
    CHECK(!decodeAction("x", b));
    std::vector<Card> h = {1, 2, 3, 2};
    CHECK(removeCards(h, {2, 2}) && h.size() == 2);
    CHECK(!removeCards(h, {9}) && h.size() == 2);
    // Every game in the list has a unique id and sane seat counts.
    std::set<std::string> ids;
    for (const GameInfo* g : allGames()) {
        CHECK(ids.insert(g->id).second);
        CHECK(g->minSeats >= 1 && g->minSeats <= g->defSeats && g->defSeats <= g->maxSeats && g->maxSeats <= kMaxSeats);
        for (const OptionDef& o : g->options) CHECK(o.def >= 0 && o.def < static_cast<int>(o.choices.size()));
    }
}

// Each game's soak is cut into parts (one per seat count, one per option,
// the tutorial) that run in parallel; a game's line is printed when its last
// part is done. The seeds are the same however the parts are run.
static void soakAll(int perSetup, const char* only) {
    struct GameRun {
        const GameInfo* g = nullptr;
        SoakStats st;
        int partsLeft = 0;
    };
    std::vector<std::unique_ptr<GameRun>> runs;
    TestMutex mu;
    std::vector<std::function<void()>> jobs;
    for (const GameInfo* g : allGames()) {
        if (!g->create) {
            std::printf("%-14s not available yet\n", g->name.c_str());
            continue;
        }
        if (only && g->id != only) continue;
        runs.push_back(std::make_unique<GameRun>());
        GameRun* run = runs.back().get();
        run->g = g;
        std::vector<std::function<void(SoakStats&)>> parts;
        for (int n = g->minSeats; n <= g->maxSeats; ++n)
            parts.push_back([g, n, perSetup](SoakStats& st) {
                for (int k = 0; k < perSetup; ++k) soakOne(*g, n, 1000 + static_cast<std::uint64_t>(k) * 7919 + n, k, st);
            });
        // Every option set to each of its choices once, with the default seat count.
        for (size_t o = 0; o < g->options.size(); ++o)
            parts.push_back([g, o](SoakStats& st) {
                for (int c = 0; c < static_cast<int>(g->options[o].choices.size()); ++c) {
                    std::vector<int> opts(g->options.size());
                    for (size_t i = 0; i < opts.size(); ++i) opts[i] = g->options[i].def;
                    opts[o] = c;
                    soakOne(*g, g->defSeats, 77 + o * 31 + static_cast<std::uint64_t>(c), static_cast<int>(o + c), st,
                            &opts);
                }
            });
        // The tutorial's own game (you against Beginners, its chosen deal), and
        // the game must give its own tour and help, not the generic ones.
        parts.push_back([g](SoakStats& st) {
            Setup t = testSetup(*g, g->defSeats, g->tutorialSeed);
            for (size_t i = 0; i < t.seats.size(); ++i) t.seats[i].level = 1;
            CHECK(g->tutorialOptions.empty() || g->tutorialOptions.size() == g->options.size());
            if (g->tutorialOptions.size() == g->options.size()) t.options = g->tutorialOptions;
            soakOne(*g, g->defSeats, g->tutorialSeed, 0, st, &t.options);
            auto m = createMatch(t);
            if (m && m->tutorialTour(0).front().text == m->Match::tutorialTour(0).front().text) {
                std::printf("FAIL %s: no tutorial of its own (tutorialTour/tutorialHelp)\n", g->id.c_str());
                ++g_fail;
            }
        });
        run->partsLeft = static_cast<int>(parts.size());
        for (auto& part : parts)
            jobs.push_back([run, part, &mu] {
                SoakStats st;
                part(st);
                std::lock_guard<TestMutex> lock(mu);
                mergeStats(run->st, st);
                if (--run->partsLeft == 0) run->st.print(*run->g);
            });
    }
    runJobs(jobs);
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0); // output survives a crash
    const int per = argc > 1 ? std::atoi(argv[1]) : 6;
    const char* only = argc > 2 ? argv[2] : nullptr;
    testCards();
    runGameTests(only); // game-specific rule checks (tests/games/<id>.cpp)
    soakAll(per, only);
    if (g_fail.total) {
        std::printf("%d check(s) failed\n", g_fail.total.load());
        return 1;
    }
    std::printf("all tests passed\n");
    return 0;
}
