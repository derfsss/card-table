#include "ui/cardbacks.hpp"

#include <algorithm>
#include <cmath>

#include "tabletop/ui/qoi.hpp"

namespace ct {

namespace {

const char* const kReadme =
    "Card Table: your own card backs\n"
    "\n"
    "Put pictures here as PNG files, then choose them in Settings, Cards\n"
    "(press \"Look again\" if Card Table is already running).\n"
    "\n"
    "Any size works; a picture about 256 x 368 pixels, or larger in the\n"
    "same shape, looks best. In Settings you can choose how it fits the\n"
    "card: Fill (covers the back, trimming the edges), Stretch (the whole\n"
    "picture squeezed to the card's shape), Whole picture (all of it,\n"
    "with plain bands at the sides or ends) or Borderless (covers the whole\n"
    "card to its rounded edge, without the cream edge and gold frame: best\n"
    "for a picture that is already a card back).\n";

// The panel inside the cream edge, in the 144 x 200 card art's pixels
// (as tools/art/make_cards.py draws it).
constexpr float kArtW = 144;
constexpr float kPanelX0 = 8, kPanelY0 = 8, kPanelX1 = 136, kPanelY1 = 192, kPanelR = 7;
constexpr float kInset = 5, kInsetR = 5;
constexpr float kEdge = 2, kEdgeR = 10; // every card's thin grey edge (borderless pictures)
const Uint8 kGoldR = 214, kGoldG = 180, kGoldB = 90;
const Uint8 kBandR = 22, kBandG = 34, kBandB = 28; // around a whole picture

// Distance from a point to a rounded rectangle's edge (negative inside).
float roundedDist(float px, float py, float x0, float y0, float x1, float y1, float r) {
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    const float qx = std::abs(px - cx) - ((x1 - x0) / 2 - r);
    const float qy = std::abs(py - cy) - ((y1 - y0) / 2 - r);
    const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}
// How much of a pixel at that distance is inside.
float cover(float d) { return std::clamp(0.5f - d, 0.0f, 1.0f); }

struct Picture {
    const Uint8* px = nullptr;
    int w = 0, h = 0, pitch = 0;
    // The colour at (x, y) in picture pixels, over the band colour; fx, fy
    // are how many picture pixels one card pixel covers (averaged when > 1).
    void sample(float x, float y, float fx, float fy, float out[3]) const {
        float acc[3] = {0, 0, 0};
        const int nx = std::clamp(static_cast<int>(std::ceil(fx)), 1, 8);
        const int ny = std::clamp(static_cast<int>(std::ceil(fy)), 1, 8);
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                const float sx = x - fx / 2 + fx * (static_cast<float>(i) + 0.5f) / static_cast<float>(nx);
                const float sy = y - fy / 2 + fy * (static_cast<float>(j) + 0.5f) / static_cast<float>(ny);
                float c[3];
                bilinear(sx, sy, c);
                for (int k = 0; k < 3; ++k) acc[k] += c[k];
            }
        for (int k = 0; k < 3; ++k) out[k] = acc[k] / static_cast<float>(nx * ny);
    }
    void bilinear(float x, float y, float out[3]) const {
        x = std::clamp(x - 0.5f, 0.0f, static_cast<float>(w - 1));
        y = std::clamp(y - 0.5f, 0.0f, static_cast<float>(h - 1));
        const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
        const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
        const float ax = x - static_cast<float>(x0), ay = y - static_cast<float>(y0);
        float c00[3], c10[3], c01[3], c11[3];
        at(x0, y0, c00);
        at(x1, y0, c10);
        at(x0, y1, c01);
        at(x1, y1, c11);
        for (int k = 0; k < 3; ++k)
            out[k] = (c00[k] * (1 - ax) + c10[k] * ax) * (1 - ay) + (c01[k] * (1 - ax) + c11[k] * ax) * ay;
    }
    // One pixel, see-through parts shown over the band colour.
    void at(int x, int y, float out[3]) const {
        const Uint8* p = px + static_cast<size_t>(y) * static_cast<size_t>(pitch) + static_cast<size_t>(x) * 4;
        const float a = static_cast<float>(p[3]) / 255.0f;
        out[0] = p[0] * a + kBandR * (1 - a);
        out[1] = p[1] * a + kBandG * (1 - a);
        out[2] = p[2] * a + kBandB * (1 - a);
    }
};

} // namespace

