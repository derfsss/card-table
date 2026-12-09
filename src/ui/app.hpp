// The Card Table program: the launcher (pick a game, seats and options),
// the table screen that draws any game's Scene, settings and saves.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"
#include "tabletop/ui/app.hpp"
#include "tabletop/ui/audio.hpp"
#include "tabletop/ui/render.hpp"

namespace ct {

using tabletop::Color;
using tabletop::Font;

enum Sfx { kSfxClick, kSfxCard, kSfxShuffle, kSfxTurn, kSfxWin };

struct GamePrefs {
    std::vector<SeatSetup> seats; // the last set-up used for this game
    std::vector<int> options;
};

struct Settings {
    std::map<std::string, GamePrefs> games;
    std::string lastGame = "hearts";
    std::string playerName = "You";
    int aiSpeed = 1;      // 0 slow, 1 normal, 2 fast, 3 instant
    int effects = 7;      // 0..10
    bool fullscreen = false;
};

class TableScreen;

class App : public tabletop::Screen {
public:
    App();
    ~App() override;
    bool init(SDL_Window* w, SDL_Renderer* r, const std::string& prefOverride);
    void handleEvent(const SDL_Event& e) override;
    void frame(double dt) override;
    bool wantsQuit() const override { return quit_; }

    // Starts a game from a setup (fresh) or a saved/replayed match.
    void startGame(const Setup& s);
    void resumeGame(std::unique_ptr<Match> m);
    void toLauncher();
    void play(Sfx s) { audio.play(s); }

    tabletop::Renderer gfx;
    tabletop::Input in;
    tabletop::Audio audio;
    Settings settings;
    std::string prefDir;

    // Debugging and screenshots: --shot FILE SECONDS saves the screen (BMP)
    // and quits; --demo / --play start a game straight away.
    std::string shotPath;
    double shotAt = -1;
    void debugStart(const std::string& game, std::uint64_t seed, bool allComputer, int speed, int seats);

    void saveSettings();
    std::string autosavePath() const { return prefDir + "autosave.txt"; }
    std::string readText(const std::string& path) const;
    bool writeText(const std::string& path, const std::string& text) const;
    // Rules text for the "How to play" panel (assets/rules/<id>.md).
    std::string rulesText(const std::string& gameId) const;
    std::string assetRoot;

private:
    void loadSettings();
    void drawLauncher();
    GamePrefs& prefsFor(const GameInfo& g);
    void drawSeats(const GameInfo& g, GamePrefs& p, float x, float y);
    void drawOptions(const GameInfo& g, GamePrefs& p, float x, float y);
    void toggleFullscreen();

    SDL_Window* window_ = nullptr;
    std::unique_ptr<TableScreen> table_;
    bool quit_ = false;
    double clock_ = 0;
    int editingName_ = -1;
    bool showRules_ = false;
    float rulesScroll_ = 0;
    bool pendingLauncher_ = false;
    std::string message_;
};

// The "How to play" panel: draws the rules text, scrolled; false when closed.
bool rulesPanel(tabletop::Renderer& gfx, const tabletop::Input& in, const std::string& title, const std::string& text,
                float& scroll);

// Draws one card (face or back) at x, y with the given size.
void drawCard(tabletop::Renderer& gfx, Card c, bool up, float x, float y, float w, float h, bool dim = false);

// Plain-ASCII version of text for the bitmap fonts (suit symbols become words).
std::string asciiText(const std::string& s);

} // namespace ct
