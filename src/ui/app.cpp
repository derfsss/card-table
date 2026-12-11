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
} // namespace

std::string computerName(int seat) { return kComputerNames[(seat * 3 + 1) % 10]; }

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

// The card art's corner radius (12 px on the 144-px-wide image) at a drawn width.
float cardRadius(float w) { return 12.0f * w / 144.0f; }

// Points along a quarter circle about (cx, cy), from angle a0 to a1 (radians).
static void arc(std::vector<SDL_FPoint>& out, float cx, float cy, float rad, float a0, float a1, int steps = 6) {
    for (int i = 0; i <= steps; ++i) {
        const float a = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(steps);
        out.push_back({cx + rad * SDL_cosf(a), cy + rad * SDL_sinf(a)});
    }
}

// A rounded rectangle filled in pieces that don't overlap, so a see-through
// colour stays even (card shadows).
void fillRounded(Gfx& g, float x, float y, float w, float h, float rad, Color c) {
    rad = std::min(rad, std::min(w, h) / 2);
    g.fillRect(x + rad, y, w - 2 * rad, h, c);
    g.fillRect(x, y + rad, rad, h - 2 * rad, c);
    g.fillRect(x + w - rad, y + rad, rad, h - 2 * rad, c);
    const float pi = 3.14159265f;
    const float cx[4] = {x + rad, x + w - rad, x + w - rad, x + rad};
    const float cy[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
    for (int k = 0; k < 4; ++k) {
        std::vector<SDL_FPoint> fan{{cx[k], cy[k]}};
        arc(fan, cx[k], cy[k], rad, pi + static_cast<float>(k) * pi / 2, pi * 1.5f + static_cast<float>(k) * pi / 2);
        g.polygon(fan, c);
    }
}

// A band of thickness t hugging the outside of a card: its inner edge follows
// the card's rounded outline exactly, so it never covers the card.
void cardRing(Gfx& g, float x, float y, float w, float h, float t, Color c) {
    const float rad = cardRadius(w);
    g.fillRect(x + rad, y - t, w - 2 * rad, t, c);
    g.fillRect(x + rad, y + h, w - 2 * rad, t, c);
    g.fillRect(x - t, y + rad, t, h - 2 * rad, c);
    g.fillRect(x + w, y + rad, t, h - 2 * rad, c);
    const float pi = 3.14159265f;
    const float cx[4] = {x + rad, x + w - rad, x + w - rad, x + rad};
    const float cy[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
    const int steps = 6;
    for (int k = 0; k < 4; ++k) {
        const float a0 = pi + static_cast<float>(k) * pi / 2;
        for (int i = 0; i < steps; ++i) {
            const float b0 = a0 + pi / 2 * static_cast<float>(i) / steps;
            const float b1 = a0 + pi / 2 * static_cast<float>(i + 1) / steps;
            g.polygon({{cx[k] + rad * SDL_cosf(b0), cy[k] + rad * SDL_sinf(b0)},
                       {cx[k] + (rad + t) * SDL_cosf(b0), cy[k] + (rad + t) * SDL_sinf(b0)},
                       {cx[k] + (rad + t) * SDL_cosf(b1), cy[k] + (rad + t) * SDL_sinf(b1)},
                       {cx[k] + rad * SDL_cosf(b1), cy[k] + rad * SDL_sinf(b1)}},
                      c);
        }
    }
}

// The chosen card back (App::useBack); the blue one when there is none.
static SDL_Texture* gBack = nullptr;

void drawCard(Gfx& gfx, Card c, bool up, float x, float y, float w, float h, bool dim) {
    std::string name = "card_back";
    if (up) name = isJoker(c) ? "card_joker" : "card_" + std::to_string(c);
    const Color tint = dim ? Color{170, 170, 170} : Color{255, 255, 255};
    if (!up && gBack) {
        const SDL_FRect d{x, y, w, h};
        SDL_SetTextureColorMod(gBack, tint.r, tint.g, tint.b);
        SDL_SetTextureAlphaModFloat(gBack, 1.0f);
        SDL_RenderTexture(gfx.sdl(), gBack, nullptr, &d);
        return;
    }
    if (gfx.tex(name)) {
        gfx.image(name, x, y, w, h, tint);
    } else {
        gfx.panel(x, y, w, h, up ? Color{250, 248, 240} : Color{40, 70, 150}, Color{60, 60, 60});
        if (up) gfx.text(shortName(c), x + 4, y + 4, isRed(c) ? Color{190, 30, 40} : Color{20, 20, 20}, Font::Small);
    }
}

// ---- Rules panel ---------------------------------------------------------------

bool rulesPanel(Gfx& g, const tabletop::Input& in, const std::string& title, const std::string& text,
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
#ifdef __amigaos4__
    // The program's own drawer, whatever the current directory (a Shell or
    // dock start from elsewhere would otherwise put the folders there).
    const std::string progDir = "PROGDIR:";
#else
    const char* base = SDL_GetBasePath();
    const std::string progDir = base ? base : "";
#endif
    assetRoot = progDir + "assets/";
    // Saves and settings go in folders beside the program (or in --prefs
    // FOLDER for test runs). If the program's folder can't be written to
    // (installed read-only), they go in the user's folder instead.
    std::string root = prefOverride.empty() ? progDir : prefOverride;
    // (A name ending in ':' is a whole volume or assign: "PROGDIR:/" would be
    // the folder above it on AmigaOS.)
    if (!root.empty() && root.back() != '/' && root.back() != '\\' && root.back() != ':') root += '/';
    if (!makeFolders(root)) {
        if (char* p = SDL_GetPrefPath("", "Card Table")) {
            SDL_Log("Can't write to %s; keeping saves and settings in %s", root.c_str(), p);
            root = p;
            SDL_free(p);
            makeFolders(root);
        }
    }
    const bool ok = gfx.init(r, assetRoot);
    gfx.theme.button = {28, 74, 46};
    gfx.theme.buttonHover = {44, 104, 66};
    gfx.theme.buttonSelected = {170, 128, 40};
    gfx.theme.buttonEdge = {200, 220, 170};
    audio.init(assetRoot, {"sfx_click", "sfx_card", "sfx_shuffle", "sfx_turn", "sfx_win"});
    loadSettings();
    backs.init(gfx, assetRoot, backsDir);
    useBack();
    audio.setVolumes(0, settings.effects);
    if (settings.fullscreen) SDL_SetWindowFullscreen(window_, true);
    SDL_SetRenderVSync(r, settings.vsync ? 1 : 0);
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
    if (path.empty()) return false;
    return SDL_SaveFile(path.c_str(), text.data(), text.size());
}

// Creates root/saves and root/settings when missing; true when both can be
// written to.
bool App::makeFolders(const std::string& root) {
    savesDir = root + "saves/";
    settingsDir = root + "settings/";
    backsDir = root + "cardbacks/";
    SDL_CreateDirectory(backsDir.c_str()); // optional: card backs still work without it
    bool ok = SDL_CreateDirectory(savesDir.c_str()) && SDL_CreateDirectory(settingsDir.c_str());
    if (ok) {
        // Check it can really be written to.
        const std::string probe = settingsDir + ".write-test";
        ok = SDL_SaveFile(probe.c_str(), "x", 1);
        SDL_RemovePath(probe.c_str());
    }
    return ok;
}

std::string App::rulesText(const std::string& gameId) const {
    const std::string t = readText(assetRoot + "rules/" + gameId + ".md");
    return t.empty() ? std::string("The rules for this game are missing (assets/rules/") + gameId + ".md)." : t;
}

// A game's own settings file: "seat <ai> <level> <name>" lines, then
// "options <n> v...".
void App::loadGamePrefs(const std::string& id, const std::string& text) {
    std::istringstream in(text);
    std::string line;
    GamePrefs p;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ss(line);
        std::string w;
        ss >> w;
        if (w == "seat") {
            SeatSetup s;
            int ai = 0;
            ss >> ai >> s.level;
            std::getline(ss, s.name);
            if (!s.name.empty() && s.name[0] == ' ') s.name.erase(0, 1);
            s.ai = ai != 0;
            s.level = std::clamp(s.level, 1, 3);
            p.seats.push_back(s);
        } else if (w == "options") {
            int k = 0;
            ss >> k;
            for (int i = 0, v = 0; i < k && (ss >> v); ++i) p.options.push_back(v);
        }
    }
    settings.games[id] = p;
}

void App::loadSettings() {
    for (const GameInfo* g : allGames()) {
        const std::string t = readText(settingsDir + g->id + ".cfg");
        if (!t.empty()) loadGamePrefs(g->id, t);
    }
    std::istringstream in(readText(settingsDir + "cardtable.cfg"));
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
        else if (key == "vsync") ls >> settings.vsync;
        else if (key == "summaries") ls >> settings.summaries;
        else if (key == "back") {
            std::getline(ls, settings.back);
            if (!settings.back.empty() && settings.back[0] == ' ') settings.back.erase(0, 1);
        } else if (key == "backfit") {
            int fit = 0;
            std::string file;
            ls >> fit;
            std::getline(ls, file);
            if (!file.empty() && file[0] == ' ') file.erase(0, 1);
            if (!file.empty()) settings.backFit[file] = std::clamp(fit, 0, kFitCount - 1);
        }
        else if (key == "name") {
            std::getline(ls, settings.playerName);
            if (!settings.playerName.empty() && settings.playerName[0] == ' ') settings.playerName.erase(0, 1);
        }
    }
    settings.aiSpeed = std::clamp(settings.aiSpeed, 0, 3);
    settings.effects = std::clamp(settings.effects, 0, 10);
    settings.summaries = std::clamp(settings.summaries, 0, 1);
}

