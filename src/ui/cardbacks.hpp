// Card backs: the built-in ones (blue, red, and six ornate backs by jeffshee,
// CC BY 3.0), and PNG pictures the player puts in the "cardbacks" folder. A
// picture is made into a card back in one of four fits: inside the card's
// cream edge and gold frame (fill, stretch, whole picture), or borderless.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "tabletop/ui/render.hpp"

namespace ct {

// How a picture fills the back: cover it (trimming the overflow), stretch to
// its shape, show the whole picture with plain bands around it, or cover the
// whole card to its rounded edge with no frame (for ready-made card backs).
enum BackFit { kFitFill = 0, kFitStretch = 1, kFitWhole = 2, kFitBorderless = 3 };
constexpr int kFitCount = 4;
inline const char* const kFitNames[] = {"Fill", "Stretch", "Whole picture", "Borderless"};

class CardBacks {
public:
    // assetRoot ends with '/'; folder is where the pictures go (created by the
    // caller). Writes a short readme there when it has none.
    void init(tabletop::Renderer& gfx, const std::string& assetRoot, const std::string& folder);
    // Looks in the folder again for PNG files.
    void scan();
    const std::string& folder() const { return folder_; }

    struct Entry {
        std::string id;   // "blue", "red", "ornate_<colour>", or the picture's file name
        std::string name; // shown under it
        bool picture = false;
    };
    const std::vector<Entry>& entries() const { return entries_; }
    bool has(const std::string& id) const;
    // The back's texture (nullptr when a picture can't be read).
    SDL_Texture* texture(const std::string& id, int fit);
    // Why the last picture failed, for the Settings window.
    std::string lastError;

private:
    SDL_Texture* makePicture(const std::string& file, int fit);
    tabletop::Renderer* gfx_ = nullptr;
    std::string assetRoot_, folder_;
    std::vector<Entry> entries_;
    std::map<std::string, SDL_Texture*> made_; // "fit|file"
    std::map<std::string, std::string> failed_; // file -> why
    std::vector<std::uint8_t> base_;             // the blue back's pixels (edge and corners)
    int baseW_ = 0, baseH_ = 0;
};

} // namespace ct
