#include "cards/match.hpp"

#include <algorithm>
#include <sstream>

namespace ct {

std::string encodeAction(const Action& a) {
    std::ostringstream o;
    o << a.type << ' ' << a.seat << ' ' << a.args.size();
    for (int v : a.args) o << ' ' << v;
    return o.str();
}

bool decodeAction(const std::string& s, Action& out) {
    std::istringstream in(s);
    Action a;
    size_t n = 0;
    if (!(in >> a.type >> a.seat >> n) || n > 200 || a.type < 0) return false;
    a.args.resize(n);
    for (int& v : a.args)
        if (!(in >> v)) return false;
    out = a;
    return true;
}

bool Match::apply(const Action& a) {
    if (!isLegal(a)) return false;
    history_.push_back(a);
    held_.reset();
    doApply(a);
    return true;
}

std::string Match::resultText() const {
    const auto st = standings();
    if (st.empty()) return "";
    return seatName(st[0]) + " wins!";
}

std::string countOf(long long n, const std::string& one, const std::string& many) {
    return std::to_string(n) + " " + (n == 1 || n == -1 ? one : many.empty() ? one + "s" : many);
}

std::vector<ResultLine> Match::resultLines() const {
    std::vector<std::pair<std::vector<int>, std::string>> rows;
    for (int s : standings()) rows.push_back({{s}, resultScore(s)});
    return resultSides(rows);
}

std::vector<ResultLine> Match::resultSides(const std::vector<std::pair<std::vector<int>, std::string>>& sides) const {
    // First place: exactly the lines with a winner in them (winners() is
    // the game's word on who won). Below it, equal scores share a place.
    const auto won = winners();
    std::vector<ResultLine> out;
    for (size_t i = 0; i < sides.size(); ++i) {
        ResultLine l;
        const auto& seatsOf = sides[i].first;
        bool winner = false;
        for (size_t k = 0; k < seatsOf.size(); ++k) {
            l.who += (k == 0 ? "" : k + 1 == seatsOf.size() ? " and " : ", ") + seatName(seatsOf[k]);
            winner = winner || std::find(won.begin(), won.end(), seatsOf[k]) != won.end();
        }
        l.score = sides[i].second;
        if (winner) {
            l.place = 1;
        } else {
            const bool shared = i > 0 && !l.score.empty() && l.score == out.back().score && out.back().place > 1;
            l.place = shared ? out.back().place : std::max(2, static_cast<int>(i) + 1);
        }
        out.push_back(l);
    }
    return out;
}

void shuffleSlots(std::vector<Card*>& slots, tabletop::Rng& rng) {
    std::vector<Card> vals;
    vals.reserve(slots.size());
    for (Card* p : slots) vals.push_back(*p);
    rng.shuffle(vals);
    for (size_t i = 0; i < slots.size(); ++i) *slots[i] = vals[i];
}

// ---- Layout -------------------------------------------------------------------

std::vector<Rect> cardRects(const Zone& z) {
    const float cw = kCardW * z.scale, ch = kCardH * z.scale;
    std::vector<Rect> r;
    const int n = static_cast<int>(z.cards.size());
    switch (z.lay) {
    case Lay::Pile:
        for (int i = 0; i < n; ++i) r.push_back({z.x, z.y, cw, ch}); // all at the same place; top is last
        break;
    case Lay::Row: {
        const float gap = 6 * z.scale;
        for (int i = 0; i < n; ++i) r.push_back({z.x + i * (cw + gap), z.y, cw, ch});
        break;
    }
    case Lay::Fan: {
        float step = cw * 0.62f;
        if (z.w > 0 && n > 1) step = std::min(step, (z.w - cw) / (n - 1));
        if (step < 6) step = 6;
        for (int i = 0; i < n; ++i) r.push_back({z.x + i * step, z.y, cw, ch});
        break;
    }
    case Lay::Column: {
        // Face-down cards overlap more than face-up ones; squeeze to fit h.
        float up = ch * 0.28f, down = ch * 0.12f;
        if (z.h > 0 && n > 1) {
            float need = 0;
            for (int i = 0; i + 1 < n; ++i) need += z.cards[static_cast<size_t>(i)].up ? up : down;
            const float room = z.h - ch;
            if (need > room && need > 0) {
                const float f = std::max(0.2f, room / need);
                up *= f;
                down *= f;
            }
        }
        float y = z.y;
        for (int i = 0; i < n; ++i) {
            r.push_back({z.x, y, cw, ch});
            y += z.cards[static_cast<size_t>(i)].up ? up : down;
        }
        break;
    }
    }
    // Only the visible part of an overlapped card is clickable: the last card
    // is whole, earlier ones are cut at the next card (handled by hit-testing
    // from the top card down).
    return r;
}

Rect zoneRect(const Zone& z) {
    const float cw = kCardW * z.scale, ch = kCardH * z.scale;
    const auto r = cardRects(z);
    if (r.empty()) return {z.x, z.y, std::max(cw, z.lay == Lay::Fan ? z.w : 0.0f), ch};
    float x1 = z.x, y1 = z.y;
    for (const Rect& c : r) {
        x1 = std::max(x1, c.x + c.w);
        y1 = std::max(y1, c.y + c.h);
    }
    return {z.x, z.y, x1 - z.x, y1 - z.y};
}

SeatPlace seatPlace(int seat, int viewer, int seats) {
    const int rel = ((seat - viewer) % seats + seats) % seats;
    if (rel == 0) return {kScreenW / 2, 640, 0};
    // The others spread clockwise from the left, over the top, to the right.
    const int others = seats - 1;
    if (others == 1) return {kScreenW / 2, 100, 2};
    if (others == 2) return rel == 1 ? SeatPlace{150, 300, 1} : SeatPlace{kScreenW - 150, 300, 3};
    if (others == 3) {
        if (rel == 1) return {150, 320, 1};
        if (rel == 2) return {kScreenW / 2, 100, 2};
        return {kScreenW - 150, 320, 3};
    }
    // 7 others (8 seats): two seats down each side, three across the top
    // (the spread below would put two seats on one spot at each side).
    if (others >= 7) {
        // Kept above the log (bottom right, from y 440) and clear of a
        // sidebar on the left of the top row.
        if (rel == 1) return {150, 380, 1};
        if (rel == 2) return {150, 250, 1};
        if (rel == others - 1) return {kScreenW - 150, 250, 3};
        if (rel == others) return {kScreenW - 150, 380, 3};
        const float u = static_cast<float>(rel - 3) / static_cast<float>(others - 5); // 0..1 over the top row
        return {450 + 380 * u, 100, 2};
    }
    // 4 to 6 others: left side, top row, right side.
    const float t = static_cast<float>(rel - 1) / static_cast<float>(others - 1); // 0..1
    if (t < 0.2f) return {150, 380, 1};
    if (t > 0.8f) return {kScreenW - 150, 380, 3};
    // The top row keeps clear of the sidebar (x < 240) on the left.
    const float x = 330 + (kScreenW - 660) * (t - 0.2f) / 0.6f;
    return {x, 100, 2};
}

// ---- Saves --------------------------------------------------------------------

namespace {
constexpr const char* kMagic = "CARDTABLE-SAVE";
constexpr int kVersion = 1;
} // namespace

std::unique_ptr<Match> createMatch(const Setup& s) {
    const GameInfo* g = findGame(s.game);
    if (!g || !g->create) return nullptr;
    const int n = static_cast<int>(s.seats.size());
    if (n < g->minSeats || n > g->maxSeats) return nullptr;
    Setup fixed = s;
    fixed.options.resize(g->options.size(), 0);
    for (size_t i = 0; i < g->options.size(); ++i) {
        int& v = fixed.options[i];
        if (v < 0 || v >= static_cast<int>(g->options[i].choices.size())) v = g->options[i].def;
    }
    return g->create(fixed);
}

std::string saveMatch(const Match& m) {
    const Setup& s = m.setup();
    std::ostringstream o;
    o << kMagic << ' ' << kVersion << '\n';
    o << "game " << s.game << '\n';
    o << "seed " << s.seed << '\n';
    const GameInfo* g = findGame(s.game);
    o << "options " << s.options.size() << '\n';
    for (size_t i = 0; i < s.options.size(); ++i)
        o << (g && i < g->options.size() ? g->options[i].key : "opt" + std::to_string(i)) << ' ' << s.options[i]
          << '\n';
    o << "seats " << s.seats.size() << '\n';
    for (const SeatSetup& p : s.seats) o << (p.ai ? 1 : 0) << ' ' << p.level << ' ' << p.name << '\n';
    o << "actions " << m.history().size() << '\n';
    for (const Action& a : m.history()) o << encodeAction(a) << '\n';
    return o.str();
}

std::unique_ptr<Match> loadMatch(const std::string& text, std::string* error) {
    auto fail = [&](const char* why) -> std::unique_ptr<Match> {
        if (error) *error = why;
        return nullptr;
    };
    std::istringstream in(text);
    std::string word, line;
    int version = 0;
    if (!(in >> word >> version) || word != kMagic) return fail("not a Card Table save");
    if (version < 1 || version > kVersion) return fail("unsupported save version");
    Setup s;
    if (!(in >> word >> s.game) || word != "game") return fail("missing game");
    const GameInfo* g = findGame(s.game);
    if (!g || !g->create) return fail("unknown game");
    if (!(in >> word >> s.seed) || word != "seed") return fail("missing seed");
    size_t n = 0;
    if (!(in >> word >> n) || word != "options" || n > 100) return fail("missing options");
    s.options.assign(g->options.size(), 0);
    for (size_t i = 0; i < g->options.size(); ++i) s.options[i] = g->options[i].def;
    for (size_t i = 0; i < n; ++i) {
        std::string key;
        int v = 0;
        if (!(in >> key >> v)) return fail("bad options");
        for (size_t k = 0; k < g->options.size(); ++k)
            if (g->options[k].key == key) s.options[k] = v; // unknown keys (older versions) are ignored
    }
    if (!(in >> word >> n) || word != "seats" || n < 1 || n > static_cast<size_t>(kMaxSeats)) return fail("bad seats");
    for (size_t i = 0; i < n; ++i) {
        SeatSetup p;
        int ai = 0;
        if (!(in >> ai >> p.level)) return fail("bad seat");
        std::getline(in, p.name);
        if (!p.name.empty() && p.name[0] == ' ') p.name.erase(0, 1);
        while (!p.name.empty() && (p.name.back() == '\r' || p.name.back() == '\n')) p.name.pop_back();
        p.ai = ai != 0;
        s.seats.push_back(p);
    }
    size_t count = 0;
    if (!(in >> word >> count) || word != "actions") return fail("missing actions");
    std::getline(in, line);
    std::vector<Action> acts;
    for (size_t i = 0; i < count; ++i) {
        Action a;
        if (!std::getline(in, line) || !decodeAction(line, a)) return fail("truncated action list");
        acts.push_back(a);
    }
    auto m = replay(s, acts, acts.size());
    if (!m) return fail("save does not replay");
    return m;
}

std::unique_ptr<Match> replay(const Setup& s, const std::vector<Action>& actions, size_t count) {
    auto m = createMatch(s);
    if (!m) return nullptr;
    for (size_t i = 0; i < count && i < actions.size(); ++i)
        if (!m->apply(actions[i])) return nullptr;
    return m;
}

const GameInfo* findGame(const std::string& id) {
    for (const GameInfo* g : allGames())
        if (g->id == id) return g;
    return nullptr;
}

std::vector<TutorialNote> Match::tutorialTour(int) const {
    return {{"Your cards are at the bottom of the screen. The other players sit around the table.", kPointNothing},
            {"The line at the top always says what happens now.", kPointPrompt}};
}

std::string Match::tutorialHelp(int seat) const { return scene(seat, {}).prompt; }

} // namespace ct
