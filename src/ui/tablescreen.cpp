#include "ui/tablescreen.hpp"

#include <algorithm>
#include <cstdio>

#include "ui/app.hpp"

namespace ct {

namespace {
const Color kText{250, 246, 232}, kDimText{200, 210, 200}, kGold{236, 196, 90};
const Color kPanel{10, 30, 18, 200}, kPanelEdge{120, 160, 120, 200};
constexpr float kRaise = 14;
constexpr float kButtonsY = 505;

double aiDelay(int speed) {
    static const double d[] = {1.3, 0.75, 0.35, 0.0};
    return d[std::clamp(speed, 0, 3)];
}
} // namespace

TableScreen::TableScreen(App& app, std::unique_ptr<Match> m)
    : app_(app), m_(std::move(m)), aiRng_(m_->setup().seed * 2654435761ull + 17), hideRng_(m_->setup().seed + 5) {
    lastShownPause_ = m_->pauseId(); // a resumed game doesn't repeat an old summary
    rulesText_ = app_.rulesText(m_->setup().game);
    aiWait_ = aiDelay(app_.settings.aiSpeed) + 0.4;
    viewer_ = -1;
    for (int s = 0; s < m_->seats(); ++s)
        if (!m_->setup().seats[static_cast<size_t>(s)].ai && viewer_ < 0) viewer_ = s;
    chooseViewer();
    // With more than one person at this screen, the first one takes it too.
    if (humanSeats() > 1 && viewer_ >= 0) coverFor_ = viewer_;
    app_.play(kSfxShuffle);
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
    if (!m_->apply(a)) return;
    app_.play(kSfxCard);
    app_.writeText(app_.autosavePath(), saveMatch(*m_));
    if (m_->pauseId() != lastShownPause_) {
        lastShownPause_ = m_->pauseId();
        pauseText_ = m_->pauseText();
        showPause_ = true;
    }
    const int before = viewer_;
    chooseViewer();
    const auto w = m_->waitingOn();
    if (std::find(w.begin(), w.end(), viewer_) != w.end() && (before != viewer_ || true) && humanSeats() > 0 &&
        !m_->setup().seats[static_cast<size_t>(std::max(0, viewer_))].ai && coverFor_ < 0 && !showPause_)
        if (a.seat != viewer_) app_.play(kSfxTurn);
    aiWait_ = aiDelay(app_.settings.aiSpeed);
    if (m_->over()) finished();
}

void TableScreen::finished() {
    std::remove(app_.autosavePath().c_str());
}

void TableScreen::undo() {
    // Solo games: replay everything but the last action.
    if (m_->history().empty()) return;
    const auto acts = m_->history();
    auto r = replay(m_->setup(), acts, acts.size() - 1);
    if (!r) return;
    m_ = std::move(r);
    lastShownPause_ = m_->pauseId();
    sel_.clear();
    resultShown_ = false;
    app_.writeText(app_.autosavePath(), saveMatch(*m_));
}

void TableScreen::runComputers(double dt) {
    if (m_->over() || showPause_ || coverFor_ >= 0) return;
    aiWait_ -= dt;
    if (aiWait_ > 0) return;
    for (int s : m_->waitingOn()) {
        const SeatSetup& seat = m_->setup().seats[static_cast<size_t>(s)];
        if (!seat.ai) continue;
        auto h = m_->hiddenCopy(s, hideRng_);
        applyAction(h->aiAction(s, seat.level, aiRng_));
        return; // one at a time, so each can be seen
    }
}

// ---- Drawing --------------------------------------------------------------

void TableScreen::drawZone(const Zone& z, bool hover, int hoverIndex) {
    auto& g = app_.gfx;
    const float cw = kCardW * z.scale, ch = kCardH * z.scale;
    if (!z.label.empty()) {
        const Rect zr = zoneRect(z);
        g.textCentered(asciiText(z.label), zr.x + zr.w / 2, z.y - 20, kDimText, Font::Small);
    }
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
        if (c.sel) r.y -= kRaise * z.scale;
        const bool up = c.up && c.card != kNoCard;
        // A soft shadow under each card.
        g.fillRect(r.x + 2, r.y + 3, r.w, r.h, Color{0, 0, 0, 50});
        drawCard(g, c.card, up, r.x, r.y, r.w, r.h, c.dim);
        if (c.glow) {
            g.rect(r.x - 2, r.y - 2, r.w + 4, r.h + 4, kGold);
            g.rect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, kGold);
        }
        if (hover && static_cast<int>(i) == hoverIndex && !c.dim) g.rect(r.x, r.y, r.w, r.h, Color{255, 255, 200, 230});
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

void TableScreen::drawTags(const Scene& sc) {
    auto& g = app_.gfx;
    for (const SeatTag& t : sc.tags) {
        const std::string name = m_->seatName(t.seat);
        const std::string l2 = asciiText(t.line2);
        const float w = std::max({150.0f, g.textWidth(name, Font::Normal) + 24, g.textWidth(l2, Font::Small) + 20});
        const float h = l2.empty() ? 26.0f : 42.0f;
        g.panel(t.x - w / 2, t.y - h / 2, w, h, t.active ? Color{70, 52, 10, 220} : kPanel,
                t.active ? kGold : kPanelEdge);
        g.textCentered(name, t.x, t.y - h / 2 + 4, t.active ? kGold : kText, Font::Normal);
        if (!l2.empty()) g.textCentered(l2, t.x, t.y - h / 2 + 23, kDimText, Font::Small);
    }
}

void TableScreen::drawSidebar(const Scene& sc) {
    if (sc.sidebar.empty()) return;
    auto& g = app_.gfx;
    const bool solo = findGame(m_->setup().game)->solo;
    if (solo && !showInfo_) return;
    const float lh = g.lineHeight(Font::Small) + 2;
    float w = 0;
    for (const std::string& s : sc.sidebar) w = std::max(w, g.textWidth(asciiText(s), Font::Small));
    w = std::max(200.0f, w + 20);
    const float h = lh * static_cast<float>(sc.sidebar.size()) + 14;
    const float x = solo ? kScreenW - w - 8 : 8, y = 38;
    g.panel(x, y, w, h, solo ? Color{10, 30, 18, 240} : kPanel, kPanelEdge);
    float ty = y + 7;
    for (const std::string& s : sc.sidebar) {
        g.text(asciiText(s), x + 10, ty, kText, Font::Small);
        ty += lh;
    }
}

void TableScreen::drawLog() {
    if (findGame(m_->setup().game)->solo) return;
    auto& g = app_.gfx;
    const float x = 1096, y = 440, w = 178, h = 272;
    g.panel(x, y, w, h, kPanel, kPanelEdge);
    // The newest lines this seat may see, wrapped, newest at the bottom.
    std::vector<std::string> lines;
    for (auto it = m_->log().rbegin(); it != m_->log().rend() && lines.size() < 40; ++it)
        if (it->seat < 0 || it->seat == viewer_) lines.push_back(asciiText(it->text));
    float bottom = y + h - 6;
    for (const std::string& l : lines) {
        const float lh = g.textWrapped(l, 0, 0, w - 14, kText, Font::Small, false);
        if (bottom - lh < y + 4) break;
        bottom -= lh;
        g.textWrapped(l, x + 7, bottom, w - 14, kText, Font::Small, true);
    }
}

void TableScreen::drawTopStrip(const Scene& sc) {
    auto& g = app_.gfx;
    g.fillRect(0, 0, kScreenW, 32, Color{0, 0, 0, 120});
    g.textCentered(asciiText(sc.prompt), kScreenW / 2, 6, kText, Font::Normal);
}

TableScreen::Hit TableScreen::hitTest(const Scene& sc) const {
    Hit h;
    const float mx = app_.in.mx, my = app_.in.my;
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
    const Hit hover = hitTest(sc);
    for (const Zone& z : sc.zones)
        drawZone(z, hover.any && hover.pick.zone == z.id, hover.pick.kind == Pick::CardPick ? hover.pick.index : -1);
    drawTags(sc);
}

bool TableScreen::frame(double dt) {
    auto& g = app_.gfx;
    auto& in = app_.in;
    const GameInfo* info = findGame(m_->setup().game);
    const bool solo = info && info->solo;
    g.image("table", 0, 0, kScreenW, kScreenH);

    const bool myTurn = [&] {
        const auto w = m_->waitingOn();
        return viewer_ >= 0 && std::find(w.begin(), w.end(), viewer_) != w.end() &&
               !m_->setup().seats[static_cast<size_t>(viewer_)].ai;
    }();
    const int shownSeat = coverFor_ >= 0 ? -1 : viewer_;
    const Scene sc = m_->scene(shownSeat, myTurn ? sel_ : std::vector<Pick>{});
    drawScene(sc);
    drawSidebar(sc);
    drawLog();
    drawTopStrip(sc);

    const bool overlay = showPause_ || coverFor_ >= 0 || showRules_ || confirmLeave_ || (m_->over() && !resultShown_);
    bool consumed = false;

    // Top-right: Menu, Rules, Undo (solo), Info (solo).
    float bx = kScreenW - 8;
    auto topButton = [&](const std::string& label, bool enabled = true) {
        const float w = g.textWidth(label, Font::Small) + 22;
        bx -= w + 6;
        const bool hit = g.button(overlay ? tabletop::Input{} : in, bx, 4, w, 24, label, enabled, false, Font::Small);
        consumed = consumed || hit;
        return hit;
    };
    if (topButton("Menu")) confirmLeave_ = !m_->over() ? true : false, consumed = true;
    if (m_->over() && consumed) return false;
    if (topButton("Rules")) showRules_ = true;
    if (solo) {
        if (topButton("Undo", !m_->history().empty())) undo();
        if (topButton(showInfo_ ? "Hide info" : "Info")) showInfo_ = !showInfo_;
    }

    // The game's own buttons: a row above the hand, or (solo) the top strip's left.
    float rowW = 0;
    for (const Button& b : sc.buttons) rowW += g.textWidth(asciiText(b.label), Font::Normal) + 40 + 10;
    float x = solo ? 8 : (kScreenW - rowW) / 2;
    const float y = solo ? 4 : kButtonsY, bh = solo ? 24 : 34;
    for (const Button& b : sc.buttons) {
        const std::string label = asciiText(b.label);
        const float w = g.textWidth(label, solo ? Font::Small : Font::Normal) + 40;
        if (g.button(overlay || !myTurn ? tabletop::Input{} : in, x, y, w, bh, label, b.enabled && myTurn, false,
                     solo ? Font::Small : Font::Normal)) {
            consumed = true;
            const PickResult r = m_->pick(viewer_, sel_, {Pick::ButtonPick, -1, -1, b.id});
            if (r.act) applyAction(r.action);
        }
        x += w + 10;
    }

    // Clicks on the table.
    if (!overlay && !consumed && in.click && myTurn) {
        const Hit h = hitTest(sc);
        if (h.any) {
            const PickResult r = m_->pick(viewer_, sel_, h.pick);
            app_.play(kSfxClick);
            if (r.act) applyAction(r.action);
        } else {
            sel_.clear();
        }
    }
    if (!overlay && in.rclick) sel_.clear();

    runComputers(dt);

    // ---- Overlays -----------------------------------------------------------
    const tabletop::Input none{};
    if (coverFor_ >= 0 && !showPause_) {
        g.fillRect(0, 0, kScreenW, kScreenH, Color{0, 20, 8, 235});
        const std::string name = m_->seatName(coverFor_);
        g.textCentered("Pass the screen to " + name, kScreenW / 2, 280, kGold, Font::Big);
        g.textCentered("Everyone else, look away: " + name + "'s cards are about to be shown.", kScreenW / 2, 330,
                       kText, Font::Normal);
        if (g.button(in, kScreenW / 2 - 140, 390, 280, 44, "I'm " + name + ": show my cards")) {
            coverFor_ = -1;
            app_.play(kSfxTurn);
        }
    } else if (showPause_) {
        const std::string text = asciiText(pauseText_);
        const float h = g.textWrapped(text, 0, 0, 520, kText, Font::Normal, false);
        const float ph = h + 100, py = (kScreenH - ph) / 2;
        g.panel(kScreenW / 2 - 300, py, 600, ph, Color{12, 34, 20, 245}, kGold);
        g.textWrapped(text, kScreenW / 2 - 260, py + 24, 520, kText, Font::Normal);
        if (g.button(in, kScreenW / 2 - 80, py + ph - 52, 160, 38, "Continue") || in.enter) {
            showPause_ = false;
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
        g.panel(kScreenW / 2 - 280, 200, 560, 290, Color{12, 34, 20, 245}, kGold);
        g.textCentered(asciiText(m_->resultText()), kScreenW / 2, 230, kGold, Font::Big);
        float ry = 290;
        if (!solo) {
            int place = 1;
            for (int s : m_->standings()) {
                g.textCentered(std::to_string(place++) + ".  " + m_->seatName(s), kScreenW / 2, ry, kText, Font::Normal);
                ry += 24;
                if (ry > 420) break;
            }
        }
        if (g.button(in, kScreenW / 2 - 250, 430, 160, 40, "Play again")) {
            Setup s = m_->setup();
            s.seed = s.seed * 6364136223846793005ull + 1442695040888963407ull;
            app_.startGame(s);
            return true;
        }
        if (g.button(in, kScreenW / 2 - 80, 430, 160, 40, "Look at table")) resultShown_ = true;
        if (g.button(in, kScreenW / 2 + 90, 430, 160, 40, "Menu")) return false;
    } else if (showRules_) {
        if (!rulesPanel(g, in, info ? info->name : "Rules", rulesText_, rulesScroll_)) showRules_ = false;
    } else if (confirmLeave_) {
        g.fillRect(0, 0, kScreenW, kScreenH, Color{0, 0, 0, 140});
        g.panel(kScreenW / 2 - 260, 260, 520, 170, Color{12, 34, 20, 245}, kGold);
        g.textCentered("Leave this game?", kScreenW / 2, 285, kGold, Font::Big);
        g.textCentered("It is saved: Continue on the menu picks it up again.", kScreenW / 2, 330, kText, Font::Normal);
        if (g.button(in, kScreenW / 2 - 200, 370, 180, 40, "Leave")) return false;
        if (g.button(in, kScreenW / 2 + 20, 370, 180, 40, "Keep playing") || in.escape) confirmLeave_ = false;
    } else if (in.escape) {
        if (m_->over()) return false;
        confirmLeave_ = true;
    }
    (void)none;
    return true;
}

} // namespace ct
