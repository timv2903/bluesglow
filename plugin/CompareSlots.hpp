// Bluesglow – A/B compare: two complete sounds, one of them playing.
//
// The slot that is not playing is kept as text in the project (state "compare"), in the
// format of the preset files, so that it is still there when the window is opened again.
#pragma once

#include "UserPresets.hpp"

#include <string>

namespace bf {

struct CompareSlot {
    bool used = false;
    AmpParams params;      // the global settings in it have no meaning
    std::string preset;    // "factory/<name>", "user/<name>" or empty
    std::string irFile;
};

// active: the slot that is playing (0 = A, 1 = B), other: the one that is not
inline std::string compareText(int active, const CompareSlot& other)
{
    std::string text = active == 1 ? "active=B\n" : "active=A\n";
    if (other.used)
        text += "preset=" + other.preset + "\nir_file=" + other.irFile + "\n" + settingsText(other.params);
    return text;
}

// empty or unreadable text: A is playing, B is still unused
inline void readCompareText(const std::string& text, int& active, CompareSlot& other)
{
    active = 0;
    other = CompareSlot();
    setScales(other.params, 1);   // since 9.0 the text says so itself if they are others
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "active") active = val == "B" ? 1 : 0;
        else if (key == "preset") other.preset = val;
        else if (key == "ir_file") other.irFile = val;
        else if (readSetting(key, val, other.params)) other.used = true;
    }
    if (other.used) convertScales(other.params);
    else active = 0;
}

} // namespace bf
