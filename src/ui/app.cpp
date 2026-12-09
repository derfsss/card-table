#include "ui/app.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>

#include "ui/tablescreen.hpp"

namespace ct {

namespace {
const Color kText{250, 246, 232}, kDimText{196, 206, 196}, kGold{236, 196, 90};
const Color kPanel{10, 30, 18, 215}, kPanelEdge{120, 160, 120, 200};
const char* kLevels[] = {"", "Beginner", "Normal", "Expert"};
const char* kSpeeds[] = {"Slow", "Normal", "Fast", "Instant"};
const char* kComputerNames[] = {"Ada", "Bram", "Cleo", "Dev", "Esme", "Finn", "Greta", "Hugo", "Iris", "Jonah"};

std::string computerName(int seat) { return kComputerNames[(seat * 3 + 1) % 10]; }
} // namespace

std::string asciiText(const std::string& s) {
    static const std::pair<const char*, const char*> map[] = {
        {"♣", " Clubs"}, {"♦", " Diamonds"}, {"♥", " Hearts"}, {"♠", " Spades"},
        {"–", "-"},      {"—", " - "},       {"’", "'"},       {"‘", "'"},
        {"“", "\""},     {"”", "\""},        {"×", "x"},       {"…", "..."},
        {"·", "-"},      {"→", "->"},        {"≤", "<="},      {"≥", ">="},
    };
    std::string out;
    for (size_t i = 0; i < s.size();) {
        bool done = false;
        for (const auto& [from, to] : map) {
            const size_t n = std::char_traits<char>::length(from);
            if (s.compare(i, n, from) == 0) {
                out += to;
                i += n;
                done = true;
                break;
            }
        }
        if (done) continue;
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 128) out += s[i];
        ++i;
    }
    return out;
}

void drawCard(tabletop::Renderer& gfx, Card c, bool up, float x, float y, float w, float h, bool dim) {
    std::string name = "card_back";
    if (up) name = isJoker(c) ? "card_joker" : "card_" + std::to_string(c);
    const Color tint = dim ? Color{170, 170, 170} : Color{255, 255, 255};
    if (gfx.tex(name)) {
        gfx.image(name, x, y, w, h, tint);
    } else {
        gfx.panel(x, y, w, h, up ? Color{250, 248, 240} : Color{40, 70, 150}, Color{60, 60, 60});
        if (up) gfx.text(shortName(c), x + 4, y + 4, isRed(c) ? Color{190, 30, 40} : Color{20, 20, 20}, Font::Small);
    }
}

// ---- Rules panel ---------------------------------------------------------------

