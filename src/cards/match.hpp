// The interface every Card Table game implements, and what the launcher,
// the table screen, saves, the tests and (later) network play use. No SDL.
//
// - Every change goes through apply(), which refuses illegal actions.
// - waitingOn() is a set: several seats may act at once (Hearts passing).
// - The table screen draws a Scene the game builds for one viewer, and
//   turns clicks into actions through pick(). Hidden cards are never put in
//   another viewer's scene face up.
// - Computer players run on a copy from hiddenCopy(): every card that seat
//   cannot see is shuffled among the places it could be, so a computer
//   player cannot cheat even by accident.
// - All shuffling comes from the match's own seeded generator; a setup plus
//   the action list replays a game exactly (saves, undo, replays).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "cards/card.hpp"
#include "tabletop/rng.hpp"

namespace ct {

constexpr int kMaxSeats = 8;
constexpr float kScreenW = 1280, kScreenH = 720;
constexpr float kCardW = 72, kCardH = 100; // a full-size card on the table

// ---- Set-up -----------------------------------------------------------------

struct OptionDef {
    std::string key;   // saved in save files: never rename
    std::string label; // "No points on the first trick"
    std::string help;  // one line for the set-up screen
    std::vector<std::string> choices;
    int def = 0;       // the standard rules
    // Fixed by another option: while option `fixedBy` is set to `fixedWhen`,
    // this one is played as choice `fixedTo` and can't be changed.
    int fixedBy = -1, fixedWhen = -1, fixedTo = -1;
};

struct SeatSetup {
    std::string name;
    bool ai = false;
    int level = 2; // 1 Beginner, 2 Normal, 3 Expert
};

struct Setup {
    std::string game;            // GameInfo::id
    std::vector<SeatSetup> seats;
    std::vector<int> options;    // index per GameInfo::options entry
    std::uint64_t seed = 1;
    int opt(size_t i) const { return i < options.size() ? options[i] : 0; }
};

// ---- Actions ----------------------------------------------------------------

struct Action {
    int type = 0;
    int seat = 0;
    std::vector<int> args;
    bool operator==(const Action&) const = default;
};
std::string encodeAction(const Action& a);            // "type seat n a1 .. an"
bool decodeAction(const std::string& s, Action& out);

// ---- What the table screen shows -----------------------------------------

enum class Lay {
    Fan,    // a hand: cards side by side, overlapping to fit w
    Pile,   // a stack: only the top card shows (count shown)
    Column, // a solitaire column: overlapping downwards to fit h
    Row,    // side by side without overlap (a trick, a meld)
};

struct SceneCard {
    Card card = kNoCard;
    bool up = true;     // face up
    bool sel = false;   // selected (raised)
    bool dim = false;   // not playable now (greyed)
    bool glow = false;  // highlighted (last played, winning card): a gold ring
    bool fresh = false; // just drawn, just changed: a thin white ring
    bool meld = false;  // part of a meld in the hand: a thin green ring
    bool down = false;  // in a Column: a face-down card overlaps less
};

struct Zone {
    int id = 0;               // the game's own number
    Lay lay = Lay::Row;
    float x = 0, y = 0;       // top-left of the first card
    float w = 0, h = 0;       // the space a Fan / Column may use (0: natural)
    float scale = 1;          // 0.6 for small opponents' cards
    std::vector<SceneCard> cards;
    std::string label;        // drawn above the zone
    bool target = false;      // clicking the zone itself (e.g. empty) means something
    bool showEmpty = false;   // draw an outline when empty
    int count = -1;           // a Pile's card count to show (-1: cards.size())
};

struct Button {
    int id = 0;
    std::string label;
    bool enabled = true;
};

struct SeatTag {
    int seat = 0;
    float x = 0, y = 0;       // centre of the name plate
    std::string line2;        // score, cards held, bid...
    bool active = false;      // waiting on this seat
};

// A scoring track drawn on the table (the Cribbage board): a bar of `max`
// holes with a tick every `marks`, and a front and back peg.
struct Track {
    float x = 0, y = 0, w = 0;  // the bar, left end at x, y
    int max = 121;
    int marks = 5;
    std::string label;          // drawn to the left of the bar
    int value = 0;              // the front peg (0: at the start)
    int behind = -1;            // the back peg (-1: none)
    bool active = false;        // highlighted
};

struct Scene {
    std::vector<Zone> zones;
    std::vector<Track> tracks;
    std::vector<Button> buttons;
    std::vector<SeatTag> tags;
    std::string prompt;                // what the viewer should do now
    std::vector<std::string> sidebar;  // scores and other facts
};

// Where each card of a zone is drawn (shared by drawing and clicking).
struct Rect {
    float x, y, w, h;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
std::vector<Rect> cardRects(const Zone& z);
Rect zoneRect(const Zone& z); // the area for an empty or target zone

// A click on the table.
struct Pick {
    enum Kind { CardPick, ZonePick, ButtonPick } kind = CardPick;
    int zone = -1;  // Zone::id
    int index = -1; // card index within the zone
    int button = -1;
    bool operator==(const Pick&) const = default;
};

struct PickResult {
    bool act = false;
    Action action;
};

// Seat positions around the table, with the viewer at the bottom.
struct SeatPlace {
    float x, y;       // centre of the seat's area
    int side;         // 0 bottom, 1 left, 2 top, 3 right
};
SeatPlace seatPlace(int seat, int viewer, int seats);

// ---- The game ---------------------------------------------------------------

// One player's cards in an end-of-hand box (the poker showdown): the cards
// that score first, lit, then a gap and the rest.
struct PauseRow {
    std::string name;
    std::vector<Card> lit, rest;
    std::string text; // "a pair of Kings"
    bool win = false; // the whole row is highlighted
};

struct LogLine {
    int seat = -1;    // -1: everyone may see it; otherwise only that seat
    std::string text;
};

class Match;

// Tutorial mode: one stop on the tour of the table shown before the first
// move. `point` is a zone id from scene() (the box points at that zone), or
// one of the kPoint values for the program's own parts of the screen.
constexpr int kPointNothing = -1, kPointSidebar = -2, kPointLog = -3, kPointPrompt = -4, kPointButtons = -5,
              kPointTags = -6;
struct TutorialNote {
    std::string text;
    int point = kPointNothing;
};

struct GameInfo {
    std::string id;     // "hearts": saves and rules file (assets/rules/<id>.txt)
    std::string name;   // "Hearts"
    std::string family; // "Trick-taking", "Rummy", "Solitaire", "Shedding"
    std::string blurb;  // one line for the launcher
    int minSeats = 2, maxSeats = 4, defSeats = 4;
    bool solo = false;  // one player, with undo
    std::vector<OptionDef> options;
    std::unique_ptr<Match> (*create)(const Setup&) = nullptr; // nullptr: not available yet
    // The deal the tutorial uses (default options, you against Beginners):
    // pick one that shows the game's main moves early.
    std::uint64_t tutorialSeed = 1;
    // The options the tutorial uses (empty: the defaults), e.g. an easier
    // variant whose tutorial deal can be won.
    std::vector<int> tutorialOptions{};
};

// "1 card", "3 cards"; many: the plural when it isn't one + "s".
std::string countOf(long long n, const std::string& one, const std::string& many = "");

// A line of the result box: its place (equal places share one), who (a
// seat's name, or a side's names), their final score ("520 points", may
// be empty).
struct ResultLine {
    int place = 1;
    std::string who, score;
};

class Match {
public:
    virtual ~Match() = default;

