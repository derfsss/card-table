#include "ui/tablescreen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "ui/app.hpp"

namespace ct {

namespace {
const Color kText{250, 246, 232}, kDimText{200, 210, 200}, kGold{236, 196, 90};
const Color kPanel{10, 30, 18, 200}, kPanelEdge{120, 160, 120, 200};
constexpr float kRaise = 14;
constexpr float kButtonsY = 505;
constexpr float kLogX = 1096; // the log, bottom right (not in solitaire)
constexpr float kTrackLabelW = 130; // a scoring track's label, at most

// The same pacing as Pioneer: seconds between computer moves at Slow,
// Normal, Fast and Instant. At Instant a whole burst of moves runs each frame.
double aiDelay(int speed) {
    static const double d[] = {1.1, 0.55, 0.18, 0.0};
    return d[std::clamp(speed, 0, 3)];
}
constexpr int kInstantBudget = 400; // computer moves per frame at Instant
constexpr double kSummarySeconds = 4.0;
constexpr float kDragStart = 6; // pixels the mouse moves before a press becomes a drag

} // namespace

TableScreen::TableScreen(App& app, std::unique_ptr<Match> m, bool tutorial)
    : app_(app), m_(std::move(m)), aiRng_(m_->setup().seed * 2654435761ull + 17), hideRng_(m_->setup().seed + 5),
      tutorial_(tutorial) {
    m_->keepTables(true);
    lastShownPause_ = m_->pauseId(); // a resumed game doesn't repeat an old summary
    rulesText_ = app_.rulesText(m_->setup().game);
    aiWait_ = aiDelay(app_.settings.aiSpeed) + 0.4;
    viewer_ = -1;
    for (int s = 0; s < m_->seats(); ++s)
        if (!m_->setup().seats[static_cast<size_t>(s)].ai && viewer_ < 0) viewer_ = s;
    chooseViewer();
    // With more than one person at this screen, the first one takes it too.
    if (humanSeats() > 1 && viewer_ >= 0) coverFor_ = viewer_;
    if (tutorial_) {
        tour_ = m_->tutorialTour(std::max(viewer_, 0));
        logShown_ = m_->log().size(); // the tour covers the deal
    }
    app_.play(kSfxShuffle);
}

// ---- Tutorial -------------------------------------------------------------

bool TableScreen::hasUnseenLog() const {
    for (size_t i = logShown_; i < m_->log().size(); ++i)
        if (m_->log()[i].seat < 0 || m_->log()[i].seat == viewer_) return true;
    return false;
}

std::string TableScreen::unseenLog() {
    std::string out;
    for (; logShown_ < m_->log().size(); ++logShown_) {
        const LogLine& l = m_->log()[logShown_];
        if (l.seat < 0 || l.seat == viewer_) out += (out.empty() ? "" : "\n") + asciiText(l.text);
    }
    return out;
}

std::string TableScreen::describe(const Action& a) const {
    auto c = m_->clone();
    const size_t before = c->log().size();
    if (!c->apply(a)) return "";
    std::string out;
    for (size_t i = before; i < c->log().size(); ++i) {
        const LogLine& l = c->log()[i];
        if (l.seat < 0 || l.seat == viewer_) out += (out.empty() ? "" : " ") + asciiText(l.text);
    }
    return out;
}

Rect TableScreen::pointRect(const Scene& sc, int point) const {
    switch (point) {
    case kPointSidebar: return sidebarBox_.w > 0 ? sidebarBox_ : Rect{8, 38, 232, 170};
    case kPointLog: return {kLogX, 440, 178, 272};
    case kPointPrompt: return {kScreenW / 2 - 300, 2, 600, 28};
    case kPointButtons:
        return buttonsBox_.w > 0 ? Rect{buttonsBox_.x - 4, buttonsBox_.y - 4, buttonsBox_.w + 8, buttonsBox_.h + 8}
                                 : Rect{kScreenW / 2 - 260, 500, 520, 44};
    case kPointTags:
        for (size_t i = 0; i < sc.tags.size() && i < tagBoxes_.size(); ++i)
            if (sc.tags[i].seat == viewer_) {
                const Rect& r = tagBoxes_[i].r;
                return {r.x - 4, r.y - 4, r.w + 8, r.h + 8};
            }
        return {0, 0, 0, 0};
    default: break;
    }
    for (const Zone& z : sc.zones)
        if (z.id == point) {
            Rect r = zoneRect(z);
            if (r.w < 8) r = {z.x, z.y, kCardW * z.scale, kCardH * z.scale};
            return r;
        }
    return {0, 0, 0, 0};
}

// a and b closer than gap (b empty: no).
static bool overlapsRect(const Rect& a, const Rect& b, float gap) {
    return b.w > 0 && a.x < b.x + b.w + gap && b.x - gap < a.x + a.w && a.y < b.y + b.h + gap && b.y - gap < a.y + a.h;
}

bool TableScreen::drawTutorial(const Scene& sc, bool myTurn, bool overlay) {
    auto& g = app_.gfx;
    auto& in = app_.in;
    const tabletop::Input none{};
    const tabletop::Input& bin = overlay ? none : in;
    if (tutorialHidden_) {
        tutorialBox_ = {0, 0, 0, 0};
        if (g.button(bin, stripLeft_, 4, 130, 24, "Show tutorial", true, true, Font::Small)) {
            tutorialHidden_ = false;
            logShown_ = m_->log().size(); // carry on from here
        }
        stripLeft_ += 140;
        return false;
    }
    // What the box says now, and whether the game waits for it.
    std::string title, text;
    Rect target{0, 0, 0, 0};
    bool holds = false;
    enum { kTour, kNarrate, kHelp, kWatch } mode = kWatch;
    if (tourStep_ < tour_.size()) {
        mode = kTour;
        title = "Tutorial  " + std::to_string(tourStep_ + 1) + " of " + std::to_string(tour_.size());
        text = asciiText(tour_[tourStep_].text);
        target = pointRect(sc, tour_[tourStep_].point);
        holds = true;
    } else if (!narration_.empty()) {
        mode = kNarrate;
        title = "What just happened";
        text = narration_;
        holds = true;
    } else if (myTurn) {
        mode = kHelp;
        title = "Your turn";
        // Moves made meanwhile (others acting at the same time) come first.
        const size_t keep = logShown_;
        const std::string meanwhile = unseenLog();
        logShown_ = keep;
        if (!meanwhile.empty()) text = "Just now: " + meanwhile + "\n\n";
        text += asciiText(m_->tutorialHelp(viewer_));
        if (!suggestion_.empty()) text += "\n\nSuggestion: " + suggestion_;
    } else {
        // The latest move this seat may see; the explanation comes with the
        // next turn.
        title = "Watching";
        std::string last;
        for (size_t i = m_->log().size(); i-- > 0 && last.empty();) {
            const LogLine& l = m_->log()[i];
            if (l.seat < 0 || l.seat == viewer_) last = asciiText(l.text);
        }
        text = last.empty() ? "The others are playing." : "Just now: " + last;
    }
    // The box: where it covers least of the table (never what it points
    // at), top right first; it stays put while its place is as good as any.
    // Wide and short: the corner between the top seat and the right-hand
    // seat is the free space at most tables.
    // Narrower (and taller) when that covers less.
    Rect spot{0, 0, 0, 0};
    float spotCost = -1;
    for (const float bw : {520.0f, 380.0f}) {
        const float bh = g.textWrapped(text, 0, 0, bw - 28, Color{}, Font::Small, false) + 96;
        std::vector<std::pair<float, float>> places;
        if (tutorialBox_.w == bw) places.push_back({tutorialBox_.x, tutorialBox_.y});
        for (float py : {38.0f, kScreenH - bh - 8, 150.0f, 260.0f, 380.0f, kScreenH - bh - 140})
            for (float px : {kScreenW - bw - 8, 8.0f, 250.0f, (kScreenW - bw) / 2, kLogX - bw - 8, sidebarBox_.x - bw - 8})
                places.push_back({px, py});
        const Rect r = freeSpot(sc, bw, bh, places, true, target);
        const float c = coverCost(sc, r, true) + (target.w > 0 && overlapsRect(r, target, 8) ? 1e9f : 0);
        if (spotCost < 0 || c < spotCost * 0.8f) { // the wide box unless the narrow one is clearly better
            spot = r;
            spotCost = c;
        }
    }
    const float x = spot.x, y = spot.y, w = spot.w, h = spot.h;
    if (target.w > 0) {
        const Uint8 a = static_cast<Uint8>(160 + 90 * ((SDL_GetTicks() / 400) % 2));
        const Color gold{236, 196, 90, a};
        for (int k = 0; k < 3; ++k) g.rect(target.x - 4 - k, target.y - 4 - k, target.w + 8 + 2 * k, target.h + 8 + 2 * k, gold);
        g.line(x + (target.x > x ? w : 0), y + 30, target.x + target.w / 2, target.y + target.h / 2, 2, gold);
    }
    tutorialBox_ = {x, y, w, h};
    g.panel(x, y, w, h, Color{40, 30, 8, 240}, Color{236, 196, 90});
    g.text(title, x + 14, y + 10, Color{236, 196, 90}, Font::Normal);
    g.textWrapped(text, x + 14, y + 40, w - 28, Color{250, 246, 232}, Font::Small);
    const float by = y + h - 42;
    if (g.button(bin, x + w - 76, y + 6, 66, 24, "Hide", true, false, Font::Small)) {
        // Hidden, the game plays on like a normal one.
        tutorialHidden_ = true;
        tourStep_ = tour_.size();
        narration_.clear();
        return false;
    }
    const bool autoPress = autoNext > 0 && !overlay && (mode == kTour || mode == kNarrate || mode == kHelp);
    if (autoPress) --autoNext;
    if (mode == kTour) {
        if (g.button(bin, x + 14, by, 120, 32, "Skip tour", true, false, Font::Small)) tourStep_ = tour_.size();
        if (g.button(bin, x + w - 134, by, 120, 32, "Next", true, true, Font::Small) || (!overlay && in.enter) ||
            autoPress)
            ++tourStep_;
    } else if (mode == kNarrate) {
        if (g.button(bin, x + w - 134, by, 120, 32, "Next", true, true, Font::Small) || (!overlay && in.enter) ||
            autoPress) {
            narration_.clear();
            suggestion_.clear();
            hasSuggestion_ = false;
        }
    } else if (mode == kHelp) {
        if (g.button(bin, x + 14, by, 160, 32, "Suggest a move", true, false, Font::Small) ||
            (autoPress && !hasSuggestion_)) {
            const SeatSetup& me = m_->setup().seats[static_cast<size_t>(viewer_)];
            (void)me;
            auto h2 = m_->hiddenCopy(viewer_, hideRng_);
            suggested_ = h2->aiAction(viewer_, 2, aiRng_);
            hasSuggestion_ = m_->isLegal(suggested_);
            suggestion_ = hasSuggestion_ ? describe(suggested_) : "";
            if (hasSuggestion_ && suggestion_.empty()) suggestion_ = "(this move adds nothing to the log)";
        }
        if (hasSuggestion_ && (g.button(bin, x + 184, by, 140, 32, "Do it for me", true, true, Font::Small) ||
                               autoPress)) {
            const Action a = suggested_;
            hasSuggestion_ = false;
            suggestion_.clear();
            sel_.clear();
            applyAction(a);
        }
    }
    return holds;
}

int TableScreen::humanSeats() const {
    int n = 0;
    for (const SeatSetup& s : m_->setup().seats) n += !s.ai;
    return n;
}

void TableScreen::chooseViewer() {
    const auto waiting = m_->waitingOn();
    for (int s : waiting)
        if (!m_->setup().seats[static_cast<size_t>(s)].ai) {
            if (s != viewer_) {
                const int before = viewer_;
                viewer_ = s;
                sel_.clear();
                if (humanSeats() > 1 && before >= 0) coverFor_ = s;
            }
            return;
        }
}

void TableScreen::applyAction(const Action& a) {
    // Tutorial: what happened before your own move has been seen; what your
    // move causes (a trick won) is explained next.
    if (tutorial_ && viewer_ >= 0 && a.seat == viewer_ && m_->isLegal(a)) logShown_ = m_->log().size();
    if (!m_->apply(a)) return;
    // Saving and sounds happen once a frame (flush), not once a move, so
    // Instant speed isn't slowed down by them.
    dirty_ = true;
    soundCard_ = true;
    if (m_->pauseId() != lastShownPause_) {
        lastShownPause_ = m_->pauseId();
        pauseText_ = m_->pauseText();
        pauseRows_ = m_->pauseRows();
        pauseAfter_ = m_->pauseAfter();
        pauseTable_ = m_->pauseTable();
        showPause_ = true;
        pauseTimer_ = 0;
    }
    chooseViewer();
    const auto w = m_->waitingOn();
    if (viewer_ >= 0 && a.seat != viewer_ && std::find(w.begin(), w.end(), viewer_) != w.end() &&
        !m_->setup().seats[static_cast<size_t>(viewer_)].ai && coverFor_ < 0 && !showPause_)
        soundTurn_ = true;
    aiWait_ = aiDelay(app_.settings.aiSpeed);
    if (m_->over()) finished();
}

void TableScreen::finished() {
    dirty_ = false;
    if (!tutorial_) std::remove(app_.savePath(m_->setup().game).c_str());
}

void TableScreen::flush() {
    if (dirty_ && !m_->over() && !tutorial_) app_.writeText(app_.savePath(m_->setup().game), saveMatch(*m_));
    dirty_ = false;
    if (soundTurn_) app_.play(kSfxTurn);
    else if (soundCard_) app_.play(kSfxCard);
    soundCard_ = soundTurn_ = false;
}

void TableScreen::undo() {
    // Solo games: replay everything but the last action.
    if (m_->history().empty()) return;
    const auto acts = m_->history();
    auto r = replay(m_->setup(), acts, acts.size() - 1);
    if (!r) return;
    m_ = std::move(r);
    m_->keepTables(true);
    lastShownPause_ = m_->pauseId();
    sel_.clear();
    resultShown_ = false;
    app_.writeText(app_.savePath(m_->setup().game), saveMatch(*m_));
}

void TableScreen::runComputers(double dt) {
    if (skipping_) {
        // Only computers left: play on as fast as possible, a slice of time a
        // frame so the screen stays alive, with no boxes between hands.
        const Uint64 start = SDL_GetTicks();
        while (!m_->over() && SDL_GetTicks() - start < 30) {
            int who = -1;
            for (int s : m_->waitingOn())
                if (m_->setup().seats[static_cast<size_t>(s)].ai) {
                    who = s;
                    break;
                }
            if (who < 0) break;
            const SeatSetup& seat = m_->setup().seats[static_cast<size_t>(who)];
            auto h = m_->hiddenCopy(who, hideRng_);
            const auto before = m_->history().size();
            applyAction(h->aiAction(who, seat.level, aiRng_));
            if (m_->history().size() == before) break;
            showPause_ = false;
            pauseTable_.reset();
        }
        soundCard_ = soundTurn_ = false;
        if (m_->over() || !onlyComputersLeft()) skipping_ = false;
        return;
    }
    aiWait_ -= dt;
    if (aiWait_ > 0) return;
    if (tutorial_ && !tutorialHidden_) {
        if (tourStep_ < tour_.size() || !narration_.empty() || m_->over() || showPause_ || coverFor_ >= 0) return;
        const auto w = m_->waitingOn();
        // When you act at the same time as the computers (passing, say), their
        // moves don't hold you up: you see them together afterwards.
        const bool together = viewer_ >= 0 && std::find(w.begin(), w.end(), viewer_) != w.end();
        if (!together && hasUnseenLog()) {
            narration_ = unseenLog(); // what led up to this move first
            return;
        }
        // Computers answering at the same time (all deciding whether to call,
        // say) answer together, and their answers are explained in one box.
        std::vector<int> group;
        for (int s : w)
            if (m_->setup().seats[static_cast<size_t>(s)].ai) group.push_back(s);
        if (group.empty()) return;
        if (group.size() > 1 && !together) {
            for (int s : group) {
                const auto now = m_->waitingOn();
                if (std::find(now.begin(), now.end(), s) == now.end()) continue;
                const SeatSetup& seat = m_->setup().seats[static_cast<size_t>(s)];
                auto h = m_->hiddenCopy(s, hideRng_);
                applyAction(h->aiAction(s, seat.level, aiRng_));
                if (showPause_ || m_->over()) break;
            }
        } else {
            const int s = group.front();
            const SeatSetup& seat = m_->setup().seats[static_cast<size_t>(s)];
            auto h = m_->hiddenCopy(s, hideRng_);
            applyAction(h->aiAction(s, seat.level, aiRng_));
        }
        if (!together) narration_ = unseenLog();
        aiWait_ = together ? 0.0 : 0.35;
        return;
    }
    // One move at a time so each can be seen; at Instant, a burst of moves a
    // frame, stopping as soon as a person has something to do or see.
    int budget = app_.settings.aiSpeed >= 3 ? kInstantBudget : 1;
    while (budget-- > 0) {
        if (m_->over() || showPause_ || coverFor_ >= 0) return;
        int who = -1;
        for (int s : m_->waitingOn())
            if (m_->setup().seats[static_cast<size_t>(s)].ai) {
                who = s;
                break;
            }
        if (who < 0) {
            auditHuman();
            return;
        }
        const SeatSetup& seat = m_->setup().seats[static_cast<size_t>(who)];
        auto h = m_->hiddenCopy(who, hideRng_);
        const Action a = h->aiAction(who, seat.level, aiRng_);
        const auto before = m_->history().size();
        applyAction(a);
        if (m_->history().size() == before) {
            SDL_Log("Computer chose an illegal move for seat %d in %s", who, m_->setup().game.c_str());
            return;
        }
    }
}

bool TableScreen::summaryClosesItself() const {
    if (humanSeats() == 0) return pauseTimer_ >= std::min(kSummarySeconds, aiDelay(app_.settings.aiSpeed) * 4);
    return app_.settings.summaries == 1 && pauseTimer_ >= kSummarySeconds;
}

// ---- Drawing --------------------------------------------------------------

void TableScreen::drawZone(const Zone& z, bool hover, int hoverIndex, const LabelPlace& lp) {
    auto& g = app_.gfx;
    const float cw = kCardW * z.scale, ch = kCardH * z.scale;
    for (size_t i = 0; i < lp.lines.size(); ++i)
        g.textCentered(lp.lines[i], lp.cx, lp.y + static_cast<float>(i) * g.lineHeight(Font::Small), kDimText, Font::Small);
    if (z.cards.empty() || z.lay == Lay::Pile) {
        if ((z.showEmpty || z.target) && z.cards.empty()) {
            g.panel(z.x, z.y, cw, ch, Color{0, 0, 0, 40}, Color{200, 230, 200, hover ? Uint8(220) : Uint8(110)});
        }
    }
    const auto rects = cardRects(z);
    const size_t first = z.lay == Lay::Pile && !z.cards.empty() ? z.cards.size() - 1 : 0;
    for (size_t i = first; i < z.cards.size(); ++i) {
        const SceneCard& c = z.cards[i];
        Rect r = rects[i];
        // Cards being dragged are drawn last, under the mouse (drawScene).
        if (dragging_ && c.sel) {
            dragged_.push_back({c, Rect{r.x + app_.in.mx - pressX_, r.y + app_.in.my - pressY_, r.w, r.h}});
            continue;
        }
        if (c.sel) r.y -= kRaise * z.scale;
        const bool hovered = hover && static_cast<int>(i) == hoverIndex && !c.dim;
        drawOneCard(c, r, hovered);
    }
    if (z.lay == Lay::Pile) {
        const int count = z.count >= 0 ? z.count : static_cast<int>(z.cards.size());
        if (count > 1) {
            const std::string t = std::to_string(count);
            const float tw = g.textWidth(t, Font::Small) + 10;
            g.panel(z.x + cw - tw - 2, z.y + ch - 20, tw, 18, Color{0, 0, 0, 170}, Color{200, 200, 200, 120});
            g.text(t, z.x + cw - tw + 3, z.y + ch - 19, kText, Font::Small);
        }
    }
}

void TableScreen::drawOneCard(const SceneCard& c, const Rect& r, bool hovered) {
    auto& g = app_.gfx;
    const bool up = c.up && c.card != kNoCard;
    // A soft shadow under each card, rounded like the card.
    fillRounded(g, r.x + 2, r.y + 3, r.w, r.h, cardRadius(r.w), Color{0, 0, 0, 50});
    drawCard(g, c.card, up, r.x, r.y, r.w, r.h, c.dim);
    if (c.glow) cardRing(g, r.x, r.y, r.w, r.h, 3, kGold);
    else if (c.fresh) cardRing(g, r.x, r.y, r.w, r.h, 2, Color{255, 255, 255, 235});
    else if (c.meld) cardRing(g, r.x, r.y, r.w, r.h, 2, Color{90, 200, 140, 235});
    else if (hovered) cardRing(g, r.x, r.y, r.w, r.h, 2, Color{255, 255, 200, 230});
}

int TableScreen::drawPause(double dt) {
    auto& g = app_.gfx;
    pauseTimer_ += dt;
    const std::string head = asciiText(pauseText_);
    const std::string after = asciiText(pauseAfter_);
    // One size for the whole match, so the box and its buttons stay put from
    // hand to hand; what is inside moves. Games with card rows get a bigger one.
    const bool big = m_->cardSummaries();
    const float bw = big ? 920 : 640, pad = 30, tw = bw - 2 * pad, bx = kScreenW / 2 - bw / 2;
    const float btnH = 38, footer = btnH + 34; // the buttons along the bottom
    float bh = big ? 540 : 480;
    // Text only: one column, centred in the box (a very long one makes it taller).
    if (pauseRows_.empty()) {
        const float colW = std::min(tw, 560.0f);
        const float h = g.textWrapped(head, 0, 0, colW, kText, Font::Normal, false);
        bh = std::max(bh, std::min(kScreenH - 20, h + 48 + footer));
        const float by = (kScreenH - bh) / 2;
        g.panel(bx, by, bw, bh, Color{12, 34, 20, 255}, kGold);
        const float room = bh - footer - 24;
        g.textWrapped(head, kScreenW / 2 - colW / 2, by + 24 + std::max(0.0f, (room - h) / 2), colW, kText, Font::Normal);
        return pauseButtons(by + bh - btnH - 20, btnH);
    }
    // Card rows: name, the scoring cards (lit), a gap, the rest, the hand.
    const float gap = 18, space = 4;
    float nameW = 0, handW = 0;
    size_t most = 0;
    for (const PauseRow& r : pauseRows_) {
        nameW = std::max(nameW, g.textWidth(asciiText(r.name), Font::Normal));
        handW = std::max(handW, g.textWidth(asciiText(r.text), Font::Normal));
        most = std::max(most, r.lit.size() + r.rest.size());
    }
    nameW += 16;
    const float headH = g.textWrapped(head, 0, 0, tw, kGold, Font::Normal, false);
    // The text after the rows: one column, or two (results | chips) when tall.
    std::string left = after, right;
    float afterH = g.textWrapped(after, 0, 0, tw, kText, Font::Normal, false);
    const size_t cut = after.find("\n\n");
    float room = bh - footer - 24 - headH - 14 - 10;
    const float rows = static_cast<float>(pauseRows_.size());
    if (rows * (kCardH * 0.6f + 12) + afterH > room && cut != std::string::npos) {
        left = after.substr(0, cut);
        right = after.substr(cut + 2);
        afterH = std::max(g.textWrapped(left, 0, 0, tw / 2 - 10, kText, Font::Normal, false),
                          g.textWrapped(right, 0, 0, tw / 2 - 10, kText, Font::Normal, false));
    }
    // Smaller cards when the rows still don't fit, or are too wide.
    float scale = std::clamp((room - afterH) / rows / 100 - 0.12f, 0.35f, 0.6f);
    const float wide = (tw - nameW - gap - 12 - handW) / (static_cast<float>(most) * (kCardW + space));
    scale = std::max(0.35f, std::min(scale, wide));
    const float cw = kCardW * scale, ch = kCardH * scale, rowH = ch + 12;
    // A showdown too big even with small cards makes the box taller.
    if (const float over = rows * rowH + 10 + afterH - room; over > 0) {
        bh = std::min(kScreenH - 10, bh + over);
        room += over;
    }
    const float by = (kScreenH - bh) / 2;
    g.panel(bx, by, bw, bh, Color{12, 34, 20, 255}, kGold);
    g.textWrapped(head, bx + pad, by + 20, tw, kGold, Font::Normal);
    // The rows and the text below them, centred in the space left.
    const float block = rows * rowH + 10 + afterH;
    float y = by + 20 + headH + 14 + std::max(0.0f, (room - block) / 2);
    const float lh = g.lineHeight(Font::Normal);
    const float rowsW = nameW + static_cast<float>(most) * (cw + space) + gap + 12 + handW;
    const float rx = bx + pad + std::max(0.0f, (tw - rowsW) / 2);
    for (const PauseRow& r : pauseRows_) {
        if (r.win) g.panel(rx - 10, y - 4, rowsW + 20, rowH - 4, Color{70, 52, 10, 220}, kGold);
        const Color tc = r.win ? kGold : kText;
        const float ty = y + (ch - lh) / 2;
        g.text(asciiText(r.name), rx, ty, tc, Font::Normal);
        float x = rx + nameW;
        for (Card c : r.lit) {
            fillRounded(g, x + 1, y + 2, cw, ch, cardRadius(cw), Color{0, 0, 0, 50});
            drawCard(g, c, true, x, y, cw, ch);
            cardRing(g, x, y, cw, ch, 2, kGold);
            x += cw + space;
        }
        x += gap;
        for (Card c : r.rest) {
            fillRounded(g, x + 1, y + 2, cw, ch, cardRadius(cw), Color{0, 0, 0, 50});
            drawCard(g, c, true, x, y, cw, ch);
            x += cw + space;
        }
        // The row's text up to the box's edge (names shortened first).
        const float textX = rx + nameW + static_cast<float>(most) * (cw + space) + gap + 12;
        Font rf = Font::Normal;
        g.text(fitNames(asciiText(r.text), bx + bw - pad / 2 - textX, rf, true), textX, ty, tc, rf);
        y += rowH;
    }
    y += 10;
    if (right.empty()) {
        g.textWrapped(left, bx + pad, y, tw, kText, Font::Normal);
    } else {
        g.textWrapped(left, bx + pad, y, tw / 2 - 10, kText, Font::Normal);
        g.textWrapped(right, bx + pad + tw / 2 + 10, y, tw / 2 - 10, kText, Font::Normal);
    }
    return pauseButtons(by + bh - btnH - 20, btnH);
}

int TableScreen::pauseButtons(float y, float h) {
    auto& g = app_.gfx;
    auto& in = app_.in;
    // Continue always in the middle; Look at table to its left (3: the box
    // is put aside); Skip to its right once only computers play on.
    if (g.button(in, kScreenW / 2 - 80, y, 160, h, "Continue") || in.enter || summaryClosesItself()) return 1;
    if (g.button(in, kScreenW / 2 - 300, y, 200, h, "Look at table")) return 3;
    if (onlyComputersLeft() && g.button(in, kScreenW / 2 + 100, y, 200, h, "Skip to the end")) return 2;
    return 0;
}

bool TableScreen::onlyComputersLeft() const {
    if (tutorial_ || m_->over() || humanSeats() == 0) return false;
    for (int s = 0; s < m_->seats(); ++s)
        if (!m_->setup().seats[static_cast<size_t>(s)].ai && !m_->seatOut(s)) return false;
    return true;
}

// ---- What grows with the players' names ------------------------------------
// A long name makes a name plate, the sidebar and some labels wider. Each
// gets the room up to its neighbours; where a line still doesn't fit, the
// names in it are shortened first ("WWWWW...'s bid"), so the numbers stay.

std::string TableScreen::fitNames(const std::string& s, float maxW, Font& f, bool smaller, bool cut) const {
    auto& g = app_.gfx;
    if (g.textWidth(s, f) <= maxW) return s;
    if (smaller && f != Font::Small) {
        f = Font::Small;
        if (g.textWidth(s, f) <= maxW) return s;
    }
    std::vector<std::string> names;
    size_t longest = 0;
    for (int i = 0; i < m_->seats(); ++i) {
        const std::string& n = m_->seatName(i);
        if (n.size() > 4 && s.find(n) != std::string::npos &&
            std::find(names.begin(), names.end(), n) == names.end()) {
            names.push_back(n);
            longest = std::max(longest, n.size());
        }
    }
    // Longest first, so a name inside another ("Ann" in "Anna") isn't cut twice.
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    std::string t = s;
    for (size_t keep = longest; keep-- > 3 && !names.empty();) {
        t = s;
        for (const std::string& n : names) {
            if (n.size() <= keep) continue;
            const std::string shortN = n.substr(0, keep) + "...";
            for (size_t at = 0; (at = t.find(n, at)) != std::string::npos; at += shortN.size()) t.replace(at, n.size(), shortN);
        }
        if (g.textWidth(t, f) <= maxW) {
            CT_AUDIT_SHORTENED("names shortened", s);
            return t;
        }
    }
    if (!cut) return t; // the names as short as they go
    return g.fit(s, maxW, f);
}

void TableScreen::layoutTable(const Scene& sc) {
    auto& g = app_.gfx;
    const bool solo = findGame(m_->setup().game)->solo;
    auto overlapsY = [](const Rect& r, float top, float bottom) { return r.y < bottom && r.y + r.h > top; };

    // The sidebar: top left (solitaire: top right, when shown), as wide as
    // its lines up to the first cards to its right.
    const Rect lastSidebar = sidebarBox_;
    sidebarBox_ = {0, 0, 0, 0};
    sidebarLines_.clear();
    if (!sc.sidebar.empty() && !(solo && !showInfo_)) {
        const float lh = g.lineHeight(Font::Small) + 2, y = 38;
        // The lines in a width: one with names has them shortened first; one
        // still too wide goes on more lines (indented), cut only if a single
        // word is wider than the box.
        auto wrap = [&](float w) {
            std::vector<std::string> out;
            const float inner = w - 20;
            for (const std::string& raw : sc.sidebar) {
                Font f = Font::Small;
                const std::string s = fitNames(asciiText(raw), inner, f, false, false);
                if (g.textWidth(s, f) <= inner) {
                    out.push_back(s);
                    continue;
                }
                CT_AUDIT_SHORTENED("sidebar line wrapped", asciiText(raw));
                std::istringstream ws(s);
                std::string word, line;
                while (ws >> word) {
                    const std::string trial = line.empty() ? word : line + " " + word;
                    if (!line.empty() && g.textWidth(trial, f) > inner) {
                        out.push_back(line);
                        line = "  " + word;
                    } else {
                        line = trial;
                    }
                }
                if (!line.empty()) out.push_back(line);
            }
            for (std::string& l : out) {
                Font f = Font::Small;
                l = g.fit(l, inner, f);
            }
            return out;
        };
        float natural = 0;
        for (const std::string& s : sc.sidebar) natural = std::max(natural, g.textWidth(asciiText(s), Font::Small));
        float w = std::max(200.0f, natural + 20);
        if (solo) {
            // Wherever it covers no cards: top right, else a lower corner.
            w = std::min(w, 440.0f);
            sidebarLines_ = wrap(w);
            const float h = lh * static_cast<float>(sidebarLines_.size()) + 14;
            std::vector<std::pair<float, float>> places;
            if (lastSidebar.w > 0) places.push_back({kScreenW - w - 8, lastSidebar.y});
            places.insert(places.end(), {{kScreenW - w - 8, y}, {kScreenW - w - 8, kScreenH - h - 8}, {8, kScreenH - h - 8}});
            sidebarBox_ = freeSpot(sc, w, h, places, false, Rect{0, 0, 0, 0});
        } else {
            // Up to the first cards, label, scoring track or name plate (at
            // its narrowest) to its right; taller when lines wrap, so twice.
            auto boundFor = [&](float h) {
                float bound = kScreenW;
                auto block = [&](const Rect& r) {
                    if (r.w > 0 && overlapsY(r, y, y + h) && r.x > 108) bound = std::min(bound, r.x - 6);
                };
                for (const Zone& z : sc.zones)
                    if (!z.cards.empty() || z.showEmpty || z.target) {
                        const Rect zr = zoneRect(z);
                        block(zr);
                        if (!z.label.empty()) block(Rect{zr.x, z.y - 20, zr.w, g.lineHeight(Font::Small)});
                    }
                for (const Track& t : sc.tracks) {
                    const float lw = std::min(kTrackLabelW, g.textWidth(asciiText(t.label), Font::Small));
                    block(Rect{t.x - lw - 10, t.y - 3, lw + 10 + t.w, 24});
                }
                for (const SeatTag& t : sc.tags) {
                    const float th = t.line2.empty() ? 26.0f : 42.0f;
                    block(Rect{t.x - 75, t.y - th / 2, 150, th});
                }
                return std::max(150.0f, bound - 8);
            };
            for (int pass = 0; pass < 2; ++pass) {
                const float h = lh * static_cast<float>(std::max(sc.sidebar.size(), sidebarLines_.size())) + 14;
                w = std::min(w, boundFor(h));
                sidebarLines_ = wrap(w);
            }
            sidebarBox_ = {8, y, w, lh * static_cast<float>(sidebarLines_.size()) + 14};
        }
    }

    // The name plates: each between its neighbours on its row (split half
    // way), the sidebar and the log, moved in from an edge before cut.
    tagBoxes_.clear();
    // What a plate keeps clear of beside it: the sidebar, the log, cards.
    std::vector<Rect> keepClear{sidebarBox_};
    if (!solo) keepClear.push_back(Rect{kLogX, 440, 178, 272});
    for (const Zone& z : sc.zones)
        if (!z.cards.empty() || z.showEmpty || z.target) keepClear.push_back(zoneRect(z));
    for (const SeatTag& t : sc.tags) {
        TagBox tb;
        const std::string name = m_->seatName(t.seat), l2 = asciiText(t.line2);
        const float h = l2.empty() ? 26.0f : 42.0f, top = t.y - h / 2, bottom = top + h;
        const float natural =
            std::max({150.0f, g.textWidth(name, Font::Normal) + 24, g.textWidth(l2, Font::Small) + 20});
        float left = 4, right = kScreenW - 4;
        for (const SeatTag& o : sc.tags) {
            if (&o == &t || o.x == t.x) continue;
            const float oh = o.line2.empty() ? 26.0f : 42.0f;
            if (o.y - oh / 2 >= bottom || o.y + oh / 2 <= top) continue;
            if (o.x < t.x) left = std::max(left, (o.x + t.x) / 2 + 3);
            else right = std::min(right, (o.x + t.x) / 2 - 3);
        }
        for (const Rect& r : keepClear) {
            if (r.w <= 0 || !overlapsY(r, top, bottom)) continue;
            if (r.x + r.w <= t.x) left = std::max(left, r.x + r.w + 6);
            else if (r.x >= t.x) right = std::min(right, r.x - 6);
        }
        const float w = std::min(natural, std::max(60.0f, right - left));
        const float cx = std::clamp(t.x, left + w / 2, std::max(left + w / 2, right - w / 2));
        tb.nameFont = Font::Normal;
        tb.name = fitNames(name, w - 16, tb.nameFont, true);
        // The second line, on two lines when that keeps all of it (a plate
        // with less room than its line), else shortened.
        Font f2 = Font::Small;
        float ph = h;
        if (g.textWidth(l2, f2) <= w - 14) {
            tb.l2 = l2;
        } else {
            auto trim = [](std::string s) {
                while (!s.empty() && s.front() == ' ') s.erase(0, 1);
                while (!s.empty() && s.back() == ' ') s.pop_back();
                return s;
            };
            float best = 1e9f;
            std::string a, b;
            for (size_t p = l2.find(' '); p != std::string::npos; p = l2.find(' ', p + 1)) {
                const std::string x = trim(l2.substr(0, p)), y = trim(l2.substr(p + 1));
                const float mw = std::max(g.textWidth(x, f2), g.textWidth(y, f2));
                if (!x.empty() && !y.empty() && mw < best) {
                    best = mw;
                    a = x;
                    b = y;
                }
            }
            if (best <= w - 14) {
                tb.l2 = a;
                tb.l3 = b;
                ph = h + g.lineHeight(Font::Small) - 2;
            } else {
                tb.l2 = fitNames(l2, w - 14, f2, false);
            }
        }
        tb.r = {cx - w / 2, std::max(36.0f, t.y - ph / 2), w, ph};
        tagBoxes_.push_back(tb);
    }
}

void TableScreen::drawTags(const Scene& sc) {
    auto& g = app_.gfx;
    for (size_t i = 0; i < sc.tags.size() && i < tagBoxes_.size(); ++i) {
        const SeatTag& t = sc.tags[i];
        const TagBox& b = tagBoxes_[i];
        const float cx = b.r.x + b.r.w / 2;
        g.panel(b.r.x, b.r.y, b.r.w, b.r.h, t.active ? Color{70, 52, 10, 220} : kPanel, t.active ? kGold : kPanelEdge);
        const float nh = g.lineHeight(b.nameFont);
        g.textCentered(b.name, cx, b.r.y + 4 + (g.lineHeight(Font::Normal) - nh) / 2, t.active ? kGold : kText, b.nameFont);
        if (!b.l2.empty()) g.textCentered(b.l2, cx, b.r.y + 23, kDimText, Font::Small);
        if (!b.l3.empty()) g.textCentered(b.l3, cx, b.r.y + 21 + g.lineHeight(Font::Small), kDimText, Font::Small);
    }
}

void TableScreen::drawSidebar(const Scene&) {
    if (sidebarBox_.w <= 0) return;
    auto& g = app_.gfx;
    const bool solo = findGame(m_->setup().game)->solo;
    if (solo) CT_AUDIT_LAYER(1); // solitaire's Info: opened over the cards on purpose
    const float lh = g.lineHeight(Font::Small) + 2;
    const Rect& r = sidebarBox_;
    g.panel(r.x, r.y, r.w, r.h, solo ? Color{10, 30, 18, 240} : kPanel, kPanelEdge);
    float ty = r.y + 7;
    for (const std::string& s : sidebarLines_) {
        g.text(s, r.x + 10, ty, kText, Font::Small);
        ty += lh;
    }
    CT_AUDIT_LAYER(0);
}

void TableScreen::drawLog() {
    if (findGame(m_->setup().game)->solo) return;
    auto& g = app_.gfx;
    const float x = kLogX, y = 440, w = 178, h = 272;
    g.panel(x, y, w, h, kPanel, kPanelEdge);
    // The newest lines this seat may see, wrapped, newest at the bottom.
    std::vector<std::string> lines;
    // While the end-of-hand box is up: the log as the hand ended.
    const auto& log = showPause_ && pauseTable_ ? pauseTable_->log() : m_->log();
    for (auto it = log.rbegin(); it != log.rend() && lines.size() < 40; ++it)
        if (it->seat < 0 || it->seat == viewer_) lines.push_back(asciiText(it->text));
    float bottom = y + h - 6;
    for (const std::string& l : lines) {
        const float lh = g.textWrapped(l, 0, 0, w - 14, kText, Font::Small, false);
        if (bottom - lh < y + 4) break;
        bottom -= lh;
        g.textWrapped(l, x + 7, bottom, w - 14, kText, Font::Small, true);
    }
}

// The header: the top strip with the game's name on the left. Returns the
// x where the next thing in the strip may start.
float TableScreen::drawTopStrip() {
    auto& g = app_.gfx;
    g.fillRect(0, 0, kScreenW, 32, Color{0, 0, 0, 150});
    g.fillRect(0, 32, kScreenW, 1, Color{236, 196, 90, 110});
    const GameInfo* info = findGame(m_->setup().game);
    const std::string name = info ? info->name : m_->setup().game;
    float x = 10;
    g.text(name, x, 6, kGold, Font::Normal);
    x += g.textWidth(name, Font::Normal);
    if (tutorial_) {
        g.text("  Tutorial", x, 8, kDimText, Font::Small);
        x += g.textWidth("  Tutorial", Font::Small);
    }
    return x + 16;
}

// The prompt: centred on the screen when it fits between the header's left
// and right parts, else centred in the gap, smaller, cut short if it must be.
void TableScreen::drawPrompt(const std::string& prompt, float left, float right) {
    auto& g = app_.gfx;
    std::string t = asciiText(prompt);
    const float room = right - left - 16;
    Font f = Font::Normal;
    if (g.textWidth(t, f) > room) f = Font::Small;
    if (g.textWidth(t, f) > room) {
        while (!t.empty() && g.textWidth(t + "...", f) > room) t.pop_back();
        t += "...";
    }
    const float w = g.textWidth(t, f);
    float cx = kScreenW / 2.0f;
    if (cx - w / 2 < left + 8 || cx + w / 2 > right - 8) cx = (left + right) / 2;
    g.textCentered(t, cx, f == Font::Normal ? 6 : 8, kText, f);
}

TableScreen::Hit TableScreen::hitTest(const Scene& sc) const { return hitTest(sc, app_.in.mx, app_.in.my); }

// True when the picked-up cards may be dropped there: the game takes it as a
// move of them. A place that acts on its own when clicked (the stock turns
// cards) is no drop.
bool TableScreen::dropAllowed(const Hit& h) const {
    if (!h.any) return false;
    std::vector<Pick> none;
    if (m_->pick(viewer_, none, h.pick).act) return false;
    std::vector<Pick> trial = sel_;
    return m_->pick(viewer_, trial, h.pick).act;
}

// Where dragged cards would land: under the mouse, or failing that under the
// middle, left or right of the top dragged card (a near miss still lands).
// Never the pile they came from.
TableScreen::Hit TableScreen::dropHit(const Scene& sc) const {
    Hit h = hitTest(sc);
    if (!dragged_.empty()) {
        const Rect& top = dragged_.front().second;
        const float my = top.y + top.h / 2;
        for (float mx : {top.x + top.w / 2, top.x + 8, top.x + top.w - 8}) {
            if (h.any && h.pick.zone != dragZone_) break;
            h = hitTest(sc, mx, my);
        }
    }
    if (h.any && h.pick.zone == dragZone_) h = Hit{};
    return h;
}

TableScreen::Hit TableScreen::hitTest(const Scene& sc, float mx, float my) const {
    Hit h;
    for (auto zi = sc.zones.rbegin(); zi != sc.zones.rend(); ++zi) {
        const Zone& z = *zi;
        const auto rects = cardRects(z);
        const int n = static_cast<int>(z.cards.size());
        const int lowest = z.lay == Lay::Pile ? std::max(0, n - 1) : 0;
        for (int i = n - 1; i >= lowest; --i) {
            Rect r = rects[static_cast<size_t>(i)];
            if (z.cards[static_cast<size_t>(i)].sel) r.y -= kRaise * z.scale;
            if (r.contains(mx, my)) {
                h.any = true;
                h.pick = {Pick::CardPick, z.id, i, -1};
                return h;
            }
        }
        if ((z.target || z.cards.empty()) && zoneRect(z).contains(mx, my)) {
            h.any = true;
            h.pick = {Pick::ZonePick, z.id, -1, -1};
            return h;
        }
    }
    return h;
}

void TableScreen::drawScene(const Scene& sc) {
    Hit hover = hitTest(sc);
    if (dragging_) {
        // While dragging, only a pile the cards may really go to lights up
        // (its top card, where they would land).
        hover = dropHit(sc);
        if (!dropAllowed(hover)) {
            hover = Hit{};
        } else if (hover.pick.kind == Pick::CardPick) {
            for (const Zone& z : sc.zones)
                if (z.id == hover.pick.zone) hover.pick.index = static_cast<int>(z.cards.size()) - 1;
        }
    }
    dragged_.clear();
    layoutTable(sc);
    // The room each zone's label has: up to the nearest cards, name plate or
    // sidebar beside it on its line, half way to the next label, and the
    // screen's edges.
    const float lh = app_.gfx.lineHeight(Font::Small);
    for (const Zone& z : sc.zones) {
        const Rect zr = zoneRect(z);
        const float cx = zr.x + zr.w / 2, top = z.y - 20, bottom = top + lh;
        float left = 4, right = kScreenW - 4;
        auto block = [&](const Rect& r) {
            if (r.w <= 0 || r.y >= bottom || r.y + r.h <= top) return;
            if (r.x + r.w <= cx) left = std::max(left, r.x + r.w + 6);
            else if (r.x >= cx) right = std::min(right, r.x - 6);
        };
        for (const Zone& o : sc.zones) {
            if (&o == &z) continue;
            Rect r = zoneRect(o);
            // A raised (picked) card stands above its zone.
            if (std::any_of(o.cards.begin(), o.cards.end(), [](const SceneCard& c) { return c.sel; })) {
                r.y -= kRaise * o.scale;
                r.h += kRaise * o.scale;
            }
            if (!o.cards.empty() || o.showEmpty || o.target) block(r); // cards, or an empty place's outline
            if (!o.label.empty() && o.y - 20 < bottom && o.y - 20 + lh > top) {
                const float ox = r.x + r.w / 2;
                if (ox < cx) left = std::max(left, (ox + cx) / 2 + 4);
                else if (ox > cx) right = std::min(right, (ox + cx) / 2 - 4);
            }
        }
        // A label right under a plate or the sidebar can't be seen: none.
        bool covered = false;
        for (const TagBox& t : tagBoxes_) {
            covered = covered || (t.r.y < bottom && t.r.y + t.r.h > top && t.r.x <= cx && cx <= t.r.x + t.r.w);
            block(t.r);
        }
        const Rect& sb = sidebarBox_;
        covered = covered || (sb.w > 0 && sb.y < bottom && sb.y + sb.h > top && sb.x <= cx && cx <= sb.x + sb.w);
        block(sidebarBox_);
        if (covered) left = right = cx;
        drawZone(z, hover.any && hover.pick.zone == z.id, hover.pick.kind == Pick::CardPick ? hover.pick.index : -1,
                 placeLabel(sc, z, left, right));
    }
    for (const auto& [c, r] : dragged_) drawOneCard(c, r, false);
    drawTracks(sc);
    drawTags(sc);
}

// A zone's label in its room (left to right on its line): centred over the
// zone, moved along (still over it); too wide, on two lines when the space
// above is free, else shortened; none when there is no room.
TableScreen::LabelPlace TableScreen::placeLabel(const Scene& sc, const Zone& z, float left, float right) const {
    auto& g = app_.gfx;
    LabelPlace lp;
    if (z.label.empty()) return lp;
    const std::string label = asciiText(z.label);
    const Rect zr = zoneRect(z);
    // The widest it can be with its centre over the zone and inside the room.
    const float best0 = std::clamp((left + right) / 2, zr.x, zr.x + zr.w);
    const float lh = g.lineHeight(Font::Small), room = 2 * std::min(best0 - left, right - best0);
    // Above a raised (picked) card of its own, too.
    const bool raised = std::any_of(z.cards.begin(), z.cards.end(), [](const SceneCard& c) { return c.sel; });
    lp.y = z.y - 20 - (raised ? kRaise * z.scale : 0);
    if (room <= 20) {
        CT_AUDIT_SHORTENED("label left out", label);
        return lp;
    }
    Font f = Font::Small;
    std::string one = fitNames(label, room, f, false, false);
    if (g.textWidth(one, f) <= room) {
        lp.lines = {one};
    } else {
        // Two lines, split where the longer is shortest.
        float best = 1e9f;
        std::string a, b;
        for (size_t p = label.find(' '); p != std::string::npos; p = label.find(' ', p + 1)) {
            const float mw = std::max(g.textWidth(label.substr(0, p), f), g.textWidth(label.substr(p + 1), f));
            if (mw < best) {
                best = mw;
                a = label.substr(0, p);
                b = label.substr(p + 1);
            }
        }
        const Rect above{zr.x + zr.w / 2 - best / 2, lp.y - lh, best, lh};
        auto hits = [&](const Rect& r) {
            return r.w > 0 && r.x < above.x + above.w && above.x < r.x + r.w && r.y < above.y + above.h &&
                   above.y < r.y + r.h;
        };
        bool free = best <= room && above.y >= 36;
        for (const Zone& o : sc.zones) {
            if (!free) break;
            if (&o == &z) continue;
            const Rect r = zoneRect(o);
            free = !((!o.cards.empty() || o.showEmpty || o.target) && hits(r)) &&
                   !(!o.label.empty() && hits(Rect{r.x, o.y - 20 - lh, r.w, 2 * lh}));
        }
        for (const TagBox& t : tagBoxes_) free = free && !hits(t.r);
        free = free && !hits(sidebarBox_);
        if (free) {
            lp.lines = {a, b};
            lp.y -= lh;
            CT_AUDIT_SHORTENED("label on two lines", label);
        } else {
            lp.lines = {fitNames(label, room, f, false)};
        }
    }
    float w = 0;
    for (const std::string& l : lp.lines) w = std::max(w, g.textWidth(l, Font::Small));
    lp.cx = std::clamp(zr.x + zr.w / 2, left + w / 2, std::max(left + w / 2, right - w / 2));
    lp.cx = std::clamp(lp.cx, zr.x, zr.x + zr.w);
    if (lp.cx - w / 2 < left - 1 || lp.cx + w / 2 > right + 1) {
        CT_AUDIT_SHORTENED("label left out", label);
        lp.lines.clear();
    }
    return lp;
}

float TableScreen::coverCost(const Scene& sc, const Rect& r, bool withSidebar) const {
    if (r.x < 0 || r.y < 34 || r.x + r.w > kScreenW || r.y + r.h > kScreenH) return 1e12f;
    auto area = [&](const Rect& b) {
        if (b.w <= 0 || b.h <= 0) return 0.0f;
        const float w = std::min(r.x + r.w, b.x + b.w) - std::max(r.x, b.x);
        const float h = std::min(r.y + r.h, b.y + b.h) - std::max(r.y, b.y);
        return w > 0 && h > 0 ? w * h : 0.0f;
    };
    float c = 0;
    for (const Zone& z : sc.zones) {
        if (z.cards.empty() && !z.showEmpty && !z.target) continue;
        Rect zr = zoneRect(z);
        if (!z.label.empty()) {
            zr.y -= 20;
            zr.h += 20;
        }
        c += area(zr);
    }
    for (size_t i = 0; i < tagBoxes_.size(); ++i)
        c += area(tagBoxes_[i].r) * (i < sc.tags.size() && sc.tags[i].active ? 8.0f : 2.0f);
    if (withSidebar) c += 50 * area(sidebarBox_); // its text: only when nothing else will do
    c += 2 * area(buttonsBox_);
    const GameInfo* gi = findGame(m_->setup().game);
    if (!(gi && gi->solo)) c += area(Rect{kLogX, 440, 178, 272});
    return c;
}

Rect TableScreen::freeSpot(const Scene& sc, float w, float h, const std::vector<std::pair<float, float>>& places,
                           bool withSidebar, const Rect& mustSee) const {
    Rect best{places.front().first, places.front().second, w, h};
    float bestCost = -1;
    for (const auto& [px, py] : places) {
        const Rect r{px, py, w, h};
        float c = coverCost(sc, r, withSidebar);
        if (overlapsRect(r, mustSee, 8)) c += 1e9f;
        if (bestCost < 0 || c < bestCost) {
            best = r;
            bestCost = c;
        }
    }
    return best;
}

// Scoring tracks (the Cribbage board): a wooden strip, a tick every few
// holes, a peg for the score and one for the score before it.
void TableScreen::drawTracks(const Scene& sc) {
    auto& g = app_.gfx;
    for (const Track& t : sc.tracks) {
        if (t.max <= 0 || t.w <= 0) continue;
        const float h = 18;
        if (!t.label.empty()) {
            Font f = Font::Small;
            const std::string l = fitNames(asciiText(t.label), kTrackLabelW, f, false);
            g.text(l, t.x - g.textWidth(l, f) - 10, t.y + 1, t.active ? kGold : kText, f);
        }
        g.panel(t.x - 4, t.y - 3, t.w + 8, h + 6, Color{96, 62, 30, 235}, t.active ? kGold : Color{60, 38, 18});
        const float step = t.w / static_cast<float>(t.max);
        for (int i = 1; i <= t.max; ++i) {
            const float hx = t.x + step * (static_cast<float>(i) - 0.5f);
            const bool mark = t.marks > 0 && i % t.marks == 0;
            if (step >= 4) g.fillRect(hx - 1, t.y + h / 2 - 1, 2, 2, Color{40, 24, 10, 200});
            if (mark) g.fillRect(hx + step / 2 - 0.5f, t.y + 2, 1, h - 4, Color{240, 210, 150, 110});
        }
        auto peg = [&](int v, Color c) {
            const float px = v <= 0 ? t.x - 2 : t.x + step * (static_cast<float>(std::min(v, t.max)) - 0.5f);
            g.fillRect(px - 4, t.y + h / 2 - 6, 8, 12, Color{20, 12, 6});
            g.fillRect(px - 3, t.y + h / 2 - 5, 6, 10, c);
        };
        if (t.behind >= 0) peg(t.behind, Color{150, 150, 160});
        peg(t.value, t.active ? kGold : Color{230, 230, 240});
        const std::string v = std::to_string(t.value);
        g.text(v, t.x + t.w + 12, t.y + 1, kText, Font::Small);
    }
}

bool TableScreen::frame(double dt) {
    auto& g = app_.gfx;
    auto& in = app_.in;
    const GameInfo* info = findGame(m_->setup().game);
    const bool solo = info && info->solo;
    g.image("table", 0, 0, kScreenW, kScreenH);
    // The table is drawn before this frame's moves: a box a move opens
    // waits a frame, so it never shows over the table before that move.
    const size_t drawnAt = m_->history().size();

    const bool myTurn = [&] {
        const auto w = m_->waitingOn();
        return viewer_ >= 0 && std::find(w.begin(), w.end(), viewer_) != w.end() &&
               !m_->setup().seats[static_cast<size_t>(viewer_)].ai;
    }();
    const int shownSeat = coverFor_ >= 0 ? -1 : viewer_;
    // Behind the end-of-hand box: the hand that has just ended.
    const bool frozen = showPause_ && pauseTable_;
    Scene sc = frozen ? pauseTable_->scene(shownSeat, {}) : m_->scene(shownSeat, myTurn ? sel_ : std::vector<Pick>{});
    if (frozen) { // nobody's turn: the hand is over
        sc.prompt.clear();
        sc.buttons.clear();
        for (SeatTag& t : sc.tags) t.active = false;
    }
    drawScene(sc);
    drawSidebar(sc);
    drawLog();
    stripLeft_ = drawTopStrip();

    const bool overlay =
        showPause_ || coverFor_ >= 0 || showRules_ || showMenu_ || (m_->over() && !resultShown_);
    bool consumed = false;
    // The tutorial box holds up play while it explains (tour, last moves).
    const bool tutorialHolds = tutorial_ && !tutorialHidden_ &&
                               (tourStep_ < tour_.size() || !narration_.empty());

    // Top-right: Menu, Rules, Undo (solo), Info (solo).
    float bx = kScreenW - 8;
    auto topButton = [&](const std::string& label, bool enabled = true) {
        const float w = g.textWidth(label, Font::Small) + 22;
        bx -= w + 6;
        const bool hit = g.button(overlay ? tabletop::Input{} : in, bx, 4, w, 24, label, enabled, false, Font::Small);
        consumed = consumed || hit;
        return hit;
    };
    if (topButton("Menu")) {
        if (m_->over() && resultShown_) return false;
        showMenu_ = true;
    }
    if (topButton("Rules")) showRules_ = true;
    if (!skipping_ && !showPause_ && onlyComputersLeft() && (topButton("Skip to the end") || auditAuto)) skipping_ = true;
    if (solo) {
        if (topButton("Undo", !m_->history().empty())) undo();
        if (topButton(showInfo_ ? "Hide info" : "Info")) showInfo_ = !showInfo_;
    }

    // The game's own buttons: a row above the hand, or (solo) the top strip's left.
    // They stay between the left edge and the log (or, solo, the top
    // buttons): a smaller font when they don't fit, then narrower buttons
    // with their labels cut short.
    const float rowLeft = solo ? stripLeft_ : 8, rowRight = solo ? bx - 6 : kLogX - 8;
    Font bf = solo ? Font::Small : Font::Normal;
    float pad = 40;
    auto rowWidth = [&] {
        float w = 0;
        for (const Button& b : sc.buttons) w += g.textWidth(asciiText(b.label), bf) + pad + 10;
        return w - 10;
    };
    float rowW = rowWidth();
    if (rowW > rowRight - rowLeft && bf == Font::Normal) {
        bf = Font::Small;
        pad = 24;
        rowW = rowWidth();
    }
    const float squeeze = rowW > rowRight - rowLeft && !sc.buttons.empty()
                              ? (rowRight - rowLeft + 10) / static_cast<float>(sc.buttons.size()) - 10
                              : 0;
    if (squeeze > 0) rowW = rowRight - rowLeft;
    float x = solo ? rowLeft : std::clamp((kScreenW - rowW) / 2, rowLeft, std::max(rowLeft, rowRight - rowW));
    const float y = solo ? 4 : kButtonsY, bh = solo ? 24 : 34;
    buttonsBox_ = sc.buttons.empty() ? Rect{0, 0, 0, 0} : Rect{x, y, rowW, bh};
    for (const Button& b : sc.buttons) {
        std::string label = asciiText(b.label);
        const float w = squeeze > 0 ? std::min(squeeze, g.textWidth(label, bf) + pad) : g.textWidth(label, bf) + pad;
        Font lf = bf;
        if (squeeze > 0) {
            label = fitNames(label, w - 12, lf, false); // "Ask Annabel..." rather than "Ask An..."
            CT_AUDIT_SHORTENED("buttons narrowed", asciiText(b.label));
        }
        if (g.button(overlay || !myTurn || tutorialHolds ? tabletop::Input{} : in, x, y, w, bh, label,
                     b.enabled && myTurn, false, bf)) {
            consumed = true;
            const PickResult r = m_->pick(viewer_, sel_, {Pick::ButtonPick, -1, -1, b.id});
            if (r.act) applyAction(r.action);
        }
        x += w + 10;
    }
    if (solo) stripLeft_ = x + 6;
    stripRight_ = bx;

    if (tutorial_ && showPause_) {
        tutorialBox_ = {0, 0, 0, 0}; // the end-of-hand box (or the table behind it) first; the help after
    } else if (tutorial_ && !m_->over()) {
        const size_t before = m_->history().size();
        CT_AUDIT_LAYER(1);
        drawTutorial(sc, myTurn, overlay);
        CT_AUDIT_LAYER(0);
        consumed = consumed || m_->history().size() != before ||
                   (tutorialBox_.w > 0 && tutorialBox_.contains(in.mx, in.my));
    }

    drawPrompt(sc.prompt, stripLeft_, stripRight_);

    // Clicks on the table. In solitaire a press can also pick cards up and
    // drag them: let go over where they go (a plain click still works).
    const bool canDrag = info && info->family == "Solitaire";
    if (!overlay && !consumed && !tutorialHolds && in.click && myTurn) {
        const Hit h = hitTest(sc);
        if (h.any) {
            const bool had = !sel_.empty();
            const PickResult r = m_->pick(viewer_, sel_, h.pick);
            app_.play(kSfxClick);
            if (r.act) applyAction(r.action);
            // A fresh pick-up can become a drag.
            dragArmed_ = canDrag && !r.act && !had && !sel_.empty() && h.pick.kind == Pick::CardPick;
            dragZone_ = h.pick.zone;
            pressX_ = in.mx;
            pressY_ = in.my;
        } else {
            sel_.clear();
        }
    }
    if (dragArmed_) {
        if (overlay || !myTurn || sel_.empty()) {
            dragArmed_ = dragging_ = false;
        } else if (!dragging_ && in.down && std::abs(in.mx - pressX_) + std::abs(in.my - pressY_) >= kDragStart) {
            dragging_ = true;
        } else if (!in.down) {
            // Let go: a drag drops the cards; a click without moving leaves
            // them picked up for a second click, as before.
            if (dragging_) {
                const Hit h = dropHit(sc);
                if (dropAllowed(h)) {
                    const PickResult r = m_->pick(viewer_, sel_, h.pick);
                    if (r.act) {
                        app_.play(kSfxClick);
                        applyAction(r.action);
                    }
                }
                sel_.clear(); // a drop that didn't fit puts the cards back
            }
            dragArmed_ = dragging_ = false;
        }
    }
    if (!overlay && in.rclick) sel_.clear();

    runComputers(dt);

    // ---- Overlays -----------------------------------------------------------
    CT_AUDIT_LAYER(2);
    const tabletop::Input none{};
    if (m_->history().size() != drawnAt && !showMenu_ &&
        (coverFor_ >= 0 || showPause_ || (m_->over() && !resultShown_))) {
        // A box this frame's move opened: from the next frame on, over the
        // table as the move left it.
    } else if (coverFor_ >= 0 && !showPause_) {
        g.fillRect(0, 0, kScreenW, kScreenH, Color{0, 20, 8, 235});
        const std::string name = m_->seatName(coverFor_);
        g.textCentered("Pass the screen to " + name, kScreenW / 2, 280, kGold, Font::Big);
        g.textCentered("Everyone else, look away: " + name + "'s cards are about to be shown.", kScreenW / 2, 330,
                       kText, Font::Normal);
        const std::string show = "I'm " + name + ": show my cards";
        const float sw = std::min(kScreenW - 40, std::max(280.0f, g.textWidth(show, Font::Normal) + 40));
        if (g.button(in, kScreenW / 2 - sw / 2, 390, sw, 44, show) || auditPress()) {
            coverFor_ = -1;
            app_.play(kSfxTurn);
        }
    } else if (showMenu_) {
        g.fillRect(0, 0, kScreenW, kScreenH, Color{0, 0, 0, 140});
        const float w = 340, h = 300, x = (kScreenW - w) / 2, y = 190;
        g.panel(x, y, w, h, Color{12, 34, 20, 255}, kGold);
        g.textCentered(info ? info->name : "Menu", kScreenW / 2, y + 14, kGold, Font::Big);
        if (g.button(in, x + 40, y + 70, w - 80, 40, "Resume") || in.escape) showMenu_ = false;
        if (g.button(in, x + 40, y + 120, w - 80, 40, "Settings")) {
            showMenu_ = false;
            app_.openSettings();
        }
        if (g.button(in, x + 40, y + 170, w - 80, 40, "How to play")) {
            showMenu_ = false;
            showRules_ = true;
        }
        if (g.button(in, x + 40, y + 230, w - 80, 40, m_->over() ? "Leave the table" : "Leave (the game is saved)")) {
            flush();
            return false;
        }
    } else if (showPause_ && peek_) {
        // The box put aside: the finished hand, and a way back.
        const std::string back = "Back to the scores";
        const float bw2 = g.textWidth(back, Font::Small) + 30;
        if (g.button(in, kScreenW / 2 - bw2 / 2, 4, bw2, 24, back, true, true, Font::Small) || in.enter || in.escape ||
            auditPress())
            peek_ = false;
    } else if (showPause_) {
        int closed = drawPause(dt);
        if (!closed && auditPress()) closed = 1;
        if (closed == 3) {
            peek_ = true;
            closed = 0;
        }
        if (closed) {
            showPause_ = false;
            peek_ = false;
            pauseTable_.reset();
            if (closed == 2) skipping_ = true;
            aiWait_ = aiDelay(app_.settings.aiSpeed);
            const int before = viewer_;
            chooseViewer();
            if (humanSeats() > 1 && viewer_ >= 0 && before == viewer_ && coverFor_ < 0 && !m_->over()) coverFor_ = viewer_;
        }
    } else if (m_->over() && !resultShown_) {
        if (!resultSound_) {
            app_.play(kSfxWin);
            resultSound_ = true;
        }
        // The result line decides the box's width; past the screen's it wraps.
        const std::string result = asciiText(m_->resultText());
        const float maxW = kScreenW - 120;
        const float tw = g.textWidth(result, Font::Big);
        // 290 high, from y 200; taller (and higher) for a long result or many
        // players, so every place is listed; wide enough for the places too.
        const auto st = solo ? std::vector<ResultLine>{} : m_->resultLines();
        float linesW = 0;
        for (const ResultLine& l : st)
            linesW = std::max(linesW, g.textWidth("=" + std::to_string(l.place) + ".", Font::Normal) + 12 +
                                          g.textWidth(asciiText(l.who), Font::Normal) + 40 +
                                          g.textWidth(asciiText(l.score), Font::Normal));
        const float bw = std::clamp(std::max(tw + 80, linesW + 80), 560.0f, maxW);
        const float titleH = tw <= bw - 60 ? 60 : g.textWrapped(result, 0, 0, bw - 60, kGold, Font::Big, false) + 38;
        const float rowsH = 24 * static_cast<float>(st.size());
        const float bh = std::max(solo ? 200.0f : 290.0f, 30 + titleH + rowsH + 16 + 40 + 20); // solitaire: just the result
        const float by = std::min(200.0f, (kScreenH - bh) / 2);
        g.panel(kScreenW / 2 - bw / 2, by, bw, bh, Color{12, 34, 20, 255}, kGold);
        float ry = std::max(by + 90, by + 30 + titleH);
        if (tw <= bw - 60) {
            g.textCentered(result, kScreenW / 2, by + 30, kGold, Font::Big);
        } else {
            g.textWrapped(result, kScreenW / 2 - (bw - 60) / 2, by + 22, bw - 60, kGold, Font::Big);
        }
        if (!solo) {
            // Columns: places (right-aligned), who (left-aligned), scores
            // (right-aligned), centred together; who is shortened to fit.
            float numW = 0, nameW = 0, scoreW = 0;
            for (const ResultLine& l : st) {
                numW = std::max(numW, g.textWidth(std::to_string(l.place) + ".", Font::Normal));
                nameW = std::max(nameW, g.textWidth(asciiText(l.who), Font::Normal));
                scoreW = std::max(scoreW, g.textWidth(asciiText(l.score), Font::Normal));
            }
            const float colGap = 12, scoreGap = scoreW > 0 ? 40 : 0;
            nameW = std::min(nameW, bw - 60 - numW - colGap - scoreGap - scoreW);
            const float lx = kScreenW / 2 - (numW + colGap + nameW + scoreGap + scoreW) / 2;
            for (size_t i = 0; i < st.size(); ++i, ry += 24) {
                const ResultLine& l = st[i];
                const std::string num = std::to_string(l.place) + ".";
                const bool shared = (i > 0 && st[i - 1].place == l.place) || (i + 1 < st.size() && st[i + 1].place == l.place);
                const Color c = l.place == 1 ? kGold : kText;
                g.text(shared ? "=" + num : num, lx + numW - g.textWidth(shared ? "=" + num : num, Font::Normal), ry, c,
                       Font::Normal);
                Font f = Font::Normal;
                g.text(fitNames(asciiText(l.who), nameW, f, false), lx + numW + colGap, ry, c, f);
                const std::string sc = asciiText(l.score);
                const float sx = lx + numW + colGap + nameW + scoreGap + scoreW;
                g.text(sc, sx - g.textWidth(sc, Font::Normal), ry, c, Font::Normal);
            }
        }
        const float btnY = by + bh - 60;
        if (g.button(in, kScreenW / 2 - 250, btnY, 160, 40, "Play again")) {
            Setup s = m_->setup();
            s.seed = s.seed * 6364136223846793005ull + 1442695040888963407ull;
            app_.startGame(s);
            return true;
        }
        if (g.button(in, kScreenW / 2 - 80, btnY, 160, 40, "Look at table")) resultShown_ = true;
        if (g.button(in, kScreenW / 2 + 90, btnY, 160, 40, "Menu")) return false;
    } else if (showRules_) {
        if (!rulesPanel(g, in, info ? info->name : "Rules", rulesText_, rulesScroll_)) showRules_ = false;
    } else if (in.escape) {
        showMenu_ = true;
    }
    (void)none;
    flush();
    return !auditFrame();
}

#ifdef CARDTABLE_TEXT_AUDIT
std::string TableScreen::auditPhase() const {
    if (coverFor_ >= 0 && !showPause_) return "pass-the-screen cover";
    if (showMenu_) return "menu";
    if (showPause_) return peek_ ? "end-of-hand box, looking at the table" : "end-of-hand box";
    if (m_->over() && !resultShown_) return "result box";
    if (showRules_) return "How to play";
    return tutorial_ ? "tutorial, playing" : "playing";
}

bool TableScreen::auditPersonTurn() const {
    if (tutorial_ || m_->over() || showPause_ || coverFor_ >= 0 || showMenu_ || showRules_) return false;
    for (int s : m_->waitingOn())
        if (!m_->setup().seats[static_cast<size_t>(s)].ai) return true;
    return false;
}

bool TableScreen::auditPress() {
    if (!auditAuto || ++auditHeld_ < 2) return false;
    auditHeld_ = 0;
    return true;
}

void TableScreen::auditHuman() {
    if (!auditAuto || tutorial_ || m_->over() || showPause_ || coverFor_ >= 0) return;
    for (int s : m_->waitingOn()) {
        if (m_->setup().seats[static_cast<size_t>(s)].ai) continue;
        if (!auditPress()) return;
        auto h = m_->hiddenCopy(s, hideRng_);
        applyAction(h->aiAction(s, 2, aiRng_));
        return;
    }
}

bool TableScreen::auditFrame() {
    if (!auditAuto) return false;
    ++auditFrames_;
    if (showPause_ && !auditPeeked_ && auditHeld_ == 1) {
        peek_ = true; // "Look at table", then back
        auditPeeked_ = true;
    }
    const GameInfo* info = findGame(m_->setup().game);
    if (auditFrames_ == 3 && info && info->solo) showInfo_ = true;
    if (auditFrames_ == 5) showRules_ = true;
    if (auditFrames_ == 7) showRules_ = false;
    if (auditFrames_ > auditCap && !m_->over()) {
        // Enough seen: the rest at once, then the result box.
        for (int i = 0; i < 2000000 && !m_->over(); ++i) {
            const auto w = m_->waitingOn();
            if (w.empty()) break;
            const int s = w.front();
            auto h = m_->hiddenCopy(s, hideRng_);
            const auto before = m_->history().size();
            applyAction(h->aiAction(s, 2, aiRng_));
            if (m_->history().size() == before) break;
        }
        showPause_ = false;
        pauseTable_.reset();
        coverFor_ = -1;
        if (!m_->over()) return true;
    }
    if (m_->over() && !showPause_ && !resultShown_) {
        ++auditEnd_;
        if (auditEnd_ == 3) showMenu_ = true;
        if (auditEnd_ >= 5) return true;
    }
    return auditFrames_ > auditCap + 4000;
}
#endif

} // namespace ct