bool rulesPanel(tabletop::Renderer& g, const tabletop::Input& in, const std::string& title, const std::string& text,
                float& scroll) {
    g.fillRect(0, 0, kScreenW, kScreenH, Color{0, 0, 0, 150});
    const float px = 140, py = 40, pw = 1000, ph = 640;
    g.panel(px, py, pw, ph, Color{14, 36, 22, 248}, kGold);
    g.text("How to play: " + title, px + 24, py + 14, kGold, Font::Big);
    // Light Markdown: headings, bullets, tables as spaced rows, ** removed.
    std::vector<std::pair<int, std::string>> lines; // (kind: 0 text, 1 heading, 2 title), text
    std::istringstream ss(text);
    std::string line, para;
    auto flush = [&] {
        if (!para.empty()) lines.push_back({0, para});
        para.clear();
    };
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = asciiText(line);
        for (const char* strip : {"**", "`"}) {
            for (size_t p; (p = t.find(strip)) != std::string::npos;) t.erase(p, std::char_traits<char>::length(strip));
        }
        if (t.rfind("# ", 0) == 0) {
            flush();
            continue; // the title is shown above
        }
        if (t.rfind("## ", 0) == 0) {
            flush();
            lines.push_back({1, t.substr(3)});
            continue;
        }
        if (t.rfind("|", 0) == 0) {
            flush();
            if (t.find("---") != std::string::npos) continue;
            std::string row;
            std::istringstream cs(t);
            std::string cell;
            while (std::getline(cs, cell, '|')) {
                const size_t a = cell.find_first_not_of(' '), b = cell.find_last_not_of(' ');
                if (a == std::string::npos) continue;
                row += (row.empty() ? "" : "   |   ") + cell.substr(a, b - a + 1);
            }
            lines.push_back({0, row});
            continue;
        }
        if (t.empty()) {
            flush();
            continue;
        }
        if (t.rfind("- ", 0) == 0 || t.rfind("1. ", 0) == 0 || (t.size() > 2 && t[0] >= '1' && t[0] <= '9' && t[1] == '.')) {
            flush();
            para = t;
            continue;
        }
        if (t[0] == ' ' && !para.empty()) {
            const size_t a = t.find_first_not_of(' ');
            para += " " + t.substr(a);
            continue;
        }
        para += (para.empty() ? "" : " ") + t;
    }
    flush();
    // Measure, clamp the scroll, draw clipped to the panel.
    const float tx = px + 28, tw = pw - 70, top = py + 60, bottom = py + ph - 60;
    float total = 0;
    for (const auto& [kind, s] : lines)
        total += (kind == 1 ? g.lineHeight(Font::Normal) + 14 : g.textWrapped(s, 0, 0, tw, kText, Font::Small, false) + 6);
    const float maxScroll = std::max(0.0f, total - (bottom - top));
    scroll -= in.wheel * 40;
    if (in.key == SDLK_DOWN) scroll += 40;
    if (in.key == SDLK_UP) scroll -= 40;
    if (in.key == SDLK_PAGEDOWN) scroll += bottom - top - 40;
    if (in.key == SDLK_PAGEUP) scroll -= bottom - top - 40;
    scroll = std::clamp(scroll, 0.0f, maxScroll);
    SDL_Rect clip{static_cast<int>(px), static_cast<int>(top), static_cast<int>(pw), static_cast<int>(bottom - top)};
    SDL_SetRenderClipRect(g.sdl(), &clip);
    float y = top - scroll;
    for (const auto& [kind, s] : lines) {
        if (kind == 1) {
            y += 8;
            g.text(s, tx, y, kGold, Font::Normal);
            y += g.lineHeight(Font::Normal) + 6;
        } else {
            y += g.textWrapped(s, tx, y, tw, kText, Font::Small, y > top - 400 && y < bottom + 20) + 6;
        }
    }
    SDL_SetRenderClipRect(g.sdl(), nullptr);
    if (maxScroll > 0) g.text("Scroll for more", px + 24, py + ph - 40, kDimText, Font::Small);
    return !(g.button(in, px + pw - 150, py + ph - 48, 126, 36, "Close") || in.escape);
}

// ---- The program ----------------------------------------------------------------

App::App() = default;
App::~App() = default;

bool App::init(SDL_Window* w, SDL_Renderer* r, const std::string& prefOverride) {
    window_ = w;
    const char* base = SDL_GetBasePath();
    assetRoot = std::string(base ? base : "") + "assets/";
    if (!prefOverride.empty()) {
        prefDir = prefOverride;
        if (prefDir.back() != '/' && prefDir.back() != '\\') prefDir += '/';
    } else {
        char* p = SDL_GetPrefPath("CardTable", "CardTable");
        prefDir = p ? p : "";
        SDL_free(p);
    }
    const bool ok = gfx.init(r, assetRoot);
    gfx.theme.button = {28, 74, 46};
    gfx.theme.buttonHover = {44, 104, 66};
    gfx.theme.buttonSelected = {170, 128, 40};
    gfx.theme.buttonEdge = {200, 220, 170};
    audio.init(assetRoot, {"sfx_click", "sfx_card", "sfx_shuffle", "sfx_turn", "sfx_win"});
    loadSettings();
    audio.setVolumes(0, settings.effects);
    if (settings.fullscreen) SDL_SetWindowFullscreen(window_, true);
    return ok;
}

std::string App::readText(const std::string& path) const {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return {};
    std::string s(static_cast<const char*>(data), size);
    SDL_free(data);
    return s;
}

bool App::writeText(const std::string& path, const std::string& text) const {
    if (prefDir.empty()) return false;
    return SDL_SaveFile(path.c_str(), text.data(), text.size());
}

std::string App::rulesText(const std::string& gameId) const {
    const std::string t = readText(assetRoot + "rules/" + gameId + ".md");
    return t.empty() ? std::string("The rules for this game are missing (assets/rules/") + gameId + ".md)." : t;
}