void App::saveSettings() {
    std::ostringstream o;
    o << "lastgame " << settings.lastGame << "\nspeed " << settings.aiSpeed << "\neffects " << settings.effects
      << "\nfullscreen " << (settings.fullscreen ? 1 : 0) << "\nvsync " << (settings.vsync ? 1 : 0)
      << "\nsummaries " << settings.summaries << "\nname " << settings.playerName << "\nback " << settings.back
      << "\n";
    for (const auto& [file, fit] : settings.backFit) o << "backfit " << fit << ' ' << file << '\n';
    writeText(settingsDir + "cardtable.cfg", o.str());
    // Each game's players and rule options in its own file.
    for (const auto& [id, p] : settings.games) {
        std::ostringstream g;
        for (const SeatSetup& s : p.seats) g << "seat " << (s.ai ? 1 : 0) << ' ' << s.level << ' ' << s.name << '\n';
        g << "options " << p.options.size();
        for (int v : p.options) g << ' ' << v;
        g << '\n';
        const std::string path = settingsDir + id + ".cfg";
        if (readText(path) != g.str()) writeText(path, g.str());
    }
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
    pendingStart_ = std::make_unique<Setup>(s);
    pendingTutorial_ = false;
}

void App::startTutorial(const GameInfo& g) {
    Setup s;
    s.game = g.id;
    s.seed = g.tutorialSeed;
    for (int i = 0; i < g.defSeats; ++i)
        s.seats.push_back(i == 0 ? SeatSetup{settings.playerName, false, 2} : SeatSetup{computerName(i), true, 1});
    for (const OptionDef& o : g.options) s.options.push_back(o.def);
    if (g.tutorialOptions.size() == g.options.size()) s.options = g.tutorialOptions;
    pendingStart_ = std::make_unique<Setup>(s);
    pendingTutorial_ = true;
}

