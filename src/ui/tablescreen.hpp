// The table: draws any game's Scene, turns clicks into picks, runs the
// computer players, and shows the pass-the-screen cover, end-of-hand
// summaries and the result.
#pragma once
#include <memory>
#include <vector>

#include "cards/match.hpp"
#include "tabletop/rng.hpp"

namespace ct {

class App;

class TableScreen {
public:
    TableScreen(App& app, std::unique_ptr<Match> m);
    // Draws and updates one frame. Returns false when the player leaves the table.
    bool frame(double dt);
    const Match& match() const { return *m_; }

private:
    struct Hit {
        bool any = false;
        Pick pick;
    };
    void drawScene(const Scene& sc);
    void drawZone(const Zone& z, bool hover, int hoverIndex);
    void drawTags(const Scene& sc);
    void drawSidebar(const Scene& sc);
    void drawLog();
    void drawTopStrip(const Scene& sc);
    Hit hitTest(const Scene& sc) const;
    void runComputers(double dt);
    void applyAction(const Action& a);
    void undo();
    int humanSeats() const;
    // The seat whose eyes the screen shows: a waiting human, else the last one.
    void chooseViewer();
    void finished();

    App& app_;
    std::unique_ptr<Match> m_;
    tabletop::Rng aiRng_, hideRng_;
    int viewer_ = 0;
    int coverFor_ = -1;      // hot-seat: waiting for this seat to take the screen
    int lastShownPause_ = 0; // pauseId already shown
    bool showPause_ = false;
    std::string pauseText_;
    bool showRules_ = false, showInfo_ = false, confirmLeave_ = false;
    float rulesScroll_ = 0;
    double aiWait_ = 0.8;
    bool resultShown_ = false, resultSound_ = false;
    std::vector<Pick> sel_;
    std::string rulesText_;
};

} // namespace ct
