// The table: draws any game's Scene, turns clicks into picks, runs the
// computer players, and shows the pass-the-screen cover, end-of-hand
// summaries and the result.
#pragma once
#include <memory>
#include <utility>
#include <vector>

#include "cards/match.hpp"
#include "tabletop/rng.hpp"
#include "tabletop/ui/render.hpp"

namespace ct {

class App;

class TableScreen {
public:
    // tutorial: the step-by-step mode (tour, then every move explained).
    TableScreen(App& app, std::unique_ptr<Match> m, bool tutorial = false);
    // Draws and updates one frame. Returns false when the player leaves the table.
    bool frame(double dt);
    const Match& match() const { return *m_; }
    int autoNext = 0; // testing: press the tutorial's Next this many times
#ifdef CARDTABLE_TEXT_AUDIT
    // The text audit: the person's moves made for them, every box closed
    // after a frame, the rest played out at once after auditCap frames.
    bool auditAuto = false;
    int auditCap = 2500;
    std::string auditPhase() const;
    bool auditPersonTurn() const; // a person to move, no box up
#endif

private:
    struct Hit {
        bool any = false;
        Pick pick;
    };
    void drawScene(const Scene& sc);
    struct LabelPlace {
        std::vector<std::string> lines; // none: no room
        float cx = 0, y = 0;            // the first line's centre and top
    };
    LabelPlace placeLabel(const Scene& sc, const Zone& z, float left, float right) const;
    // How much a box at r would cover of what the table shows: cards, empty
    // places and their labels, name plates (the seat to move most), the
    // buttons, the log and (withSidebar) the sidebar. Off the screen: huge.
    float coverCost(const Scene& sc, const Rect& r, bool withSidebar) const;
    // Of these places for a w x h box, the one covering least (the first of
    // equals: put the box's last place first to keep it still).
    Rect freeSpot(const Scene& sc, float w, float h, const std::vector<std::pair<float, float>>& places,
                  bool withSidebar, const Rect& mustSee) const;
    void drawZone(const Zone& z, bool hover, int hoverIndex, const LabelPlace& label);
    void drawOneCard(const SceneCard& c, const Rect& r, bool hovered);
    void drawTags(const Scene& sc);
    // Where the things that grow with names go this frame (drawScene).
    struct TagBox {
        Rect r;
        std::string name, l2, l3; // l3: the second line's end, when it needs two
        tabletop::Font nameFont = tabletop::Font::Normal;
    };
    void layoutTable(const Scene& sc);
    // s in maxW: a smaller font (smaller), then the seats' names in it cut
    // short, then s itself.
    // cut false: no final cut (the names as short as they go; may not fit).
    std::string fitNames(const std::string& s, float maxW, tabletop::Font& f, bool smaller, bool cut = true) const;
    Rect sidebarBox_{0, 0, 0, 0};
    std::vector<std::string> sidebarLines_;
    std::vector<TagBox> tagBoxes_;
    Rect buttonsBox_{0, 0, 0, 0}; // the game's buttons, this frame
    void drawTracks(const Scene& sc);
    void drawSidebar(const Scene& sc);
    // The end-of-hand box: 0 while open, 1 Continue, 2 Skip to the end.
    int drawPause(double dt);
    int pauseButtons(float y, float h);
    // Nobody at the screen can play again (out of the game): computers play on.
    bool onlyComputersLeft() const;
    void drawLog();
    float drawTopStrip(); // the header; returns where the strip's left part ends
    void drawPrompt(const std::string& prompt, float left, float right);
    Hit hitTest(const Scene& sc) const;
    Hit hitTest(const Scene& sc, float mx, float my) const;
    Hit dropHit(const Scene& sc) const; // where dragged cards would land
    bool dropAllowed(const Hit& h) const;
    void runComputers(double dt);
    void applyAction(const Action& a);
    void undo();
    int humanSeats() const;
    // The seat whose eyes the screen shows: a waiting human, else the last one.
    void chooseViewer();
    void finished();
    void flush(); // autosave and sounds, once a frame
    bool summaryClosesItself() const;
    // Tutorial mode.
    std::string unseenLog(); // log lines the viewer hasn't been shown yet (marks them shown)
    bool hasUnseenLog() const;
    std::string describe(const Action& a) const; // what an action does, in the log's words
    Rect pointRect(const Scene& sc, int point) const;
    // Draws the tutorial box; returns true while it holds up the game.
    bool drawTutorial(const Scene& sc, bool myTurn, bool overlay);

    App& app_;
    std::unique_ptr<Match> m_;
    tabletop::Rng aiRng_, hideRng_;
    int viewer_ = 0;
    int coverFor_ = -1;      // hot-seat: waiting for this seat to take the screen
    int lastShownPause_ = 0; // pauseId already shown
    bool showPause_ = false;
    bool peek_ = false; // the end-of-hand box put aside to look at the table
    bool skipping_ = false; // playing the rest out at once (Skip to the end)
    std::string pauseText_, pauseAfter_;
    std::vector<PauseRow> pauseRows_;
    std::shared_ptr<const Match> pauseTable_; // the finished hand, drawn behind the box
    bool showRules_ = false, showInfo_ = false, showMenu_ = false;
    bool dirty_ = false, soundCard_ = false, soundTurn_ = false;
    double pauseTimer_ = 0;
    bool tutorial_ = false;
    size_t tourStep_ = 0;
    std::vector<TutorialNote> tour_;
    size_t logShown_ = 0;
    std::string narration_; // computer moves waiting for "Next"
    std::string suggestion_;
    Action suggested_;
    bool hasSuggestion_ = false, tutorialHidden_ = false;
    Rect tutorialBox_{0, 0, 0, 0};
    float stripLeft_ = 0, stripRight_ = kScreenW; // free part of the header this frame
    float rulesScroll_ = 0;
    double aiWait_ = 0.8;
    bool resultShown_ = false, resultSound_ = false;
    std::vector<Pick> sel_;
    // Dragging picked-up cards (solitaire).
    bool dragArmed_ = false, dragging_ = false;
    float pressX_ = 0, pressY_ = 0;
    int dragZone_ = -1;
    std::vector<std::pair<SceneCard, Rect>> dragged_; // drawn last, this frame
    std::string rulesText_;
#ifdef CARDTABLE_TEXT_AUDIT
    int auditHeld_ = 0, auditFrames_ = 0, auditEnd_ = 0;
    bool auditPeeked_ = false; // the first end-of-hand box put aside once
    bool auditPress(); // true once a box has been up a frame
    void auditHuman(); // the person's move, made by the computer
    bool auditFrame(); // the end of a frame; true: leave the table
#else
    static constexpr bool auditAuto = false;
    bool auditPersonTurn() const { return false; }
    bool auditPress() { return false; }
    void auditHuman() {}
    bool auditFrame() { return false; }
#endif
};

} // namespace ct
