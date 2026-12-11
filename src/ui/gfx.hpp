// The renderer Card Table draws with: the kit's Renderer, with wrapping that
// never lets a word run past its column and a helper that fits one line
// into a width. In the text-audit build (CARDTABLE_TEXT_AUDIT, see
// docs/text-audit.md) it also notes every panel, filled box and button
// drawn in a frame, and reports any text that goes past the box it starts
// in or off the screen, with the line of code that drew it.
#pragma once
#include <string>

#include "tabletop/ui/render.hpp"

#ifdef CARDTABLE_TEXT_AUDIT
#include <source_location>
#endif

namespace ct {

class Gfx : public tabletop::Renderer {
    using Color = tabletop::Color;
    using Font = tabletop::Font;

public:
    // One line in at most maxW: a smaller font (down to f's smallest
    // allowed, Small), then cut short with "..." at the end (or, keepEnd, at
    // the start: a name being typed shows its end). f becomes the font used.
    std::string fit(const std::string& s, float maxW, Font& f, bool keepEnd = false) const;
    // s with every word wider than w split into pieces that fit (a long name
    // in a narrow column), so wrapping never goes past w.
    std::string breakWords(const std::string& s, float w, Font f) const;

#ifndef CARDTABLE_TEXT_AUDIT
    // Word-wraps into width w; returns the height used.
    float textWrapped(const std::string& s, float x, float y, float w, Color c, Font f = Font::Small, bool draw = true) {
        return Renderer::textWrapped(breakWords(s, w, f), x, y, w, c, f, draw);
    }
#else
    using SL = std::source_location;
    void text(const std::string& s, float x, float y, Color c, Font f = Font::Normal, SL at = SL::current());
    void textCentered(const std::string& s, float cx, float y, Color c, Font f = Font::Normal, SL at = SL::current());
    float textWrapped(const std::string& s, float x, float y, float w, Color c, Font f = Font::Small, bool draw = true,
                      SL at = SL::current());
    void fillRect(float x, float y, float w, float h, Color c, SL at = SL::current());
    void panel(float x, float y, float w, float h, Color fill, Color edge, SL at = SL::current());
    bool button(const tabletop::Input& in, float x, float y, float w, float h, const std::string& label,
                bool enabled = true, bool selected = false, Font f = Font::Normal, SL at = SL::current());
#endif
};

#ifdef CARDTABLE_TEXT_AUDIT
// The audit's record (textaudit.cpp).
namespace audit {
void beginFrame();
void endFrame(); // checks what boxes drawn later covered
void setLayer(int layer); // 0 the table, 1 the tutorial box, 2 pop-ups, 3 Settings
// Text shortened or left out to fit: allowed, but listed in the report.
void shortened(const std::string& kind, const std::string& text);
void setContext(const std::string& what); // e.g. "hearts, 4 seats: end-of-hand box"
// True once after a frame in which a new problem was found (save a picture).
bool takeNewProblem(std::string* pictureName);
void writeReport(const std::string& path);
int problems();
} // namespace audit
#define CT_AUDIT_LAYER(n) ::ct::audit::setLayer(n)
#define CT_AUDIT_SHORTENED(kind, text) ::ct::audit::shortened(kind, text)
#else
#define CT_AUDIT_LAYER(n) ((void)0)
#define CT_AUDIT_SHORTENED(kind, text) ((void)0)
#endif

} // namespace ct