void App::loadSettings() {
    std::istringstream in(readText(prefDir + "settings.txt"));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "lastgame") ls >> settings.lastGame;
        else if (key == "speed") ls >> settings.aiSpeed;
        else if (key == "effects") ls >> settings.effects;
        else if (key == "fullscreen") ls >> settings.fullscreen;
        else if (key == "name") {
            std::getline(ls, settings.playerName);
            if (!settings.playerName.empty() && settings.playerName[0] == ' ') settings.playerName.erase(0, 1);
        } else if (key == "game") {
            // game <id> <n> then n lines "seat <ai> <level> <name>", then "options <k> v..."
            std::string id;
            int n = 0;
            ls >> id >> n;
            GamePrefs p;
            for (int i = 0; i < n && std::getline(in, line); ++i) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                std::istringstream ss(line);
                std::string w;
                SeatSetup s;
                int ai = 0;
                ss >> w >> ai >> s.level;
                std::getline(ss, s.name);
                if (!s.name.empty() && s.name[0] == ' ') s.name.erase(0, 1);
                s.ai = ai != 0;
                s.level = std::clamp(s.level, 1, 3);
                p.seats.push_back(s);
            }
            if (std::getline(in, line)) {
                std::istringstream ss(line);
                std::string w;
                int k = 0;
                ss >> w >> k;
                for (int i = 0, v = 0; i < k && (ss >> v); ++i) p.options.push_back(v);
            }
            settings.games[id] = p;
        }
    }
    settings.aiSpeed = std::clamp(settings.aiSpeed, 0, 3);
    settings.effects = std::clamp(settings.effects, 0, 10);
}

void App::saveSettings() {
    std::ostringstream o;
    o << "lastgame " << settings.lastGame << "\nspeed " << settings.aiSpeed << "\neffects " << settings.effects
      << "\nfullscreen " << (settings.fullscreen ? 1 : 0) << "\nname " << settings.playerName << "\n";
    for (const auto& [id, p] : settings.games) {
        o << "game " << id << ' ' << p.seats.size() << '\n';
        for (const SeatSetup& s : p.seats) o << "seat " << (s.ai ? 1 : 0) << ' ' << s.level << ' ' << s.name << '\n';
        o << "options " << p.options.size();
        for (int v : p.options) o << ' ' << v;
        o << '\n';
    }
    writeText(prefDir + "settings.txt", o.str());
}

GamePrefs& App::prefsFor(const GameInfo& g) {
    GamePrefs& p = settings.games[g.id];
    const int n = std::clamp(p.seats.empty() ? g.defSeats : static_cast<int>(p.seats.size()), g.minSeats, g.maxSeats);
    while (static_cast<int>(p.seats.size()) < n) {
        const int i = static_cast<int>(p.seats.size());
        p.seats.push_back(i == 0 ? SeatSetup{settings.playerName, false, 2} : SeatSetup{computerName(i), true, 2});
    }
    p.seats.resize(static_cast<size_t>(n));
    if (p.options.size() != g.options.size()) {
        p.options.clear();
        for (const OptionDef& o : g.options) p.options.push_back(o.def);
    }
    for (size_t i = 0; i < g.options.size(); ++i)
        if (p.options[i] < 0 || p.options[i] >= static_cast<int>(g.options[i].choices.size())) p.options[i] = g.options[i].def;
    return p;
}

void App::startGame(const Setup& s) {
    auto m = createMatch(s);
    if (!m) {
        message_ = "That game is not available yet.";
        return;
    }
    resumeGame(std::move(m));
}

void App::resumeGame(std::unique_ptr<Match> m) {
    settings.lastGame = m->setup().game;
    saveSettings();
    writeText(autosavePath(), saveMatch(*m));
    table_ = std::make_unique<TableScreen>(*this, std::move(m));
}

void App::toLauncher() { pendingLauncher_ = true; }

void App::debugStart(const std::string& game, std::uint64_t seed, bool allComputer, int speed, int seats) {
    const GameInfo* g = findGame(game);
    if (!g || !g->create) return;
    settings.aiSpeed = std::clamp(speed, 0, 3);
    Setup s;
    s.game = g->id;
    s.seed = seed;
    const int n = std::clamp(seats > 0 ? seats : g->defSeats, g->minSeats, g->maxSeats);
    for (int i = 0; i < n; ++i)
        s.seats.push_back(i == 0 && !allComputer ? SeatSetup{"You", false, 2} : SeatSetup{computerName(i), true, 2 + i % 2});
    for (const OptionDef& o : g->options) s.options.push_back(o.def);
    auto m = createMatch(s);
    if (m) table_ = std::make_unique<TableScreen>(*this, std::move(m));
}

void App::toggleFullscreen() {
    settings.fullscreen = !settings.fullscreen;
    SDL_SetWindowFullscreen(window_, settings.fullscreen);
    saveSettings();
}

void App::handleEvent(const SDL_Event& e) {
    if (e.type == SDL_EVENT_QUIT) quit_ = true;
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F11) toggleFullscreen();
    in.handle(e);
}

// ---- Launcher -------------------------------------------------------------------