void App::openSettings() {
    edit_ = settings;
    settingsTab_ = 2; // Game: speed is what's changed most
    backsFirst_ = -1;
    backsError_.clear();
    showSettings_ = true;
}

std::string App::settingsKey(const Settings& s) const {
    std::string fits;
    for (const auto& [file, fit] : s.backFit) fits += std::to_string(fit) + file + "/";
    return std::to_string(s.fullscreen) + std::to_string(s.vsync) + "|" + std::to_string(s.effects) + "|" +
           std::to_string(s.aiSpeed) + std::to_string(s.summaries) + "|" + s.playerName + "|" + s.back + "|" + fits;
}

void App::useBack() {
    if (!backs.has(settings.back)) settings.back = "blue";
    auto f = settings.backFit.find(settings.back);
    gBack = backs.texture(settings.back, f == settings.backFit.end() ? kFitFill : f->second);
}

void App::applySettings(const Settings& before) {
    if (before.fullscreen != settings.fullscreen) SDL_SetWindowFullscreen(window_, settings.fullscreen);
    if (before.vsync != settings.vsync) SDL_SetRenderVSync(gfx.sdl(), settings.vsync ? 1 : 0);
    audio.setVolumes(0, settings.effects);
    useBack();
    // The player's name goes on seat 0 of every game set up for one person.
    if (before.playerName != settings.playerName)
        for (auto& [id, p] : settings.games)
            if (!p.seats.empty() && !p.seats[0].ai && p.seats[0].name == before.playerName)
                p.seats[0].name = settings.playerName;
    saveSettings();
}