    const Setup& setup() const { return setup_; }
    int seats() const { return static_cast<int>(setup_.seats.size()); }
    const std::string& seatName(int s) const { return setup_.seats[static_cast<size_t>(s)].name; }

    // Seats that must act now; empty when the game is over.
    virtual std::vector<int> waitingOn() const = 0;
    virtual bool isLegal(const Action& a) const = 0;
    bool apply(const Action& a);
    bool over() const { return waitingOn().empty(); }

    // Final placing, best first (ties keep seat order), and one line saying
    // who won, for the result screen.
    virtual std::vector<int> standings() const = 0;
    virtual std::string resultText() const;
    // The result box's lines, best first. Default: standings(), a seat a
    // line, with resultScore(). Partnership games give a line a side
    // (resultSides()).
    virtual std::vector<ResultLine> resultLines() const;
    // A seat's final score for the result box ("102 points", "2470 chips").
    virtual std::string resultScore(int) const { return {}; }
    // Every seat that won: the first in standings(), or in partnership games
    // the whole winning side (each override says so).
    virtual std::vector<int> winners() const {
        const auto s = standings();
        return s.empty() ? std::vector<int>{} : std::vector<int>{s.front()};
    }

    // A full copy, then the same with everything `seat` cannot see shuffled
    // among the places it could be. Computer players only ever see the latter.
    virtual std::unique_ptr<Match> clone() const = 0;
    std::unique_ptr<Match> hiddenCopy(int seat, tabletop::Rng& rng) const {
        auto c = clone();
        c->hideFrom(seat, rng);
        c->keepTables_ = false;
        c->pauseTable_.reset();
        return c;
    }
    // The action a computer player at `seat` takes. Called on a hiddenCopy.
    virtual Action aiAction(int seat, int level, tabletop::Rng& rng) const = 0;