void App::drawSeats(const GameInfo& g, GamePrefs& p, float x, float y) {
    gfx.text("Players", x, y, kGold, Font::Normal);
    const int n = static_cast<int>(p.seats.size());
    if (g.minSeats != g.maxSeats) {
        if (gfx.button(in, x + 110, y - 4, 30, 28, "-", n > g.minSeats)) p.seats.pop_back(), saveSettings();
        gfx.textCentered(std::to_string(n), x + 160, y, kText, Font::Normal);
        if (gfx.button(in, x + 180, y - 4, 30, 28, "+", n < g.maxSeats)) {
            p.seats.push_back({computerName(n), true, 2});
            saveSettings();
        }
    }
    y += 34;
    for (int i = 0; i < static_cast<int>(p.seats.size()); ++i) {
        SeatSetup& s = p.seats[static_cast<size_t>(i)];
        const float ry = y + i * 34;
        // Name: click to edit, type, Enter to finish.
        const bool editing = editingName_ == i;
        gfx.panel(x, ry, 200, 28, editing ? Color{40, 60, 40} : Color{0, 0, 0, 90}, editing ? kGold : kPanelEdge);
        gfx.text(s.name + (editing && static_cast<int>(clock_ * 2) % 2 ? "_" : ""), x + 8, ry + 4, kText, Font::Normal);
        if (in.click && in.in(x, ry, 200, 28) && !editing) {
            editingName_ = i;
            SDL_StartTextInput(window_);
        }
        if (editing) {
            for (char c : in.typed)
                if (c >= 32 && c < 127 && s.name.size() < 16) s.name += c;
            if (in.backspace && !s.name.empty()) s.name.pop_back();
            if (in.enter || in.escape || (in.click && !in.in(x, ry, 200, 28))) {
                if (s.name.empty()) s.name = s.ai ? computerName(i) : "Player";
                if (i == 0 && !s.ai) settings.playerName = s.name;
                editingName_ = -1;
                SDL_StopTextInput(window_);
                saveSettings();
            }
        }
        if (g.solo) continue;
        if (gfx.button(in, x + 210, ry, 110, 28, s.ai ? "Computer" : "Person", true, !s.ai, Font::Small)) {
            s.ai = !s.ai;
            saveSettings();
        }
        if (s.ai && gfx.button(in, x + 330, ry, 110, 28, kLevels[std::clamp(s.level, 1, 3)], true, false, Font::Small)) {
            s.level = s.level % 3 + 1;
            saveSettings();
        }
    }
}

void App::drawOptions(const GameInfo& g, GamePrefs& p, float x, float y) {
    gfx.text("Rules", x, y, kGold, Font::Normal);
    bool standard = true;
    for (size_t i = 0; i < g.options.size(); ++i) standard = standard && p.options[i] == g.options[i].def;
    if (gfx.button(in, x + 90, y - 4, 210, 28, standard ? "Standard rules" : "Reset to standard rules", !standard,
                   false, Font::Small)) {
        for (size_t i = 0; i < g.options.size(); ++i) p.options[i] = g.options[i].def;
        saveSettings();
    }
    y += 36;
    if (g.options.empty()) gfx.text("This game has no rule options.", x, y, kDimText, Font::Small);
    for (size_t i = 0; i < g.options.size(); ++i) {
        const OptionDef& o = g.options[i];
        const float ry = y + static_cast<float>(i) * 44;
        gfx.text(asciiText(o.label), x, ry, kText, Font::Small);
        // The help line, cut to fit beside the button.
        std::string help = asciiText(o.help);
        while (!help.empty() && gfx.textWidth(help, Font::Small) > 290) help.pop_back();
        if (help.size() < asciiText(o.help).size()) help += "...";
        gfx.text(help, x, ry + 18, kDimText, Font::Small);
        const std::string choice = asciiText(o.choices[static_cast<size_t>(p.options[i])]);
        const bool changed = p.options[i] != o.def;
        if (gfx.button(in, x + 300, ry + 2, 186, 30, choice, true, changed, Font::Small)) {
            p.options[i] = (p.options[i] + 1) % static_cast<int>(o.choices.size());
            saveSettings();
        }
    }
}