void App::drawSettings() {
    gfx.fillRect(0, 0, kScreenW, kScreenH, Color{0, 0, 0, 150});
    const float w = 760, h = 460, x = (kScreenW - w) / 2, y = (kScreenH - h) / 2;
    gfx.panel(x, y, w, h, Color{14, 36, 22, 250}, kGold);
    gfx.textCentered("Settings", x + w / 2, y + 10, kGold, Font::Big);
    gfx.textCentered("For every game. Each game's own rules are on its page in the game list.", x + w / 2, y + 44,
                     kDimText, Font::Small);
    const char* tabs[] = {"Display", "Sound", "Game", "Cards"};
    for (int t = 0; t < 4; ++t)
        if (gfx.button(in, x + 30 + t * 150, y + 70, 140, 34, tabs[t], true, settingsTab_ == t, Font::Small))
            settingsTab_ = t;
    Settings& e = edit_;
    const Settings d;
    const float lx = x + 40, cx = x + 250, row = 58;
    float ry = y + 130;
    auto onOff = [&](const char* name, bool& v, float yy) {
        gfx.text(name, lx, yy + 7, kText, Font::Normal);
        if (gfx.button(in, cx, yy, 140, 34, "On", true, v, Font::Small)) v = true;
        if (gfx.button(in, cx + 150, yy, 140, 34, "Off", true, !v, Font::Small)) v = false;
    };
    if (settingsTab_ == 0) {
        gfx.text("Window", lx, ry + 7, kText, Font::Normal);
        if (gfx.button(in, cx, ry, 140, 34, "Full screen", true, e.fullscreen, Font::Small)) e.fullscreen = true;
        if (gfx.button(in, cx + 150, ry, 140, 34, "Window", true, !e.fullscreen, Font::Small)) e.fullscreen = false;
        gfx.text("F11 also switches", cx + 300, ry + 8, kDimText, Font::Small);
        ry += row;
        onOff("Vertical sync", e.vsync, ry);
    } else if (settingsTab_ == 1) {
        gfx.text("Effects volume", lx, ry + 7, kText, Font::Normal);
        int& v = e.effects;
        if (gfx.button(in, cx, ry, 34, 34, "-", v > 0, false, Font::Small)) --v;
        for (int i = 0; i < 10; ++i) {
            const float bx = cx + 42 + i * 22;
            gfx.fillRect(bx, ry + 6, 18, 22, i < v ? kGold : Color{60, 80, 64});
            if (in.click && in.in(bx, ry, 20, 34)) v = i + 1;
        }
        if (gfx.button(in, cx + 268, ry, 34, 34, "+", v < 10, false, Font::Small)) ++v;
        gfx.text(v == 0 ? "off" : std::to_string(v * 10) + "%", cx + 314, ry + 8, kText, Font::Small);
        if (!audio.available()) gfx.text("(no sound device)", cx + 370, ry + 8, Color{255, 160, 130}, Font::Small);
    } else if (settingsTab_ == 3) {
        drawBackChooser(x, w, ry);
    } else {
        gfx.text("Computer speed", lx, ry + 7, kText, Font::Normal);
        for (int sp = 0; sp < 4; ++sp)
            if (gfx.button(in, cx + sp * 108, ry, 102, 34, kSpeeds[sp], true, e.aiSpeed == sp, Font::Small)) e.aiSpeed = sp;
        gfx.text("Instant plays the computers' moves at once, until it's your turn", cx, ry + 38, kDimText,
                 Font::Small);
        ry += row + 14;
        gfx.text("Hand summaries", lx, ry + 7, kText, Font::Normal);
        if (gfx.button(in, cx, ry, 200, 34, "Wait for Continue", true, e.summaries == 0, Font::Small)) e.summaries = 0;
        if (gfx.button(in, cx + 210, ry, 200, 34, "Close by themselves", true, e.summaries == 1, Font::Small))
            e.summaries = 1;
        gfx.text("the scores shown at the end of each hand", cx, ry + 38, kDimText, Font::Small);
        ry += row + 14;
        gfx.text("Your name", lx, ry + 7, kText, Font::Normal);
        const bool editing = editingName_ == 100;
        gfx.panel(cx, ry, 240, 34, editing ? Color{40, 60, 40} : Color{0, 0, 0, 90}, editing ? kGold : kPanelEdge);
        nameField(e.playerName, editing, cx, ry, 240, 34);
        if (in.click && in.in(cx, ry, 240, 34) && !editing) {
            editingName_ = 100;
            SDL_StartTextInput(window_);
        } else if (editing) {
            for (char c : in.typed)
                if (c >= 32 && c < 127 && e.playerName.size() < 16) e.playerName += c;
            if (in.backspace && !e.playerName.empty()) e.playerName.pop_back();
            if (in.enter || (in.click && !in.in(cx, ry, 240, 34))) {
                if (e.playerName.empty()) e.playerName = "Player";
                editingName_ = -1;
                SDL_StopTextInput(window_);
                in.enter = false;
            }
        }
    }
    // This tab only, back to the defaults (still needs Apply).
    const float by = y + h - 54;
    if (gfx.button(in, x + 20, by, 150, 38, "Reset defaults")) {
        if (settingsTab_ == 0) {
            e.fullscreen = d.fullscreen;
            e.vsync = d.vsync;
        } else if (settingsTab_ == 1) {
            e.effects = d.effects;
        } else if (settingsTab_ == 3) {
            e.back = d.back;
        } else {
            e.aiSpeed = d.aiSpeed;
            e.summaries = d.summaries;
            e.playerName = d.playerName;
        }
    }
    const bool changed = settingsKey(e) != settingsKey(settings);
    if (changed) gfx.text("Changes are not applied yet.", x + w - 430, by - 24, Color{255, 200, 120}, Font::Small);
    if (gfx.button(in, x + w - 290, by, 130, 38, "Apply", changed, changed)) {
        const Settings before = settings;
        settings.fullscreen = e.fullscreen;
        settings.vsync = e.vsync;
        settings.effects = e.effects;
        settings.aiSpeed = e.aiSpeed;
        settings.summaries = e.summaries;
        settings.playerName = e.playerName;
        settings.back = e.back;
        settings.backFit = e.backFit;
        applySettings(before);
    }
    if (gfx.button(in, x + w - 150, by, 130, 38, "Close") || (in.escape && editingName_ != 100)) {
        showSettings_ = false; // drops unapplied changes
        if (editingName_ == 100) {
            editingName_ = -1;
            SDL_StopTextInput(window_);
        }
    }
}

