// The text audit (CARDTABLE_TEXT_AUDIT builds only; see docs/text-audit.md):
// the checking renderer, and the tour of every screen that `--audit DIR`
// runs. Nothing here is in a normal build.
#ifdef CARDTABLE_TEXT_AUDIT

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <sstream>
#include <vector>

#include "ui/app.hpp"
#include "ui/gfx.hpp"
#include "ui/tablescreen.hpp"

namespace ct {

namespace {

using tabletop::Color;
using tabletop::Font;

constexpr float kTol = 3; // pixels of slack (a glyph's box is taller than its ink, a card's shadow wider than the card)

struct Box {
    SDL_FRect r;
    std::string at;
    int layer = 0;
};

// Text drawn this frame, to check at the end that no box drawn later on
// its layer covers it (a pop-up window is on a layer of its own).
struct Drawn {
    SDL_FRect t;
    std::string s, at;
    int layer;
    size_t boxesBefore;
};
std::vector<Drawn> gTexts;
int gLayer = 0;

struct Problem {
    std::string kind, at, text, boxAt, context, picture;
    SDL_FRect t{}, box{};
    float worst = 0;
    int count = 0;
    std::vector<std::string> contexts;
};

std::vector<Box> gBoxes; // this frame's boxes, in drawing order
std::string gContext;
std::map<std::string, Problem> gProblems;
std::map<std::string, Problem> gCuts; // text shortened or left out to fit (allowed; listed to look over)
bool gNew = false;
std::string gNewKey;

std::string where(const std::source_location& l) {
    std::string f = l.file_name();
    const size_t s = f.find("src/");
    const size_t b = f.find("src\\");
    const size_t cut = std::min(s, b);
    if (cut != std::string::npos) f = f.substr(cut);
    std::replace(f.begin(), f.end(), '\\', '/');
    return f + ":" + std::to_string(l.line());
}

bool contains(const SDL_FRect& r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

// How far a goes past b (0 when inside, with the slack).
float past(const SDL_FRect& a, const SDL_FRect& b) {
    return std::max({0.0f, b.x - a.x - kTol, a.x + a.w - (b.x + b.w) - kTol, b.y - a.y - kTol,
                     a.y + a.h - (b.y + b.h) - kTol});
}

void note(const std::string& kind, const std::string& at, const std::string& text, const SDL_FRect& t,
          const Box* box, float by) {
    const std::string key = kind + "|" + at;
    Problem& p = gProblems[key];
    if (p.count == 0) {
        p.kind = kind;
        p.at = at;
        p.text = text;
        p.t = t;
        p.box = box ? box->r : SDL_FRect{0, 0, kScreenW, kScreenH};
        p.boxAt = box ? box->at : "the screen";
        p.context = gContext;
        gNew = true;
        gNewKey = key;
    }
    ++p.count;
    if (by > p.worst) {
        p.worst = by;
        p.text = text;
        p.t = t;
        p.box = box ? box->r : SDL_FRect{0, 0, kScreenW, kScreenH};
        p.boxAt = box ? box->at : "the screen";
    }
    if (p.contexts.size() < 6 && std::find(p.contexts.begin(), p.contexts.end(), gContext) == p.contexts.end())
        p.contexts.push_back(gContext);
}

// Text drawn in the rectangle t, anchored at (ax, ay): it must stay inside
// the last box drawn under its anchor (or the screen), and the visible part
// is what counts when drawing is clipped.
void checkText(SDL_Renderer* r, const std::string& s, SDL_FRect t, float ax, float ay, const std::string& at) {
    if (s.find_first_not_of(' ') == std::string::npos) return;
    if (SDL_RenderClipEnabled(r)) {
        SDL_Rect c;
        SDL_GetRenderClipRect(r, &c);
        const SDL_FRect cf{static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.w),
                           static_cast<float>(c.h)};
        SDL_FRect out;
        if (!SDL_GetRectIntersectionFloat(&t, &cf, &out)) return; // all clipped away
        if (out.w != t.w || out.h != t.h) { // its box is the one under what shows
            ax = out.x + std::min(1.0f, out.w / 2);
            ay = out.y + out.h / 2;
        }
        t = out;
    }
    gTexts.push_back({t, s, at, gLayer, gBoxes.size()});
    const Box* box = nullptr;
    size_t boxAt = 0;
    for (size_t i = gBoxes.size(); i-- > 0;)
        if (contains(gBoxes[i].r, ax, ay)) {
            box = &gBoxes[i];
            boxAt = i;
            break;
        }
    const SDL_FRect screen{0, 0, kScreenW, kScreenH};
    if (float by = past(t, screen); by > 0) {
        note("off the screen", at, s, t, nullptr, by);
        return;
    }
    if (box) {
        if (float by = past(t, box->r); by > 0) {
            note("past its box", at, s, t, box, by);
            return;
        }
        // Inside its box, it must not run into another box drawn in it
        // since (a button, a card's shadow).
        for (size_t i = boxAt + 1; i < gBoxes.size(); ++i) {
            const Box& b = gBoxes[i];
            SDL_FRect o;
            if (b.layer == gLayer && SDL_GetRectIntersectionFloat(&t, &b.r, &o) && o.w > kTol && o.h > kTol) {
                note("runs into a box", at, s, t, &b, std::min(o.w, o.h));
                return;
            }
        }
        return;
    }
    // On the table itself: it must not run into a box drawn before it.
    for (const Box& b : gBoxes) {
        SDL_FRect o;
        if (b.r.w >= kScreenW - 1 && b.r.h >= kScreenH - 1) continue;
        if (SDL_GetRectIntersectionFloat(&t, &b.r, &o) && o.w > kTol && o.h > kTol) {
            note("runs into a box", at, s, t, &b, std::min(o.w, o.h));
            return;
        }
    }
}

void addBox(float x, float y, float w, float h, const std::string& at) {
    if (w < 10 || h < 10) return; // lines, dots and pegs
    gBoxes.push_back({SDL_FRect{x, y, w, h}, at, gLayer});
}

} // namespace

// ---- The checking renderer ----------------------------------------------------

void Gfx::text(const std::string& s, float x, float y, Color c, Font f, SL at) {
    const float w = textWidth(s, f), h = lineHeight(f);
    checkText(sdl(), s, SDL_FRect{x, y, w, h}, x + 1, y + h / 2, where(at));
    Renderer::text(s, x, y, c, f);
}

void Gfx::textCentered(const std::string& s, float cx, float y, Color c, Font f, SL at) {
    const float w = textWidth(s, f), h = lineHeight(f);
    checkText(sdl(), s, SDL_FRect{cx - w / 2, y, w, h}, cx, y + h / 2, where(at));
    Renderer::textCentered(s, cx, y, c, f);
}

float Gfx::textWrapped(const std::string& text, float x, float y, float w, Color c, Font f, bool draw, SL at) {
    const std::string s = breakWords(text, w, f); // as in a normal build
    if (draw) {
        // The kit's wrapping, measured line by line: the widest line and the
        // height (a single word wider than w is not broken).
        float widest = 0;
        std::istringstream in(s);
        std::string para;
        while (std::getline(in, para)) {
            std::istringstream ws(para);
            std::string word, line;
            while (ws >> word) {
                const std::string trial = line.empty() ? word : line + " " + word;
                if (!line.empty() && textWidth(trial, f) > w) {
                    widest = std::max(widest, textWidth(line, f));
                    line = word;
                } else {
                    line = trial;
                }
            }
            widest = std::max(widest, textWidth(line, f));
        }
        const float h = Renderer::textWrapped(s, x, y, w, c, f, false);
        const float lh = lineHeight(f);
        // Each line on its own would be clipped on its own; check the block
        // line by line when clipping is on, else as one.
        if (SDL_RenderClipEnabled(sdl())) {
            for (float ly = y; ly < y + h - 0.5f; ly += lh)
                checkText(sdl(), s, SDL_FRect{x, ly, widest, lh}, x + 1, ly + lh / 2, where(at));
        } else {
            checkText(sdl(), s, SDL_FRect{x, y, widest, h}, x + 1, y + lh / 2, where(at));
        }
    }
    return Renderer::textWrapped(s, x, y, w, c, f, draw);
}

void Gfx::fillRect(float x, float y, float w, float h, Color c, SL at) {
    addBox(x, y, w, h, where(at));
    Renderer::fillRect(x, y, w, h, c);
}

void Gfx::panel(float x, float y, float w, float h, Color fill, Color edge, SL at) {
    const SDL_FRect r{x, y, w, h};
    if (float by = past(r, SDL_FRect{0, 0, kScreenW, kScreenH}); by > 0) note("box off the screen", where(at), "", r, nullptr, by);
    addBox(x, y, w, h, where(at));
    Renderer::panel(x, y, w, h, fill, edge);
}

bool Gfx::button(const tabletop::Input& in, float x, float y, float w, float h, const std::string& label, bool enabled,
                 bool selected, Font f, SL at) {
    const SDL_FRect r{x, y, w, h};
    const std::string here = where(at);
    // The button itself inside the box it sits in (or the screen).
    {
        const Box* box = nullptr;
        for (auto it = gBoxes.rbegin(); it != gBoxes.rend(); ++it)
            if (contains(it->r, x + w / 2, y + h / 2)) {
                box = &*it;
                break;
            }
        const SDL_FRect screen{0, 0, kScreenW, kScreenH};
        bool clipped = false;
        if (SDL_RenderClipEnabled(sdl())) clipped = true; // scrolling lists: rows half out are fine
        if (float by = past(r, screen); by > 0 && !clipped) note("button off the screen", here, label, r, nullptr, by);
        else if (box && !clipped) {
            if (float by2 = past(r, box->r); by2 > 0) note("button past its box", here, label, r, box, by2);
        }
    }
    // The kit shrinks the font, then cuts the label with "...": say when it cuts.
    {
        const float room = w - 12;
        Font g = f;
        while (g != Font::Small && (textWidth(label, g) > room || lineHeight(g) > h))
            g = static_cast<Font>(static_cast<int>(g) - 1);
        if (textWidth(label, g) > room) note("button label cut short", here, label, r, nullptr, textWidth(label, g) - room);
        else if (lineHeight(g) > h + kTol) note("button label too tall", here, label, r, nullptr, lineHeight(g) - h);
    }
    addBox(x, y, w, h, here);
    return Renderer::button(in, x, y, w, h, label, enabled, selected, f);
}

// ---- The record -------------------------------------------------------------------

namespace audit {

void beginFrame() {
    gBoxes.clear();
    gTexts.clear();
    gLayer = 0;
}
void setLayer(int layer) { gLayer = layer; }

void endFrame() {
    for (const Drawn& d : gTexts)
        for (size_t j = d.boxesBefore; j < gBoxes.size(); ++j) {
            const Box& b = gBoxes[j];
            SDL_FRect o;
            if (b.layer != d.layer || !SDL_GetRectIntersectionFloat(&d.t, &b.r, &o) || o.w <= kTol || o.h <= kTol)
                continue;
            note("hidden under a later box", d.at, d.s, d.t, &b, std::min(o.w, o.h));
            break;
        }
    // Text over text (one drawn twice in the same place, on purpose, is fine).
    for (size_t i = 0; i < gTexts.size(); ++i)
        for (size_t j = i + 1; j < gTexts.size(); ++j) {
            const Drawn& a = gTexts[i];
            const Drawn& b = gTexts[j];
            SDL_FRect o;
            if (a.layer != b.layer || !SDL_GetRectIntersectionFloat(&a.t, &b.t, &o) || o.w <= kTol || o.h <= kTol)
                continue;
            if (a.s == b.s && std::abs(a.t.x - b.t.x) < 1 && std::abs(a.t.y - b.t.y) < 1) continue;
            const Box other{a.t, a.at + " (\"" + a.s.substr(0, 60) + "\")", a.layer};
            note("overlaps other text", b.at, b.s, b.t, &other, std::min(o.w, o.h));
        }
}

void shortened(const std::string& kind, const std::string& text) {
    Problem& p = gCuts[kind + "|" + text];
    if (p.count++ == 0) {
        p.kind = kind;
        p.text = text;
        p.context = gContext;
    }
}
void setContext(const std::string& what) { gContext = what; }
int problems() { return static_cast<int>(gProblems.size()); }

bool takeNewProblem(std::string* pictureName) {
    if (!gNew) return false;
    gNew = false;
    static int n = 0;
    char buf[32];
    std::snprintf(buf, sizeof buf, "p%03d.bmp", ++n);
    *pictureName = buf;
    auto it = gProblems.find(gNewKey);
    if (it != gProblems.end() && it->second.picture.empty()) it->second.picture = buf;
    return true;
}

void writeReport(const std::string& path) {
    std::vector<const Problem*> list;
    for (const auto& [k, p] : gProblems) list.push_back(&p);
    std::sort(list.begin(), list.end(), [](const Problem* a, const Problem* b) {
        return a->kind != b->kind ? a->kind < b->kind : a->at < b->at;
    });
    std::string out = "Card Table text audit: " + std::to_string(list.size()) + " problem(s)\n\n";
    auto rs = [](const SDL_FRect& r) {
        char b[80];
        std::snprintf(b, sizeof b, "(%.0f,%.0f %.0fx%.0f)", r.x, r.y, r.w, r.h);
        return std::string(b);
    };
    std::string cuts;
    for (const auto& [k, p] : gCuts)
        cuts += p.kind + ": \"" + p.text.substr(0, 160) + "\"  (" + std::to_string(p.count) + " times; first: " + p.context + ")\n";
    out += std::to_string(gCuts.size()) + " text(s) shortened or left out to fit (allowed; listed at the end)\n\n";
    for (const Problem* p : list) {
        char b[64];
        std::snprintf(b, sizeof b, "%.0f px", p->worst);
        out += p->kind + "  " + p->at + "  by " + b + ", seen " + std::to_string(p->count) + " times\n";
        out += "  text: \"" + p->text.substr(0, 200) + "\" " + rs(p->t) + "\n";
        out += "  box:  " + p->boxAt + " " + rs(p->box) + "\n";
        out += "  first: " + p->context + (p->picture.empty() ? "" : "  [" + p->picture + "]") + "\n";
        for (size_t i = 1; i < p->contexts.size(); ++i) out += "  also: " + p->contexts[i] + "\n";
        out += "\n";
    }
    if (!cuts.empty()) out += "Shortened or left out to fit:\n\n" + cuts;
    if (FILE* f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(out.data(), 1, out.size(), f);
        std::fclose(f);
    }
}

} // namespace audit

// ---- The tour -------------------------------------------------------------------------

namespace {
const std::string kLong = "WWWWWWWWWWWWWWWW"; // the longest, widest name allowed (16)
}

void App::auditStep() {
    audit::beginFrame();
    if (!auditBuilt_) {
        auditBuilt_ = true;
        SDL_CreateDirectory(auditDir.c_str()); // the report and pictures go here
        settings.aiSpeed = 3;
        settings.summaries = 0;
        const std::string you = auditShort ? "Player" : kLong;
        settings.playerName = you;
        settings.effects = 0; // a silent run
        audio.setVolumes(0, 0);
        std::vector<const GameInfo*> games;
        for (const GameInfo* g : allGames())
            if (g->create && (auditOnly.empty() || g->id == auditOnly)) games.push_back(g);
        const bool shortNames = auditShort;
        auto seatsFor = [shortNames](const GameInfo&, int n, int humans) {
            std::vector<SeatSetup> v;
            for (int i = 0; i < n; ++i)
                v.push_back({shortNames ? (i == 0 ? std::string("Player") : computerName(i)) : kLong, i >= humans,
                             1 + i % 3});
            return v;
        };
        // The launcher, each game's page: most seats, then fewest, the
        // rules box scrolled to its end, and the How to play panel all through.
        for (const GameInfo* g : games) {
            auditJobs_.push_back([this, g, seatsFor](int k) {
                GamePrefs& p = prefsFor(*g);
                if (k == 0) {
                    settings.lastGame = g->id;
                    listPage_ = -1;
                    optionsScroll_ = 0;
                    showRules_ = false;
                    p.seats = seatsFor(*g, g->maxSeats, 1);
                    audit::setContext(g->id + ": launcher, " + std::to_string(g->maxSeats) + " seats");
                    editingName_ = 0; // the first name being typed
                    message_ = "The saved game could not be loaded: line 4 of the save has an unknown move "
                               "'WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW' for this game.";
                }
                if (k == 1) {
                    editingName_ = -1;
                    message_.clear();
                }
                if (k == 2) optionsScroll_ = 1e6f; // the clamp stops it at the end
                if (k == 4) {
                    p.seats = seatsFor(*g, g->minSeats, 1);
                    // Every rule set to its last choice (often the longest text).
                    for (size_t i = 0; i < g->options.size(); ++i)
                        p.options[i] = static_cast<int>(g->options[i].choices.size()) - 1;
                    optionsScroll_ = 0;
                    audit::setContext(g->id + ": launcher, " + std::to_string(g->minSeats) + " seats, last choices");
                }
                if (k == 6) optionsScroll_ = 1e6f;
                if (k == 8) {
                    for (size_t i = 0; i < g->options.size(); ++i) p.options[i] = g->options[i].def;
                    showRules_ = true;
                    rulesScroll_ = 0;
                    auditLastScroll_ = -1;
                    audit::setContext(g->id + ": How to play");
                }
                if (k > 8) {
                    if (rulesScroll_ <= auditLastScroll_) { // at the end
                        showRules_ = false;
                        return true;
                    }
                    auditLastScroll_ = rulesScroll_;
                    rulesScroll_ += 400;
                }
                return k > 400;
            });
        }
        // Settings: each tab, with a long name and an unapplied change.
        auditJobs_.push_back([this, you](int k) {
            if (k == 0) {
                showSettings_ = true;
                edit_ = settings;
                edit_.playerName = you;
                edit_.aiSpeed = 0;
            }
            if (k % 2 == 0 && k / 2 < 4) {
                settingsTab_ = k / 2;
                audit::setContext("Settings, tab " + std::to_string(settingsTab_));
            }
            if (k == 5) editingName_ = 100; // Game tab: the name being typed
            if (k == 6) editingName_ = -1;
            if (k == 7) {
                backsFirst_ = std::max(0, static_cast<int>(backs.entries().size()) - 7); // the last pictures
                if (auditPictures) auditShotName_ = "settings-cards.bmp";
            }
            if (k == 8) {
                settingsTab_ = 3;
                backsError_ = "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW.png can't be read as a PNG picture.";
                audit::setContext("Settings, Cards, a picture that can't be read");
            }
            if (k == 10) {
                backsError_.clear();
                showSettings_ = false;
                return true;
            }
            return false;
        });
        // The table: every game, fewest and most seats (one person and the
        // rest computers, all with long names), played through by the
        // computers for the person too, every box shown, to the result.
        auto table = [this, seatsFor](const GameInfo* g, int n, int humans, bool lastChoices, std::uint64_t seed,
                                     int cap) {
            return [this, g, n, humans, lastChoices, seed, cap, seatsFor](int k) {
                if (k == 0) {
                    Setup s;
                    s.game = g->id;
                    s.seed = seed;
                    s.seats = seatsFor(*g, n, humans);
                    for (const OptionDef& o : g->options)
                        s.options.push_back(lastChoices ? static_cast<int>(o.choices.size()) - 1 : o.def);
                    auditBase_ = g->id + ", " + std::to_string(n) + " seats" + (lastChoices ? ", last choices" : "") +
                                 (humans > 1 ? ", " + std::to_string(humans) + " people" : "");
                    audit::setContext(auditBase_);
                    auto m = createMatch(s);
                    if (!m) return true;
                    table_ = std::make_unique<TableScreen>(*this, std::move(m));
                    table_->auditAuto = true;
                    table_->auditCap = cap;
                    auditResultShot_ = -1;
                    auditTurnShots_ = 0;
                    auditPauseShot_ = false;
                    auditPeekShot_ = false;
                    return false;
                }
                if (!table_) return true;
                const std::string phase = table_->auditPhase();
                audit::setContext(auditBase_ + ": " + phase);
                const std::string stem = g->id + "-" + std::to_string(n) + (lastChoices ? "-last" : "") +
                                         (humans > 1 ? "-hot" : "");
                if (auditPictures && k == 40) auditShotName_ = stem + ".bmp";
                // The person's first turn, and one later on; the first
                // end-of-hand box (and the hot-seat cover).
                if (auditPictures && table_->auditPersonTurn() &&
                    ((auditTurnShots_ == 0 && k >= 20) || (auditTurnShots_ == 1 && k >= auditTurnK_ + 400))) {
                    auditShotName_ = stem + "-turn" + std::to_string(++auditTurnShots_) + ".bmp";
                    auditTurnK_ = k;
                }
                if (auditPictures && !auditPauseShot_ &&
                    (phase == "end-of-hand box" || phase == "pass-the-screen cover")) {
                    auditPauseShot_ = true;
                    auditShotName_ = stem + (phase == "end-of-hand box" ? "-pause.bmp" : "-cover.bmp");
                }
                if (auditPictures && phase == "end-of-hand box, looking at the table" && !auditPeekShot_) {
                    auditPeekShot_ = true;
                    auditShotName_ = stem + "-peek.bmp";
                }
                if (auditPictures && phase == "result box" && auditResultShot_ != k - 1) {
                    if (auditResultShot_ < 0) auditShotName_ = stem + "-result.bmp";
                    auditResultShot_ = k;
                }
                return false;
            };
        };
        // Every number of players with the standard rules, then the fewest
        // with every rule at its last choice.
        for (const GameInfo* g : games) {
            for (int n = g->maxSeats; n >= g->minSeats; --n)
                auditJobs_.push_back(table(g, n, 1, false, 11 + static_cast<std::uint64_t>(n), n == g->maxSeats ? 2500 : 900));
            if (!g->options.empty()) auditJobs_.push_back(table(g, g->minSeats, 1, true, 12, 2500));
        }
        // Hot seat: two people (the "pass the screen" cover).
        for (const GameInfo* g : games)
            if (!g->solo && g->maxSeats >= 2) {
                auditJobs_.push_back(table(g, std::min(g->maxSeats, 4), 2, false, 13, 300));
                break;
            }
        // Each tutorial, every box pressed through.
        for (const GameInfo* g : games) {
            auditJobs_.push_back([this, g, you](int k) {
                if (k == 0) {
                    settings.playerName = you;
                    startTutorial(*g);
                    auditBase_ = g->id + " tutorial";
                    audit::setContext(auditBase_);
                    return false;
                }
                if (k == 2 && table_) {
                    table_->auditAuto = true;
                    table_->auditCap = 1500;
                    table_->autoNext = 1000000;
                }
                if (k > 1 && !table_) return true;
                if (table_) audit::setContext(auditBase_ + ": " + table_->auditPhase());
                if (auditPictures && table_ && (k == 30 || k == 300 || k == 900))
                    auditShotName_ = g->id + "-tutorial-" + std::to_string(k) + ".bmp";
                return k > 4000;
            });
        }
    }
    while (auditJob_ < auditJobs_.size()) {
        const bool done = auditJobs_[auditJob_](auditK_);
        if (auditK_ == 0) {
            // Where the tour is, in case it stops (and the report so far).
            if (FILE* f = std::fopen((auditDir + "/progress.txt").c_str(), "ab")) {
                std::fprintf(f, "%zu/%zu %s\n", auditJob_ + 1, auditJobs_.size(), gContext.c_str());
                std::fclose(f);
            }
            audit::writeReport(auditDir + "/report.txt");
        }
        if (done) {
            ++auditJob_;
            auditK_ = 0;
            if (table_) table_.reset();
            continue;
        }
        ++auditK_;
        return;
    }
    audit::writeReport(auditDir + "/report.txt");
    SDL_Log("Text audit: %d problem(s); see %s/report.txt", audit::problems(), auditDir.c_str());
    quit_ = true;
}

void App::auditPicture() {
    audit::endFrame();
    std::string name;
    if (!auditShotName_.empty()) { // --audit-pictures: one of each table, to look at
        if (SDL_Surface* s = SDL_RenderReadPixels(gfx.sdl(), nullptr)) {
            SDL_SaveBMP(s, (auditDir + "/" + auditShotName_).c_str());
            SDL_DestroySurface(s);
        }
        auditShotName_.clear();
    }
    if (!audit::takeNewProblem(&name)) return;
    if (SDL_Surface* s = SDL_RenderReadPixels(gfx.sdl(), nullptr)) {
        SDL_SaveBMP(s, (auditDir + "/" + name).c_str());
        SDL_DestroySurface(s);
    }
}

} // namespace ct

#endif // CARDTABLE_TEXT_AUDIT
