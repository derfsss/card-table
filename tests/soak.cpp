#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <sstream>
#if !defined(__amigaos4__)
#include <thread>
#endif

#include "games/games.hpp"
#include "tests/game_tests.hpp"

namespace ct {

namespace {
std::vector<std::pair<const char*, GameTestFn>>& registry() {
    static std::vector<std::pair<const char*, GameTestFn>> r;
    return r;
}
} // namespace

GameTestReg::GameTestReg(const char* name, GameTestFn fn) { registry().push_back({name, fn}); }

void runJobs(const std::vector<std::function<void()>>& jobs) {
#if defined(__amigaos4__)
    for (const auto& j : jobs) j();
#else
    int threads = static_cast<int>(std::thread::hardware_concurrency());
    if (const char* e = std::getenv("CT_JOBS")) threads = std::atoi(e);
    threads = std::clamp(threads, 1, 64);
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t i; (i = next++) < jobs.size();) jobs[i]();
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < threads; ++t) pool.emplace_back(work);
    work();
    for (std::thread& t : pool) t.join();
#endif
}

void runGameTests(const char* only) {
    const GameInfo* g = only ? findGame(only) : nullptr;
    std::vector<std::function<void()>> jobs;
    for (const auto& [name, fn] : registry()) {
        if (g && g->name != name) continue;
        jobs.push_back([name = name, fn = fn] {
            const int before = g_fail;
            fn();
            std::printf("%-14s rule tests %s\n", name, g_fail == before ? "passed" : "FAILED");
        });
    }
    runJobs(jobs);
}

void mergeStats(SoakStats& into, const SoakStats& part) {
    into.games += part.games;
    into.actions += part.actions;
    into.clicked += part.clicked;
    into.clickMisses += part.clickMisses;
    into.unfinished += part.unfinished;
    for (size_t l = 0; l < into.winsByLevel.size(); ++l) {
        into.winsByLevel[l] += part.winsByLevel[l];
        into.seatsByLevel[l] += part.seatsByLevel[l];
    }
}

Setup testSetup(const GameInfo& info, int n, std::uint64_t seed, int level) {
    Setup s;
    s.game = info.id;
    s.seed = seed;
    for (int i = 0; i < n; ++i) s.seats.push_back({std::string(1, char('A' + i)), true, level});
    for (const OptionDef& o : info.options) s.options.push_back(o.def);
    return s;
}

std::string pauseAll(const Match& m) {
    std::string t = m.pauseText() + "\n";
    for (const PauseRow& r : m.pauseRows()) {
        t += r.name + ": [";
        for (size_t i = 0; i < r.lit.size(); ++i) t += (i ? " " : "") + shortName(r.lit[i]);
        t += "]";
        for (Card c : r.rest) t += " " + shortName(c);
        t += " - " + r.text + (r.win ? " *" : "") + "\n";
    }
    return t + m.pauseAfter();
}

std::string sceneText(const Scene& sc) {
    std::ostringstream o;
    o << "P " << sc.prompt << '\n';
    for (const Zone& z : sc.zones) {
        o << "Z " << z.id << ' ' << int(z.lay) << ' ' << z.x << ' ' << z.y << ' ' << z.count << ' ' << z.label << ':';
        for (const SceneCard& c : z.cards)
            // The value is printed even face down: a scene must not carry
            // hidden values at all (face-down cards hold kNoCard).
            o << ' ' << c.card << (c.up ? "" : "d") << (c.sel ? "s" : "") << (c.dim ? "m" : "")
              << (c.glow ? "g" : "") << (c.fresh ? "f" : "") << (c.meld ? "m" : "");
        o << '\n';
    }
    for (const Button& b : sc.buttons) o << "B " << b.id << ' ' << b.label << ' ' << b.enabled << '\n';
    for (const SeatTag& t : sc.tags) o << "T " << t.seat << ' ' << t.line2 << ' ' << t.active << '\n';
    for (const std::string& s : sc.sidebar) o << "S " << s << '\n';
    return o.str();
}

void SoakStats::print(const GameInfo& g) const {
    // One printf for the whole line: other threads print too.
    char line[400], part[40];
    std::snprintf(line, sizeof line, "%-14s %4d games, %6.0f actions a game, clicker: %d actions, %d misses%s",
                  g.name.c_str(), games, games ? double(actions) / games : 0.0, clicked, clickMisses,
                  unfinished ? " UNFINISHED GAMES" : "");
    std::string s = line;
    if (!g.solo) {
        s += "; wins by level B/N/E: ";
        for (int l = 1; l <= 3; ++l) {
            std::snprintf(part, sizeof part, "%s%.0f%%", l > 1 ? "/" : "",
                          seatsByLevel[l] ? 100.0 * winsByLevel[l] / seatsByLevel[l] : 0.0);
            s += part;
        }
    }
    std::printf("%s\n", s.c_str());
}

