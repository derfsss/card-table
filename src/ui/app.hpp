// The Card Table program: the launcher (pick a game, seats and options),
// the table screen that draws any game's Scene, settings and saves.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cards/match.hpp"
#include "ui/cardbacks.hpp"
#include "ui/gfx.hpp"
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

// Settings for every game (the Settings window). Each game's own rule
// options are kept per game in `games` and set on its launcher page.
struct Settings {
    // Display
    bool fullscreen = false;
    bool vsync = true;
    // Sound
    int effects = 7; // 0..10
    // Game
    int aiSpeed = 1;   // 0 slow, 1 normal, 2 fast, 3 instant (as in Pioneer)
    int summaries = 0; // end-of-hand summaries: 0 wait for Continue, 1 close by themselves
    std::string playerName = "Player";
    // Cards: "blue", "red" or a picture's file name in cardbacks/, and how
    // each picture fits (BackFit).
    std::string back = "blue";
    std::map<std::string, int> backFit;
    // Remembered, not shown in the window
    std::map<std::string, GamePrefs> games;
    std::string lastGame = "hearts";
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
    // Starts at the end of this frame (safe to call from the table screen).
    void startGame(const Setup& s);
    void openSettings();
    void launchNow(const Setup& s);
    // The step-by-step tutorial for a game: you against Beginners, its tutorial deal.
    void startTutorial(const GameInfo& g);
    void debugTutorial(const std::string& game, int nexts);
    void resumeGame(std::unique_ptr<Match> m);
    void toLauncher();
    void play(Sfx s) { audio.play(s); }

    Gfx gfx;
    tabletop::Input in;
    tabletop::Audio audio;
    Settings settings;
    // Where saves and settings live: the folders "saves" and "settings" in
    // the program's folder (created at startup when missing).
    std::string savesDir, settingsDir;

    // Debugging and screenshots: --shot FILE SECONDS saves the screen (BMP)
    // and quits; --demo / --play start a game straight away.
    std::string shotPath;
    double shotAt = -1;
    // --mouse "d X Y; m X Y; u X Y; w SECONDS": press, move, release, wait.
    struct MouseStep {
        char kind;
        float x, y;
    };
    std::vector<MouseStep> mouseSteps;
    double mouseWaitUntil_ = 0;
    void debugStart(const std::string& game, std::uint64_t seed, bool allComputer, int speed, int seats);

    void saveSettings();
    // Each game's own save: saves/<game id>.sav.
    std::string savePath(const std::string& gameId) const { return savesDir + gameId + ".sav"; }
    std::string readText(const std::string& path) const;
    bool writeText(const std::string& path, const std::string& text) const;
    // Rules text for the "How to play" panel (assets/rules/<id>.md).
    std::string rulesText(const std::string& gameId) const;
    std::string assetRoot;
    std::string backsDir; // cardbacks/: the player's own card-back pictures
    CardBacks backs;

private:
    void useBack(); // the chosen back, for drawCard
    void loadSettings();
    void loadGamePrefs(const std::string& id, const std::string& text);
    bool makeFolders(const std::string& root);
    void drawLauncher();
    void nameField(const std::string& name, bool editing, float x, float y, float w, float h);
    GamePrefs& prefsFor(const GameInfo& g);
    // The player rows; returns the y below the last one.
    float drawSeats(const GameInfo& g, GamePrefs& p, float x, float y);
    // The rule options, in a scrolling box (x, y, w, h).
    void drawOptions(const GameInfo& g, GamePrefs& p, float x, float y, float w, float h);
    void toggleFullscreen();
    void drawSettings();
    void drawBackChooser(float x, float w, float top); // Settings, Cards
    int backsFirst_ = -1; // the carousel's first card (-1: show the chosen one)
    std::string backsError_; // why a clicked picture can't be used
    void applySettings(const Settings& before);
    std::string settingsKey(const Settings& s) const; // the window's fields, for "changed?"

    SDL_Window* window_ = nullptr;
    std::unique_ptr<TableScreen> table_;
    bool quit_ = false;
    double clock_ = 0;
    int editingName_ = -1;
    bool showRules_ = false;
    float rulesScroll_ = 0;
    float optionsScroll_ = 0;
    int listPage_ = -1; // the game list's page (-1: the chosen game's)
    float listScroll_ = 0; // a long page's scroll (-1: show the chosen game)
    bool pendingLauncher_ = false;
    std::string message_;
    std::unique_ptr<Setup> pendingStart_;
    bool pendingTutorial_ = false;
    int pendingNexts_ = 0;
    bool showSettings_ = false;
    int settingsTab_ = 0;
    Settings edit_; // the Settings window's copy until Apply
#ifdef CARDTABLE_TEXT_AUDIT
public:
    std::string auditDir; // --audit DIR: tour every screen, report text past its box
    std::string auditOnly; // --audit-only GAME: that game's screens only
    bool auditPictures = false; // --audit-pictures: a picture of each table as well
    bool auditShort = false;    // --audit-short-names: everyday names instead of 16 W's

private:
    void auditStep();    // textaudit.cpp: the tour, a step a frame
    void auditPicture(); // a picture of the frame that found a new problem
    std::vector<std::function<bool(int)>> auditJobs_;
    size_t auditJob_ = 0;
    int auditK_ = 0;
    bool auditBuilt_ = false;
    float auditLastScroll_ = -1;
    std::string auditBase_;
    std::string auditShotName_;
    int auditResultShot_ = -1;
    int auditTurnShots_ = 0, auditTurnK_ = 0; // --audit-pictures: the person's turns taken
    bool auditPauseShot_ = false, auditPeekShot_ = false;
#endif
};

// The "How to play" panel: draws the rules text, scrolled; false when closed.
bool rulesPanel(Gfx& gfx, const tabletop::Input& in, const std::string& title, const std::string& text,
                float& scroll);

// The card art's corner radius at a drawn width.
float cardRadius(float w);
// A rounded rectangle filled in pieces that don't overlap (card shadows).
void fillRounded(Gfx& g, float x, float y, float w, float h, float rad, tabletop::Color c);
// A band of thickness t hugging the outside of a card's rounded outline.
void cardRing(Gfx& g, float x, float y, float w, float h, float t, tabletop::Color c);

// Draws one card (face or back) at x, y with the given size.
void drawCard(Gfx& gfx, Card c, bool up, float x, float y, float w, float h, bool dim = false);

// A computer player's name for a seat (the launcher's default).
std::string computerName(int seat);

// Plain-ASCII version of text for the bitmap fonts (suit symbols become words).
std::string asciiText(const std::string& s);

} // namespace ct