void App::drawLauncher() {
    gfx.image("table", 0, 0, kScreenW, kScreenH);
    gfx.image("icon", 26, 14, 64, 64);
    gfx.text("Card Table", 100, 22, kGold, Font::Big);
    gfx.text("Classic card games", 102, 56, kDimText, Font::Small);

    const GameInfo* sel = findGame(settings.lastGame);
    if (!sel) sel = allGames()[0];

    // The game list, by family.
    float y = 100;
    std::string family;
    for (const GameInfo* g : allGames()) {
        if (g->family != family) {
            family = g->family;
            y += 8;
            gfx.text(family, 30, y, kGold, Font::Small);
            y += 20;
        }
        const std::string label = g->name + (g->create ? "" : "  (soon)");
        if (gfx.button(in, 30, y, 230, 28, label, true, g == sel, Font::Small)) {
            settings.lastGame = g->id;
            editingName_ = -1;
            saveSettings();
            sel = g;
        }
        y += 31;
    }

    // The chosen game.
    const float px = 290, py = 96, pw = 970, ph = 560;
    gfx.panel(px, py, pw, ph, kPanel, kPanelEdge);
    gfx.text(sel->name, px + 24, py + 16, kGold, Font::Big);
    gfx.text(asciiText(sel->blurb), px + 24, py + 56, kText, Font::Normal);
    if (!sel->create) {
        gfx.text("Coming soon.", px + 24, py + 100, kDimText, Font::Normal);
    } else {
        GamePrefs& p = prefsFor(*sel);
        drawSeats(*sel, p, px + 24, py + 100);
        drawOptions(*sel, p, px + 470, py + 100);
        if (gfx.button(in, px + 24, py + ph - 56, 180, 40, "How to play")) {
            showRules_ = true;
            rulesScroll_ = 0;
        }
        if (gfx.button(in, px + pw - 224, py + ph - 60, 200, 46, "Play", true, true, Font::Big)) {
            Setup s;
            s.game = sel->id;
            s.seats = p.seats;
            s.options = p.options;
            s.seed = SDL_GetPerformanceCounter() ^ (static_cast<std::uint64_t>(SDL_GetTicksNS()) << 7);
            message_.clear();
            startGame(s);
            return;
        }
    }

    // Bottom row: continue, speed, sound, full screen, quit.
    const std::string saved = readText(autosavePath());
    std::unique_ptr<Match> resume;
    if (!saved.empty()) {
        std::string err;
        std::istringstream ss(saved);
        std::string w, ver, gw, gid;
        ss >> w >> ver >> gw >> gid;
        const GameInfo* sg = findGame(gid);
        if (sg && gfx.button(in, 30, 672, 230, 36, "Continue " + sg->name, true, true)) {
            resume = loadMatch(saved, &err);
            if (resume) {
                resumeGame(std::move(resume));
                return;
            }
            message_ = "The saved game could not be loaded: " + err;
        }
    }
    float bx = 290;
    if (gfx.button(in, bx, 676, 200, 30, std::string("Computer speed: ") + kSpeeds[settings.aiSpeed], true, false,
                   Font::Small)) {
        settings.aiSpeed = (settings.aiSpeed + 1) % 4;
        saveSettings();
    }
    bx += 210;
    if (gfx.button(in, bx, 676, 150, 30, "Sound: " + std::to_string(settings.effects), true, false, Font::Small)) {
        settings.effects = (settings.effects + 2) % 12;
        if (settings.effects > 10) settings.effects = 0;
        audio.setVolumes(0, settings.effects);
        audio.play(kSfxCard);
        saveSettings();
    }
    bx += 160;
    if (gfx.button(in, bx, 676, 150, 30, settings.fullscreen ? "Windowed" : "Full screen", true, false, Font::Small))
        toggleFullscreen();
    if (gfx.button(in, kScreenW - 130, 676, 100, 30, "Quit", true, false, Font::Small)) quit_ = true;
    if (!message_.empty()) gfx.text(message_, 290, 650, Color{255, 180, 160}, Font::Small);
}

void App::frame(double dt) {
    clock_ += dt;
    SDL_SetRenderDrawColor(gfx.sdl(), 10, 40, 20, 255);
    SDL_RenderClear(gfx.sdl());
    if (table_) {
        if (!table_->frame(dt) || pendingLauncher_) {
            table_.reset();
            pendingLauncher_ = false;
        }
    } else {
        // Rules panel swallows clicks behind it.
        if (showRules_) {
            tabletop::Input saved = in;
            in.click = false;
            in.rclick = false;
            const GameInfo* sel = findGame(settings.lastGame);
            drawLauncher();
            in = saved;
            if (sel && !rulesPanel(gfx, in, sel->name, rulesText(sel->id), rulesScroll_)) showRules_ = false;
        } else {
            drawLauncher();
        }
    }
    if (gfx.takeClicked()) audio.play(kSfxClick);
    audio.update();
    if (shotAt >= 0 && clock_ >= shotAt && !shotPath.empty()) {
        if (SDL_Surface* s = SDL_RenderReadPixels(gfx.sdl(), nullptr)) {
            SDL_SaveBMP(s, shotPath.c_str());
            SDL_DestroySurface(s);
        }
        quit_ = true;
    }
    SDL_RenderPresent(gfx.sdl());
    in.endFrame();
}

} // namespace ct
