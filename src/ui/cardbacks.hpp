// Card backs: the built-in blue and red, and PNG pictures the player puts in
// the "cardbacks" folder. A picture is made into a card back (the card's
// cream edge, rounded corners and gold frame around it) in one of three fits.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "tabletop/ui/render.hpp"

namespace ct {

// How a picture fills the back: cover it (trimming the overflow), stretch to
// its shape, or show the whole picture with plain bands around it.
enum BackFit { kFitFill = 0, kFitStretch = 1, kFitWhole = 2 };
inline const char* const kFitNames[] = {"Fill", "Stretch", "Whole picture"};

class CardBacks {
public:
    // assetRoot ends with '/'; folder is where the pictures go (created by the
    // caller). Writes a short readme there when it has none.
    void init(tabletop::Renderer& gfx, const std::string& assetRoot, const std::string& folder);
    // Looks in the folder again for PNG files.
    void scan();
    const std::string& folder() const { return folder_; }

    struct Entry {
        std::string id;   // "blue", "red", or the picture's file name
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