void CardBacks::init(tabletop::Renderer& gfx, const std::string& assetRoot, const std::string& folder) {
    gfx_ = &gfx;
    assetRoot_ = assetRoot;
    folder_ = folder;
    const std::string readme = folder_ + "readme.txt";
    if (!folder_.empty() && SDL_GetPathInfo(readme.c_str(), nullptr) == false)
        SDL_SaveFile(readme.c_str(), kReadme, SDL_strlen(kReadme));
    // The blue back gives a picture its cream edge and rounded corners.
    size_t size = 0;
    if (void* data = SDL_LoadFile((assetRoot_ + "card_back.qoi").c_str(), &size)) {
        if (!tabletop::qoiDecode(static_cast<const std::uint8_t*>(data), size, baseW_, baseH_, base_)) base_.clear();
        SDL_free(data);
    }
    scan();
}

void CardBacks::scan() {
    entries_ = {{"blue", "Blue", false}, {"red", "Red", false}};
    for (const char* c : {"black", "blue", "green", "orange", "purple", "red"})
        entries_.push_back({std::string("ornate_") + c, std::string("Ornate ") + c, false});
    for (auto& [key, t] : made_) SDL_DestroyTexture(t);
    made_.clear();
    failed_.clear();
    if (folder_.empty()) return;
    int count = 0;
    char** found = SDL_GlobDirectory(folder_.c_str(), "*.png", SDL_GLOB_CASEINSENSITIVE, &count);
    std::vector<std::string> files;
    for (int i = 0; found && i < count; ++i) files.emplace_back(found[i]);
    SDL_free(found);
    std::sort(files.begin(), files.end());
    for (const std::string& f : files) {
        std::string name = f.substr(0, f.size() - 4);
        if (name.size() > 12) name = name.substr(0, 11) + "~";
        entries_.push_back({f, name, true});
    }
}

bool CardBacks::has(const std::string& id) const {
    return std::any_of(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.id == id; });
}

SDL_Texture* CardBacks::texture(const std::string& id, int fit) {
    if (!gfx_) return nullptr;
    if (id == "red") return gfx_->tex("card_back_red");
    if (id.rfind("ornate_", 0) == 0 && has(id)) return gfx_->tex("card_back_" + id);
    if (id == "blue" || id.empty() || !has(id)) return gfx_->tex("card_back");
    fit = std::clamp(fit, 0, kFitCount - 1);
    const std::string key = std::to_string(fit) + "|" + id;
    auto it = made_.find(key);
    if (it != made_.end()) return it->second;
    SDL_Texture* t = makePicture(id, fit);
    made_[key] = t;
    return t;
}