namespace {

// Random clicks on what the scene offers, as a person might, until the game
// gives an action (or we give up). The selection is kept between clicks.
bool clickFor(const Match& m, int seat, tabletop::Rng& rng, Action& out) {
    std::vector<Pick> sel;
    for (int tries = 0; tries < 400; ++tries) {
        const Scene sc = m.scene(seat, sel);
        std::vector<Pick> options;
        for (const Zone& z : sc.zones) {
            for (int i = 0; i < static_cast<int>(z.cards.size()); ++i)
                if (!z.cards[static_cast<size_t>(i)].dim) options.push_back({Pick::CardPick, z.id, i, -1});
            if (z.target || z.cards.empty()) options.push_back({Pick::ZonePick, z.id, -1, -1});
        }
        for (const Button& b : sc.buttons)
            if (b.enabled) {
                // Buttons are clicked more often once something is selected.
                options.push_back({Pick::ButtonPick, -1, -1, b.id});
                if (!sel.empty()) options.push_back({Pick::ButtonPick, -1, -1, b.id});
            }
        if (options.empty()) return false;
        const Pick p = options[static_cast<size_t>(rng.below(static_cast<int>(options.size())))];
        const PickResult r = m.pick(seat, sel, p);
        if (r.act) {
            out = r.action;
            return true;
        }
        if (tries % 50 == 49) sel.clear(); // start again now and then
    }
    return false;
}

} // namespace

