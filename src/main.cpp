// Card Table: classic card games for Windows, Linux and AmigaOS 4.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <string>

#include "tabletop/ui/app.hpp"
#include "ui/app.hpp"
#include "version.h" // generated at build time: CARDTABLE_VERSION, CARDTABLE_VERSION_DATE

#ifdef CARDTABLE_AMIGAOS4
static const char* __attribute__((used)) stackcookie = "$STACK: 262144";
static const char* __attribute__((used)) versiontag = "$VER: CardTable " CARDTABLE_VERSION " (" CARDTABLE_VERSION_DATE ") beta";
#endif

int main(int argc, char** argv) {
    tabletop::AppInfo info;
    info.title = "Card Table";
    info.id = "CardTable";
    info.urlId = "cardtable.game";
    tabletop::SingleCopy single(info);
    // Test runs (--shot, --prefs) may run beside a normal copy.
    bool testRun = false;
    for (int i = 1; i < argc; ++i) testRun = testRun || std::string(argv[i]) == "--shot" || std::string(argv[i]) == "--mouse" || std::string(argv[i]) == "--prefs" || std::string(argv[i]) == "--audit";
    if (!testRun && !single.claim()) return 0;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!tabletop::openWindow(info, argc, argv, &window, &renderer)) {
        SDL_Quit();
        return 1;
    }
    {
        std::string prefs;
        for (int i = 1; i + 1 < argc; ++i)
            if (std::string(argv[i]) == "--prefs") prefs = argv[i + 1];
        ct::App app;
        if (!app.init(window, renderer, prefs)) SDL_Log("Some assets failed to load; continuing.");
        // --shot FILE SECONDS, --demo GAME SEED [SPEED] (all computer; 3 = Instant), --play GAME SEED [SEATS],
        // --tutorial GAME [NEXTS] (presses Next that many times)
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            if (a == "--shot" && i + 2 < argc) {
                app.shotPath = argv[++i];
                app.shotAt = SDL_atof(argv[++i]);
            } else if (a == "--mouse" && i + 1 < argc) {
                // Steps split by ';', e.g. "w 1; d 740 280; m 600 260; u 340 232".
                std::string all = argv[++i];
                size_t pos = 0;
                while (pos <= all.size()) {
                    size_t end = all.find(';', pos);
                    if (end == std::string::npos) end = all.size();
                    const std::string one = all.substr(pos, end - pos);
                    char k = 0;
                    float x = 0, y = 0;
                    if (SDL_sscanf(one.c_str(), " %c %f %f", &k, &x, &y) >= 2) app.mouseSteps.push_back({k, x, y});
                    pos = end + 1;
                }
            } else if (a == "--tutorial" && i + 1 < argc) {
                const std::string game = argv[++i];
                const int nexts = (i + 1 < argc && argv[i + 1][0] != '-') ? SDL_atoi(argv[++i]) : 0;
                app.debugTutorial(game, nexts);
            } else if ((a == "--demo" || a == "--play") && i + 2 < argc) {
                const std::string game = argv[++i];
                const std::uint64_t seed = SDL_strtoull(argv[++i], nullptr, 10);
                int extra = (i + 1 < argc && argv[i + 1][0] != '-') ? SDL_atoi(argv[++i]) : -1;
                if (a == "--demo") app.debugStart(game, seed, true, extra < 0 ? 2 : extra, -1);
                else app.debugStart(game, seed, false, 1, extra);
            }
#ifdef CARDTABLE_TEXT_AUDIT
            else if (a == "--audit" && i + 1 < argc) {
                app.auditDir = argv[++i];
            } else if (a == "--audit-short-names") {
                app.auditShort = true;
            } else if (a == "--audit-pictures") {
                app.auditPictures = true;
            } else if (a == "--audit-only" && i + 1 < argc) {
                app.auditOnly = argv[++i];
            }
#endif
        }
#ifdef CARDTABLE_TEXT_AUDIT
        // The audit runs as fast as it can draw, at a steady 60 frames a
        // second of game time, and ignores the mouse and keys.
        if (!app.auditDir.empty()) {
            SDL_SetRenderVSync(renderer, 0);
            while (!app.wantsQuit()) {
                SDL_Event e;
                while (SDL_PollEvent(&e))
                    if (e.type == SDL_EVENT_QUIT) app.handleEvent(e);
                app.frame(1.0 / 60);
            }
        } else
#endif
        tabletop::runLoop(window, renderer, testRun ? nullptr : &single, app, argc, argv);
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