SDL_Texture* CardBacks::makePicture(const std::string& file, int fit) {
    if (base_.empty()) return nullptr;
    auto bad = failed_.find(file);
    if (bad != failed_.end()) {
        lastError = bad->second;
        return nullptr;
    }
#if SDL_VERSION_ATLEAST(3, 4, 0)
    SDL_Surface* loaded = SDL_LoadPNG((folder_ + file).c_str());
#else
    // SDL reads PNG files from 3.4 on (Windows builds bring their own SDL
    // 3.4; some Linux systems still have 3.2).
    SDL_Surface* loaded = nullptr;
    lastError = "Pictures need SDL 3.4 or newer; this copy of Card Table uses an older SDL.";
    failed_[file] = lastError;
    return nullptr;
#endif
    SDL_Surface* rgba = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (loaded) SDL_DestroySurface(loaded);
    if (!rgba || rgba->w < 1 || rgba->h < 1) {
        if (rgba) SDL_DestroySurface(rgba);
        lastError = file + " can't be read as a PNG picture.";
        failed_[file] = lastError;
        return nullptr;
    }
    Picture pic{static_cast<const Uint8*>(rgba->pixels), rgba->w, rgba->h, rgba->pitch};

    const float k = static_cast<float>(baseW_) / kArtW; // art pixels per 144-wide unit
    // Framed: the panel inside the cream edge. Borderless: the whole card
    // inside its thin grey edge.
    const bool frame = fit != kFitBorderless;
    const float x0 = (frame ? kPanelX0 : kEdge) * k, y0 = (frame ? kPanelY0 : kEdge) * k;
    const float x1 = (frame ? kPanelX1 : kArtW - kEdge) * k;
    const float y1 = (frame ? kPanelY1 : static_cast<float>(baseH_) / k - kEdge) * k;
    const float r = (frame ? kPanelR : kEdgeR) * k;
    const float pw = x1 - x0, ph = y1 - y0;
    const float iw = static_cast<float>(pic.w), ih = static_cast<float>(pic.h);
    // Picture pixels per card pixel, and where the picture's corner sits.
    float sx = 1, sy = 1, ox = 0, oy = 0;
    if (fit == kFitStretch) {
        sx = pw / iw;
        sy = ph / ih;
    } else {
        const float s = fit == kFitWhole ? std::min(pw / iw, ph / ih) : std::max(pw / iw, ph / ih);
        sx = sy = s;
        ox = (pw - iw * s) / 2;
        oy = (ph - ih * s) / 2;
    }

    std::vector<std::uint8_t> out = base_;
    for (int y = 0; y < baseH_; ++y)
        for (int x = 0; x < baseW_; ++x) {
            const float cx = static_cast<float>(x) + 0.5f, cy = static_cast<float>(y) + 0.5f;
            const float d = roundedDist(cx, cy, x0, y0, x1, y1, r);
            const float inside = cover(d);
            if (inside <= 0) continue;
            float c[3] = {kBandR, kBandG, kBandB};
            const float u = (cx - x0 - ox) / sx, v = (cy - y0 - oy) / sy;
            if (u >= 0 && v >= 0 && u < iw && v < ih) pic.sample(u, v, 1 / sx, 1 / sy, c);
            // The gold frame of the built-in backs: a line on the panel's edge
            // and a thin one just inside it.
            const float ring1 = inside - cover(d + 2 * k);
            const float d2 = roundedDist(cx, cy, x0 + kInset * k, y0 + kInset * k, x1 - kInset * k, y1 - kInset * k,
                                         kInsetR * k);
            const float ring2 = cover(d2) - cover(d2 + 1 * k);
            const float gold = frame ? std::clamp(ring1 + ring2, 0.0f, 1.0f) : 0.0f;
            const float gc[3] = {kGoldR, kGoldG, kGoldB};
            std::uint8_t* o = &out[(static_cast<size_t>(y) * static_cast<size_t>(baseW_) + static_cast<size_t>(x)) * 4];
            for (int ch = 0; ch < 3; ++ch) {
                const float pc = c[ch] * (1 - gold) + gc[ch] * gold;
                o[ch] = static_cast<std::uint8_t>(std::lround(o[ch] * (1 - inside) + pc * inside));
            }
        }
    SDL_DestroySurface(rgba);

    SDL_Texture* t = nullptr;
    if (SDL_Surface* s = SDL_CreateSurfaceFrom(baseW_, baseH_, SDL_PIXELFORMAT_RGBA32, out.data(), baseW_ * 4)) {
        t = SDL_CreateTextureFromSurface(gfx_->sdl(), s);
        SDL_DestroySurface(s);
    }
    if (t) SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    return t;
}

} // namespace ct