    virtual Scene scene(int viewer, const std::vector<Pick>& sel) const = 0;
    // A click by `viewer`: may change the selection, may give an action.
    virtual PickResult pick(int viewer, std::vector<Pick>& sel, const Pick& p) const = 0;

    // True when `seat` will not act again in this match (out of chips, knocked
    // out, safe in the last deal): with only computers left the screen
    // offers to play the rest out at once.
    virtual bool seatOut(int) const { return false; }
    // End-of-hand boxes with rows of cards (poker): the screen's box is big.
    virtual bool cardSummaries() const { return false; }

    // Every legal action for a seat, where the game can list them (used by
    // tests and simple computer players; may be empty for games with too
    // many, which then must make aiAction cover everything).
    virtual std::vector<Action> legalActions(int seat) const = 0;

    // Tutorial mode (every game gives both; see docs/DESIGN.md, "Tutorial").
    // The tour of the table for `viewer`, shown in order before the first move.
    virtual std::vector<TutorialNote> tutorialTour(int viewer) const;
    // For a person at `seat` whose turn it is: what is going on and what they
    // may do now, in a few plain sentences, for this exact moment (phase,
    // what they must follow, what is allowed and why). Naming the best move
    // isn't needed: the screen offers a suggestion from the Normal computer.
    virtual std::string tutorialHelp(int seat) const;

    const std::vector<Action>& history() const { return history_; }
    const std::vector<LogLine>& log() const { return log_; }
    // A pause point for the screen: when pauseId changes, show pauseText
    // (end of a hand: scores) until the player clicks.
    int pauseId() const { return pauseId_; }
    const std::string& pauseText() const { return pauseText_; }
    // Card rows drawn after pauseText, then pauseAfter (no rows: text only).
    const std::vector<PauseRow>& pauseRows() const { return pauseRows_; }
    const std::string& pauseAfter() const { return pauseAfter_; }
    // The table as it was when the hand ended, shown behind the box even
    // when the next hand has been dealt.
    // Kept only for a match with keepTables(true) (the one on the screen,
    // not the computer players' copies).
    std::shared_ptr<const Match> pauseTable() const { return pauseTable_; }
    void keepTables(bool on) { keepTables_ = on; }

protected:
    explicit Match(const Setup& s) : setup_(s), rng_(s.seed) {}
    virtual void doApply(const Action& a) = 0;
    virtual void hideFrom(int seat, tabletop::Rng& rng) = 0;
    void say(const std::string& text, int seat = -1) { log_.push_back({seat, text}); }
    // Result lines for sides, best first: each side's seats and its score.
    // Sides with the same score share a place.
    std::vector<ResultLine> resultSides(const std::vector<std::pair<std::vector<int>, std::string>>& sides) const;
    // The table behind the box is kept as it is now, or as it was at
    // holdTable() for a game that deals the next hand before pausing.
    void pause(const std::string& text, std::vector<PauseRow> rows = {}, const std::string& after = "") {
        pauseText_ = text;
        pauseRows_ = std::move(rows);
        pauseAfter_ = after;
        ++pauseId_;
        pauseTable_.reset();
        if (keepTables_) pauseTable_ = held_ ? std::move(held_) : snapshot();
        held_.reset();
    }
    // Keeps the table as it is now for the next pause().
    void holdTable() {
        if (keepTables_) held_ = snapshot();
    }

    Setup setup_;
    tabletop::Rng rng_;
    std::vector<Action> history_;
    std::vector<LogLine> log_;
    int pauseId_ = 0;
    std::string pauseText_, pauseAfter_;
    std::vector<PauseRow> pauseRows_;

private:
    std::shared_ptr<const Match> snapshot() const {
        std::shared_ptr<Match> c = clone();
        c->pauseTable_.reset(); // no chain of old tables
        c->held_.reset();
        c->keepTables_ = false;
        return c;
    }
    std::shared_ptr<const Match> pauseTable_, held_;
    bool keepTables_ = false;
};

// Helpers for hideFrom(): shuffle the given card slots among themselves.
void shuffleSlots(std::vector<Card*>& slots, tabletop::Rng& rng);

// The game list, in launcher order.
const std::vector<const GameInfo*>& allGames();
const GameInfo* findGame(const std::string& id);
std::unique_ptr<Match> createMatch(const Setup& s); // nullptr: unknown game or not available

// Saves: the setup and the action list, replayed on load.
std::string saveMatch(const Match& m);
std::unique_ptr<Match> loadMatch(const std::string& text, std::string* error = nullptr);
// Replays a setup and actions (undo: all but the last).
std::unique_ptr<Match> replay(const Setup& s, const std::vector<Action>& actions, size_t count);

} // namespace ct
