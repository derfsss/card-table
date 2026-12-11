// Card Table's text fitting (gfx.hpp).
#include "ui/gfx.hpp"

#include <sstream>

namespace ct {

using tabletop::Font;

std::string Gfx::fit(const std::string& s, float maxW, Font& f, bool keepEnd) const {
    while (f != Font::Small && textWidth(s, f) > maxW) f = static_cast<Font>(static_cast<int>(f) - 1);
    if (textWidth(s, f) <= maxW) return s;
    CT_AUDIT_SHORTENED("cut with ...", s);
    std::string t = s;
    if (keepEnd) {
        while (!t.empty() && textWidth("..." + t, f) > maxW) t.erase(0, 1);
        return "..." + t;
    }
    while (!t.empty() && textWidth(t + "...", f) > maxW) t.pop_back();
    while (!t.empty() && t.back() == ' ') t.pop_back();
    return t + "...";
}

std::string Gfx::breakWords(const std::string& s, float w, Font f) const {
    if (w <= 0 || textWidth(s, f) <= w) return s; // the usual case: nothing to do
    std::string out, word;
    auto flushWord = [&] {
        // A word too wide for the column goes in pieces, each as long as fits.
        while (textWidth(word, f) > w && word.size() > 1) {
            size_t n = 1;
            while (n < word.size() && textWidth(word.substr(0, n + 1), f) <= w) ++n;
            out += word.substr(0, n) + " ";
            word.erase(0, n);
        }
        out += word;
        word.clear();
    };
    for (char c : s) {
        if (c == ' ' || c == '\n') {
            flushWord();
            out += c;
        } else {
            word += c;
        }
    }
    flushWord();
    return out;
}

} // namespace ct