// Settings, Cards: the backs side by side at their real size (blue, red,
// then the player's pictures), arrows when there are more than fit; and for
// a picture, how it fills the back.
void App::drawBackChooser(float x, float w, float top) {
    Settings& e = edit_;
    const auto& list = backs.entries();
    const int n = static_cast<int>(list.size());
    int chosen = 0;
    for (int i = 0; i < n; ++i)
        if (list[static_cast<size_t>(i)].id == e.back) chosen = i;
    constexpr int kShown = 7;
    constexpr float kGap = 16;
    const int maxFirst = std::max(0, n - kShown);
    if (backsFirst_ < 0) backsFirst_ = std::clamp(chosen - kShown / 2, 0, maxFirst);
    const float rowW = kShown * kCardW + (kShown - 1) * kGap;
    const float sx = x + (w - rowW) / 2;
    if (gfx.button(in, x + 20, top + 33, 34, 34, "<", backsFirst_ > 0, false, Font::Small)) --backsFirst_;
    if (gfx.button(in, x + w - 54, top + 33, 34, 34, ">", backsFirst_ < maxFirst, false, Font::Small)) ++backsFirst_;
    if (in.wheel != 0 && in.in(sx, top, rowW, kCardH + 24))
        backsFirst_ = std::clamp(backsFirst_ - (in.wheel > 0 ? 1 : -1), 0, maxFirst);
    const int shown = std::min(kShown, n);
    const float startX = sx + (rowW - (shown * kCardW + (shown - 1) * kGap)) / 2; // a short row is centred
    for (int k = 0; k < shown; ++k) {
        const int i = backsFirst_ + k;
        if (i >= n) break;
        const auto& b = list[static_cast<size_t>(i)];
        const float cx = startX + static_cast<float>(k) * (kCardW + kGap);
        auto f = e.backFit.find(b.id);
        SDL_Texture* t = backs.texture(b.id, f == e.backFit.end() ? kFitFill : f->second);
        fillRounded(gfx, cx + 2, top + 3, kCardW, kCardH, cardRadius(kCardW), Color{0, 0, 0, 60});
        if (t) {
            const SDL_FRect d{cx, top, kCardW, kCardH};
            SDL_SetTextureColorMod(t, 255, 255, 255);
            SDL_RenderTexture(gfx.sdl(), t, nullptr, &d);
        } else {
            gfx.panel(cx, top, kCardW, kCardH, Color{60, 30, 30}, Color{200, 120, 100});
            gfx.textCentered("can't", cx + kCardW / 2, top + 34, kText, Font::Small);
            gfx.textCentered("read", cx + kCardW / 2, top + 52, kText, Font::Small);
        }
        const bool hover = in.in(cx, top, kCardW, kCardH);
        if (i == chosen) cardRing(gfx, cx, top, kCardW, kCardH, 3, kGold);
        else if (hover) cardRing(gfx, cx, top, kCardW, kCardH, 2, Color{255, 255, 200, 230});
        // A name wider than the card goes on two lines ("Ornate" / "green").
        // Each line no wider than the card and the gap; longer ones cut short.
        const Color nc = i == chosen ? kGold : kDimText;
        const float room = kCardW + kGap - 6;
        const size_t space = b.name.rfind(' ');
        Font nf = Font::Small;
        if (gfx.textWidth(b.name, Font::Small) > room && space != std::string::npos) {
            Font f2 = Font::Small;
            gfx.textCentered(gfx.fit(b.name.substr(0, space), room, nf), cx + kCardW / 2, top + kCardH + 4, nc, nf);
            gfx.textCentered(gfx.fit(b.name.substr(space + 1), room, f2), cx + kCardW / 2, top + kCardH + 20, nc, f2);
        } else {
            gfx.textCentered(gfx.fit(b.name, room, nf), cx + kCardW / 2, top + kCardH + 6, nc, nf);
        }
        if (hover && in.click) {
            // An unreadable file only says why; it can't be chosen.
            if (t) e.back = b.id;
            backsError_ = t ? "" : backs.lastError;
        }
    }

    const float lx = x + 40, cx = x + 250;
    float ry = top + 146;
    const bool picture = chosen < n && list[static_cast<size_t>(chosen)].picture;
    if (picture) {
        gfx.text("How it fits", lx, ry + 7, kText, Font::Normal);
        auto f = e.backFit.find(e.back);
        const int fit = f == e.backFit.end() ? kFitFill : f->second;
        for (int k = 0; k < kFitCount; ++k)
            if (gfx.button(in, cx + static_cast<float>(k) * 118, ry, 112, 34, kFitNames[k], true, fit == k, Font::Small))
                e.backFit[e.back] = k;
    } else {
        gfx.text("Your own pictures can be card backs too:", lx, ry + 8, kDimText, Font::Small);
    }
    ry += 50;
    // Where the pictures go (the end of a long path).
    std::string where = backsDir;
    while (where.size() > 20 && gfx.textWidth("Put PNG pictures in " + where, Font::Small) > w - 230)
        where = "..." + where.substr(4);
    gfx.text("Put PNG pictures in " + where, lx, ry + 8, kDimText, Font::Small);
    if (gfx.button(in, x + w - 170, ry, 140, 34, "Look again", true, false, Font::Small)) {
        backs.scan();
        backsFirst_ = -1;
        backsError_.clear();
        useBack(); // the textures were remade
    }
    if (!backsError_.empty()) {
        Font f = Font::Small;
        gfx.text(gfx.fit(backsError_, x + w - 180 - lx, f), lx, ry + 30, Color{255, 170, 130}, f); // up to Look again
    }
}

namespace {
std::unique_ptr<Match> makeMatch(const Setup& s) { return createMatch(s); }
} // namespace

void App::launchNow(const Setup& s) {
    auto m = makeMatch(s);
    if (!m) {
        message_ = "That game is not available yet.";
        return;
    }
    resumeGame(std::move(m));
}

void App::resumeGame(std::unique_ptr<Match> m) {
    settings.lastGame = m->setup().game;
    saveSettings();
    writeText(savePath(m->setup().game), saveMatch(*m));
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
        s.seats.push_back(i == 0 && !allComputer ? SeatSetup{"Player", false, 2} : SeatSetup{computerName(i), true, 2 + i % 2});
    // The rule options saved for this game (the defaults when none are).
    s.options = prefsFor(*g).options;
    auto m = createMatch(s);
    if (m) table_ = std::make_unique<TableScreen>(*this, std::move(m));
}