void soakOne(const GameInfo& info, int n, std::uint64_t seed, int k, SoakStats& st, const std::vector<int>* opts) {
    if (std::getenv("SOAK_TRACE")) std::printf("soak %s n=%d seed=%llu k=%d\n", info.id.c_str(), n, (unsigned long long)seed, k);
    Setup s = testSetup(info, n, seed);
    for (int i = 0; i < n; ++i) s.seats[static_cast<size_t>(i)].level = 1 + (k + i) % 3;
    if (opts) s.options = *opts;
    auto m = createMatch(s);
    CHECK(m != nullptr);
    if (!m) return;
    // As on the screen: the table each end-of-hand box shows is kept, and is
    // drawn below for every seat (its turn may be past the last seat).
    m->keepTables(true);
    int pauseSeen = m->pauseId();
    tabletop::Rng ai(seed * 31 + 7), clicks(seed * 17 + 3), hide(seed + 99);
    // hideFrom must really hide something: in a game with more than one seat,
    // some seat's copy must look different from where another seat sits.
    bool hidSomething = n == 1;
    // The tutorial's tour: there is one, and it points at things on the screen.
    {
        const auto tour = m->tutorialTour(0);
        CHECK(!tour.empty());
        const Scene sc0 = m->scene(0, {});
        for (const TutorialNote& t : tour) {
            CHECK(!t.text.empty());
            bool found = t.point <= kPointNothing && t.point >= kPointTags;
            for (const Zone& z : sc0.zones) found = found || z.id == t.point;
            if (!found)
                std::printf("FAIL %s: tutorial note points at zone %d, which isn't on the screen\n", info.id.c_str(),
                            t.point);
            g_fail += !found;
        }
    }
    const bool clicker = k % 2 == 1;
    int guard = 0;
    const int limit = 30000;
    while (!m->over() && ++guard < limit) {
        const auto waiting = m->waitingOn();
        CHECK(!waiting.empty());
        // The leak check, now and then: what each seat sees must not change
        // when everything hidden from it is shuffled.
        if (guard % 7 == 0)
            for (int v = 0; v < n; ++v) {
                auto h = m->hiddenCopy(v, hide);
                if (sceneText(m->scene(v, {})) != sceneText(h->scene(v, {}))) {
                    std::printf("FAIL %s seed %llu: seat %d's scene shows hidden cards\n", info.id.c_str(),
                                (unsigned long long)seed, v);
                    ++g_fail;
                    return;
                }
            }
        if (!hidSomething && guard % 5 == 0)
            for (int v = 0; v < n && !hidSomething; ++v) {
                auto h = m->hiddenCopy(v, hide);
                for (int u = 0; u < n && !hidSomething; ++u)
                    if (u != v && sceneText(h->scene(u, {})) != sceneText(m->scene(u, {}))) hidSomething = true;
            }
        const int who = waiting[static_cast<size_t>(guard % static_cast<int>(waiting.size()))];
        Action a;
        bool fromClicks = false;
        if (clicker && who == 0) {
            if (clickFor(*m, who, clicks, a)) {
                fromClicks = true;
                ++st.clicked;
            } else {
                ++st.clickMisses;
            }
        }
        if (!fromClicks) {
            auto h = m->hiddenCopy(who, hide);
            a = h->aiAction(who, s.seats[static_cast<size_t>(who)].level, ai);
        }
        if (!m->isLegal(a)) {
            std::printf("FAIL %s seed %llu: %s action %s is illegal\n", info.id.c_str(), (unsigned long long)seed,
                        fromClicks ? "clicked" : "computer", encodeAction(a).c_str());
            ++g_fail;
            return;
        }
        if (guard % 11 == 0) CHECK(!m->tutorialHelp(who).empty());
        if (guard % 13 == 0) {
            const auto legal = m->legalActions(who);
            for (const Action& l : legal) CHECK(m->isLegal(l));
        }
        CHECK(m->apply(a));
        ++st.actions;
        if (m->pauseId() != pauseSeen) {
            pauseSeen = m->pauseId();
            if (const auto pt = m->pauseTable())
                for (int v = -1; v < n; ++v) CHECK(!sceneText(pt->scene(v, {})).empty());
        }
        if (guard % 97 == 0) {
            auto copy = loadMatch(saveMatch(*m));
            CHECK(copy && saveMatch(*copy) == saveMatch(*m));
        }
    }
    ++st.games;
    // The result box: every seat once, a score on every line, and the
    // first place shared by exactly the winners.
    if (m->over() && n > 1) {
        const auto lines = m->resultLines();
        std::vector<int> seen(static_cast<size_t>(n), 0);
        size_t firsts = 0;
        bool scored = true;
        for (const ResultLine& l : lines) {
            scored = scored && !l.score.empty();
            // "A", "A and B", "A, B and C" (test seats are named A, B, ...)
            std::string who = l.who;
            for (const std::string& sep : {std::string(" and "), std::string(", ")})
                for (size_t at; (at = who.find(sep)) != std::string::npos;) who.replace(at, sep.size(), "|");
            size_t count = 0;
            for (size_t p = 0; p <= who.size();) {
                const size_t q = std::min(who.find('|', p), who.size());
                const std::string name = who.substr(p, q - p);
                for (int s = 0; s < n; ++s)
                    if (m->seatName(s) == name) ++seen[static_cast<size_t>(s)];
                ++count;
                p = q + 1;
            }
            if (l.place == 1) firsts += count;
        }
        const bool once = std::all_of(seen.begin(), seen.end(), [](int c) { return c == 1; });
        if (!scored || !once || firsts != m->winners().size()) {
            std::printf("FAIL %s seed %llu: result lines (scored %d, every seat once %d, firsts %zu, winners %zu)\n",
                        info.id.c_str(), (unsigned long long)seed, scored, once, firsts, m->winners().size());
            ++g_fail;
        }
    }
    // War and Beggar My Neighbour show no hidden card to anyone (every pile
    // face down, even to its owner): nothing for hiddenCopy to hide.
    if (!hidSomething && info.id != "war" && info.id != "beggar") {
        std::printf("FAIL %s seed %llu: hiddenCopy never hid anything (computer players could see every card)\n",
                    info.id.c_str(), (unsigned long long)seed);
        ++g_fail;
    }
    if (!m->over()) {
        ++st.unfinished;
        std::printf("FAIL %s seed %llu: not finished after %d actions\n", info.id.c_str(), (unsigned long long)seed, limit);
        ++g_fail;
        return;
    }
    std::string err;
    auto copy = loadMatch(saveMatch(*m), &err);
    CHECK(copy != nullptr);
    if (copy) {
        CHECK(copy->over());
        CHECK(copy->standings() == m->standings());
        CHECK(saveMatch(*copy) == saveMatch(*m));
    }
    const auto st0 = m->standings();
    CHECK(static_cast<int>(st0.size()) == n);
    CHECK(!m->resultText().empty());
    if (!st0.empty()) {
        for (int i = 0; i < n; ++i) ++st.seatsByLevel[static_cast<size_t>(s.seats[static_cast<size_t>(i)].level)];
        // Every winning seat (the whole side in partnership games) counts.
        const auto won = m->winners();
        CHECK(std::find(won.begin(), won.end(), st0.front()) != won.end());
        for (int w : won) ++st.winsByLevel[static_cast<size_t>(s.seats[static_cast<size_t>(w)].level)];
    }
}

} // namespace ct