void App::debugTutorial(const std::string& game, int nexts) {
    if (const GameInfo* g = findGame(game); g && g->create) {
        startTutorial(*g);
        pendingNexts_ = nexts;
    }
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

// A name in its box (drawn already): a long one in a smaller font, then cut
// short; while it is typed, its end shows, with the blinking cursor.
void App::nameField(const std::string& name, bool editing, float x, float y, float w, float h) {
    Font f = Font::Normal;
    std::string shown = gfx.fit(name + (editing ? "_" : ""), w - 16, f, editing);
    if (editing && static_cast<int>(clock_ * 2) % 2 == 0) shown.back() = ' ';
    gfx.text(shown, x + 8, y + (h - gfx.lineHeight(f)) / 2, kText, f);
}

// ---- Launcher -------------------------------------------------------------------

float App::drawSeats(const GameInfo& g, GamePrefs& p, float x0, float y) {
    const float x = x0;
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
    // More than three players: two columns, filled top to bottom.
    const int cols = n > 3 ? 2 : 1, rows = (n + cols - 1) / cols;
    for (int i = 0; i < static_cast<int>(p.seats.size()); ++i) {
        SeatSetup& s = p.seats[static_cast<size_t>(i)];
        const float ry = y + static_cast<float>(i % rows) * 34;
        const float x = x0 + static_cast<float>(i / rows) * 470;
        // Name: click to edit, type, Enter to finish.
        const bool editing = editingName_ == i;
        gfx.panel(x, ry, 200, 28, editing ? Color{40, 60, 40} : Color{0, 0, 0, 90}, editing ? kGold : kPanelEdge);
        nameField(s.name, editing, x, ry, 200, 28);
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
    return y + static_cast<float>(rows) * 34;
}

void App::drawOptions(const GameInfo& g, GamePrefs& p, float x, float y, float w, float h) {
    gfx.text("Rules", x, y, kGold, Font::Normal);
    bool standard = true;
    for (size_t i = 0; i < g.options.size(); ++i) standard = standard && p.options[i] == g.options[i].def;
    if (gfx.button(in, x + 90, y - 4, 230, 28, standard ? "Standard rules" : "Reset to standard rules", !standard,
                   false, Font::Small)) {
        for (size_t i = 0; i < g.options.size(); ++i) p.options[i] = g.options[i].def;
        saveSettings();
    }
    // The box: each rule's name and help on the left (wrapped, in full), its
    // setting on the right. It scrolls with the mouse wheel when the rules
    // don't all fit.
    const float bx = x, by = y + 32, bw = w, bh = h - 32;
    gfx.panel(bx, by, bw, bh, Color{0, 0, 0, 70}, kPanelEdge);
    if (g.options.empty()) {
        gfx.text("This game has no rule options.", bx + 14, by + 12, kDimText, Font::Small);
        return;
    }
    const float btnW = 330, textW = bw - btnW - 60, pad = 10;
    auto rowHeight = [&](const OptionDef& o) {
        return std::max(34.0f, 20 + gfx.textWrapped(asciiText(o.help), 0, 0, textW, kDimText, Font::Small, false)) + 12;
    };
    float total = pad;
    for (const OptionDef& o : g.options) total += rowHeight(o);
    const float maxScroll = std::max(0.0f, total + pad - bh);
    const bool over = in.in(bx, by, bw, bh);
    if (over) optionsScroll_ -= in.wheel * 40;
    optionsScroll_ = std::clamp(optionsScroll_, 0.0f, maxScroll);

    // Clicks only count inside the box (rows scrolled out of it are hidden).
    tabletop::Input boxIn = in;
    if (!over) boxIn.click = false;
    SDL_Rect clip{static_cast<int>(bx + 1), static_cast<int>(by + 1), static_cast<int>(bw - 2), static_cast<int>(bh - 2)};
    SDL_SetRenderClipRect(gfx.sdl(), &clip);
    float ry = by + pad - optionsScroll_;
    for (size_t i = 0; i < g.options.size(); ++i) {
        const OptionDef& o = g.options[i];
        const float rh = rowHeight(o);
        if (ry + rh > by && ry < by + bh) {
            if (i > 0) gfx.fillRect(bx + 10, ry - 6, bw - 20, 1, Color{255, 255, 255, 30});
            gfx.text(asciiText(o.label), bx + 14, ry, kText, Font::Small);
            gfx.textWrapped(asciiText(o.help), bx + 14, ry + 20, textW, kDimText, Font::Small);
            // An option fixed by another one shows the fixed choice, greyed.
            const bool fixed = o.fixedBy >= 0 && p.options[static_cast<size_t>(o.fixedBy)] == o.fixedWhen;
            const int shown = fixed ? o.fixedTo : p.options[i];
            const std::string choice = asciiText(o.choices[static_cast<size_t>(shown)]);
            const bool changed = !fixed && p.options[i] != o.def;
            if (gfx.button(boxIn, bx + bw - btnW - 24, ry + 2, btnW, 30, choice, !fixed, changed, Font::Small)) {
                p.options[i] = (p.options[i] + 1) % static_cast<int>(o.choices.size());
                saveSettings();
            }
        }
        ry += rh;
    }
    SDL_SetRenderClipRect(gfx.sdl(), nullptr);
    if (maxScroll > 0) {
        // Scroll bar.
        const float th = std::max(30.0f, bh * bh / (total + pad));
        const float ty = by + (bh - th) * (optionsScroll_ / maxScroll);
        gfx.fillRect(bx + bw - 12, by + 4, 6, bh - 8, Color{255, 255, 255, 25});
        gfx.fillRect(bx + bw - 12, ty + 4, 6, th - 8, Color{200, 220, 170, 160});
        gfx.text("Scroll for more rules", x + 340, y, kDimText, Font::Small);
    }
}

void App::drawLauncher() {
    gfx.image("table", 0, 0, kScreenW, kScreenH);
    gfx.image("icon", 26, 14, 64, 64);
    gfx.text("Card Table", 100, 22, kGold, Font::Big);
    gfx.text("Classic card games", 102, 56, kDimText, Font::Small);

    const GameInfo* sel = findGame(settings.lastGame);
    if (!sel) sel = allGames()[0];

    // The game list: one page for each family, turned with the arrows,
    // the dots, or the Left and Right keys. It opens on the chosen game's
    // page; turning a page doesn't change the choice. A family too long for
    // the page scrolls with the mouse wheel; on a page that fits, the wheel
    // turns the page.
    std::vector<std::string> families;
    for (const GameInfo* g : allGames())
        if (std::find(families.begin(), families.end(), g->family) == families.end()) families.push_back(g->family);
    const int pages = static_cast<int>(families.size());
    if (listPage_ < 0 || listPage_ >= pages) {
        listPage_ = static_cast<int>(std::find(families.begin(), families.end(), sel->family) - families.begin()) % pages;
        listScroll_ = -1; // bring the chosen game into view
    }
    const float lx = 30, lw = 230, ly = 100, rowH = 32;
    const float boxTop = ly + 58, boxBottom = 640; // the rows; the count goes below
    const int before = listPage_;
    auto turn = [&](int d) {
        listPage_ = (listPage_ + d + pages) % pages;
        audio.play(kSfxClick);
    };
    if (gfx.button(in, lx, ly, 34, 30, "<", pages > 1)) listPage_ = (listPage_ + pages - 1) % pages;
    if (gfx.button(in, lx + lw - 34, ly, 34, 30, ">", pages > 1)) listPage_ = (listPage_ + 1) % pages;
    gfx.textCentered(families[static_cast<size_t>(listPage_)], lx + lw / 2, ly + 5, kGold, Font::Normal);
    // A dot for each page; the chosen game's page has a ring.
    const float dotGap = 14, dx0 = lx + lw / 2 - dotGap * static_cast<float>(pages - 1) / 2;
    for (int i = 0; i < pages; ++i) {
        const float cx = dx0 + dotGap * static_cast<float>(i);
        const bool here = i == listPage_;
        if (families[static_cast<size_t>(i)] == sel->family)
            gfx.panel(cx - 5, ly + 37, 10, 10, Color{0, 0, 0, 0}, kGold);
        gfx.fillRect(cx - 3, ly + 39, 6, 6, here ? kGold : Color{255, 255, 255, 70});
        if (in.click && in.in(cx - 6, ly + 34, 12, 16)) listPage_ = i;
    }
    std::vector<const GameInfo*> onPage;
    for (const GameInfo* g : allGames())
        if (g->family == families[static_cast<size_t>(listPage_)]) onPage.push_back(g);
    const float total = rowH * static_cast<float>(onPage.size()) - 4;
    const float maxScroll = std::max(0.0f, total - (boxBottom - boxTop));
    if (editingName_ < 0 && !showRules_) {
        if (in.wheel != 0 && in.in(lx, ly, lw, boxBottom - ly)) {
            if (maxScroll > 0 && in.in(lx, boxTop, lw, boxBottom - boxTop)) listScroll_ -= in.wheel * rowH;
            else turn(in.wheel > 0 ? -1 : 1);
        }
        if (in.key == SDLK_LEFT) turn(-1);
        if (in.key == SDLK_RIGHT) turn(1);
    }
    if (listPage_ != before) {
        listScroll_ = -1;
        onPage.clear();
        for (const GameInfo* g : allGames())
            if (g->family == families[static_cast<size_t>(listPage_)]) onPage.push_back(g);
    }
    if (listScroll_ < 0) { // a new page: show the chosen game if it is on it
        listScroll_ = 0;
        for (size_t i = 0; i < onPage.size(); ++i)
            if (onPage[i] == sel) listScroll_ = rowH * static_cast<float>(i) - (boxBottom - boxTop) / 2;
    }
    {
        const float t = rowH * static_cast<float>(onPage.size()) - 4;
        listScroll_ = std::clamp(listScroll_, 0.0f, std::max(0.0f, t - (boxBottom - boxTop)));
    }
    const bool scrolls = rowH * static_cast<float>(onPage.size()) - 4 > boxBottom - boxTop;
    const float bw = scrolls ? lw - 14 : lw; // room for the scroll bar
    tabletop::Input listIn = in;
    if (!in.in(lx, boxTop, lw, boxBottom - boxTop)) listIn.click = false;
    SDL_Rect clip{static_cast<int>(lx - 2), static_cast<int>(boxTop - 2), static_cast<int>(lw + 4),
                  static_cast<int>(boxBottom - boxTop + 4)};
    if (scrolls) SDL_SetRenderClipRect(gfx.sdl(), &clip);
    float y = boxTop - listScroll_;
    for (const GameInfo* g : onPage) {
        if (y + 28 > boxTop - 4 && y < boxBottom) {
            const std::string label = g->name + (g->create ? "" : "  (soon)");
            if (gfx.button(listIn, lx, y, bw, 28, label, true, g == sel, Font::Small)) {
                settings.lastGame = g->id;
                editingName_ = -1;
                optionsScroll_ = 0;
                saveSettings();
                sel = g;
            }
        }
        y += rowH;
    }
    if (scrolls) {
        SDL_SetRenderClipRect(gfx.sdl(), nullptr);
        const float h = boxBottom - boxTop, t = rowH * static_cast<float>(onPage.size()) - 4;
        const float th = std::max(30.0f, h * h / t);
        const float ty = boxTop + (h - th) * (listScroll_ / (t - h));
        gfx.fillRect(lx + lw - 8, boxTop, 6, h, Color{255, 255, 255, 25});
        gfx.fillRect(lx + lw - 8, ty, 6, th, Color{200, 220, 170, 160});
    }
    const int count = static_cast<int>(onPage.size());
    gfx.text(std::to_string(count) + (count == 1 ? " game" : " games") + "  -  page " + std::to_string(listPage_ + 1) +
                 " of " + std::to_string(pages) + (scrolls ? "  -  scroll" : ""),
             lx + 4, scrolls ? boxBottom + 4 : boxTop + rowH * static_cast<float>(count), kDimText, Font::Small);

    // The chosen game.
    const float px = 290, py = 14, pw = 970, ph = 642; // top in line with the title and icon
    gfx.panel(px, py, pw, ph, kPanel, kPanelEdge);
    gfx.text(sel->name, px + 24, py + 16, kGold, Font::Big);
    gfx.text(asciiText(sel->blurb), px + 24, py + 56, kText, Font::Normal);
    if (!sel->create) {
        gfx.text("Coming soon.", px + 24, py + 100, kDimText, Font::Normal);
    } else {
        GamePrefs& p = prefsFor(*sel);
        const float below = drawSeats(*sel, p, px + 24, py + 100);
        drawOptions(*sel, p, px + 24, below + 12, pw - 48, py + ph - 72 - (below + 12));
        if (gfx.button(in, px + 24, py + ph - 56, 180, 40, "How to play")) {
            showRules_ = true;
            rulesScroll_ = 0;
        }
        if (gfx.button(in, px + 214, py + ph - 56, 180, 40, "Tutorial")) startTutorial(*sel);
        gfx.text("Learn step by step, with every move explained", px + 404, py + ph - 44, kDimText, Font::Small);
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

    // Bottom row: continue (the chosen game's save), settings, quit.
    const std::string saved = sel->create ? readText(savePath(sel->id)) : std::string();
    if (!saved.empty() && gfx.button(in, 30, 672, 230, 36, "Continue " + sel->name, true, true)) {
        std::string err;
        if (auto resume = loadMatch(saved, &err)) {
            resumeGame(std::move(resume));
            return;
        }
        message_ = "The saved game could not be loaded: " + err;
    }
    if (gfx.button(in, 290, 672, 180, 36, "Settings")) openSettings();
    const std::string speed = std::string("Computer speed: ") + kSpeeds[settings.aiSpeed];
    gfx.text(speed, 486, 682, kDimText, Font::Small);
    if (gfx.button(in, kScreenW - 130, 676, 100, 30, "Quit", true, false, Font::Small)) quit_ = true;
    if (!message_.empty()) {
        // Between the speed and Quit, on two lines at most.
        const float mx = 486 + gfx.textWidth(speed, Font::Small) + 24, mw = kScreenW - 130 - 12 - mx;
        const float lh = gfx.lineHeight(Font::Small);
        std::string base = message_, msg = message_;
        while (base.size() > 4 && gfx.textWrapped(msg, 0, 0, mw, kText, Font::Small, false) > 2 * lh + 1) {
            base.pop_back();
            msg = base + "...";
        }
        const float mh = gfx.textWrapped(msg, 0, 0, mw, kText, Font::Small, false);
        gfx.textWrapped(msg, mx, 690 - mh / 2, mw, Color{255, 180, 160}, Font::Small);
    }
}

void App::frame(double dt) {
    clock_ += dt;
#ifdef CARDTABLE_TEXT_AUDIT
    if (!auditDir.empty()) auditStep();
#endif
    // --mouse: scripted mouse steps for testing, one a frame (after any wait).
    if (!mouseSteps.empty() && clock_ >= mouseWaitUntil_) {
        const MouseStep st = mouseSteps.front();
        mouseSteps.erase(mouseSteps.begin());
        if (st.kind == 'w') {
            mouseWaitUntil_ = clock_ + st.x;
        } else {
            in.mx = st.x;
            in.my = st.y;
            if (st.kind == 'd') in.click = in.down = true;
            if (st.kind == 'u') in.down = false;
        }
    }
    SDL_SetRenderDrawColor(gfx.sdl(), 10, 40, 20, 255);
    SDL_RenderClear(gfx.sdl());
    // While the Settings window is open, everything under it is drawn but
    // takes no input and (at the table) doesn't move on.
    const tabletop::Input realIn = in;
    if (showSettings_) in = tabletop::Input{};
    if (table_) {
        if (!table_->frame(showSettings_ ? 0.0 : dt) || pendingLauncher_) {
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
            CT_AUDIT_LAYER(2);
            if (sel && !rulesPanel(gfx, in, sel->name, rulesText(sel->id), rulesScroll_)) showRules_ = false;
        } else {
            drawLauncher();
        }
    }
    in = realIn;
    CT_AUDIT_LAYER(3);
    if (showSettings_) drawSettings();
    if (pendingStart_) {
        const Setup s = *pendingStart_;
        const bool tut = pendingTutorial_;
        pendingStart_.reset();
        pendingTutorial_ = false;
        if (tut) {
            auto m = createMatch(s);
            if (m) table_ = std::make_unique<TableScreen>(*this, std::move(m), true);
            if (table_) table_->autoNext = pendingNexts_;
            pendingNexts_ = 0;
        } else {
            launchNow(s);
        }
    }
    if (gfx.takeClicked()) audio.play(kSfxClick);
    audio.update();
#ifdef CARDTABLE_TEXT_AUDIT
    if (!auditDir.empty()) auditPicture();
#endif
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
