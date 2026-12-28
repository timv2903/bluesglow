// Bluesglow – what the plugin remembers for the user, apart from any project: favourite presets,
// the last value of INTERFACE, and how its window looks
//
// One small text file, settings.txt, in the folder above the presets (UserPresets.hpp):
//   interface_level=12                   0: the user does without it, no line: never asked
//   tube_glow=1                          0 off, 1 subtle, 2 strong
//   inside_rate=2                        numbers per second in "Inside the Amp": 1, 2, 5 or 30
//   window_size=125                      in percent, without the line: as the screen asks for
//   pedal_stays=ts                       stays on the board whatever preset is loaded, one line for each
//   favourite=factory/Roadhouse          one line for each, in the order in which they were added
//   favourite=user/My Lead
//
// Every change reads the file again first, so several open windows do not undo each other's
// changes. Lines this version does not know stay as they are.
#pragma once

#include "UserPresets.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace bf {

inline fs::path userSettingsFile()
{
    if (const char* d = std::getenv("BLUESGLOW_PRESET_DIR"))   // tests / portable setups: everything in one folder
        if (*d) return userPresetDir() / "settings.txt";
    return userPresetDir().parent_path() / "settings.txt";
}

class UserSettings {
public:
    // false: there is a file, but it cannot be read
    bool read()
    {
        lines_.clear();
        const fs::path file = userSettingsFile();
        std::FILE* const f = openPath(file, false);
        std::error_code ec;
        if (!f) return !fs::exists(file, ec);
        std::string line;
        while (lines_.size() < kMaxLines && readLine(f, line)) lines_.push_back(line);
        std::fclose(f);
        return true;
    }

    // value for new projects, 0: not set
    float interfaceLevel() const { return static_cast<float>(number(kInterfaceKey, 0.0, kParamInfo[kInterface].min, kParamInfo[kInterface].max)); }
    bool interfaceAnswered() const { return std::any_of(lines_.begin(), lines_.end(), [](const std::string& l) { return l.compare(0, kInterfaceKey.size(), kInterfaceKey) == 0; }); }
    bool setInterfaceLevel(float dBu, std::string& error) { return setNumber(kInterfaceKey, dBu, error); }

    int tubeGlow() const { return static_cast<int>(number(kGlowKey, 1.0, 0.0, 2.0) + 0.5); }
    bool setTubeGlow(int g, std::string& error) { return setNumber(kGlowKey, g, error); }

    // how often the numbers of the page "Inside the Amp" change, per second. Two is what a multimeter does, too
    static constexpr int kInsideFastest = 30;   // with every picture that the amp sends
    int insideRate() const
    {
        const double v = number(kInsideKey, 2.0, 1.0, kInsideFastest);
        return v < 1.5 ? 1 : v < 3.5 ? 2 : v < 15.0 ? 5 : kInsideFastest;
    }
    bool setInsideRate(int perSecond, std::string& error) { return setNumber(kInsideKey, perSecond, error); }

    // choosing an amp brings the cabinet that belongs to it
    bool cabinetFollows() const { return number(kFollowKey, 0.0, 0.0, 1.0) > 0.5; }
    bool setCabinetFollows(bool on, std::string& error) { return setNumber(kFollowKey, on ? 1.0 : 0.0, error); }

    // percent, 0: not set
    int windowSize() const
    {
        const int v = static_cast<int>(number(kSizeKey, 0.0, 0.0, 400.0) + 0.5);
        return v < 50 ? 0 : v;
    }
    bool setWindowSize(int percent, std::string& error) { return setNumber(kSizeKey, percent, error); }

    // ids of the favourite presets: "factory/<name>" or "user/<name>"
    std::vector<std::string> favourites() const { return all(kFavouriteKey); }

    bool setFavourite(const std::string& id, bool on, std::string& error) { return setLine(std::string(kFavouriteKey) + id, on, error); }

    // "ts", "comp" ...: the pedals that stay on the board
    std::vector<std::string> stayingPedals() const { return all(kStaysKey); }
    bool setStayingPedal(const std::string& pedal, bool on, std::string& error) { return setLine(std::string(kStaysKey) + pedal, on, error); }

private:
    static constexpr size_t kMaxLines = 5000;   // whatever the file contains
    static constexpr std::string_view kInterfaceKey = "interface_level=", kFavouriteKey = "favourite=", kGlowKey = "tube_glow=",
                                      kInsideKey = "inside_rate=",
                                      kSizeKey = "window_size=", kFollowKey = "cabinet_follows=", kStaysKey = "pedal_stays=";

    // the last line with this key counts; `other` if there is none or if it is not a number
    double number(std::string_view key, double other, double least, double most) const
    {
        double v = other;
        for (const std::string& l : lines_)
            if (l.compare(0, key.size(), key) == 0 && !parseNumber(l.substr(key.size()), v)) v = other;
        return std::clamp(v, least, most);
    }
    bool setNumber(std::string_view key, double v, std::string& error)
    {
        if (!readAgain(error)) return false;
        remove(key, false);
        lines_.push_back(std::string(key) + formatNumber(v));
        return write(error);
    }

    // of the keys that can have several lines
    std::vector<std::string> all(std::string_view key) const
    {
        std::vector<std::string> out;
        for (const std::string& l : lines_) {
            if (l.compare(0, key.size(), key) != 0) continue;
            const std::string v = l.substr(key.size());
            if (std::find(out.begin(), out.end(), v) == out.end()) out.push_back(v);
        }
        return out;
    }
    bool setLine(const std::string& line, bool on, std::string& error)
    {
        if (!readAgain(error)) return false;
        remove(line, true);
        if (on) lines_.push_back(line);
        return write(error);
    }

    // never write over a file that could not be read: the favourites would be gone
    bool readAgain(std::string& error)
    {
        if (read()) return true;
        error = "cannot read " + pathToUtf8(userSettingsFile());
        return false;
    }
    void remove(std::string_view start, bool whole)
    {
        lines_.erase(std::remove_if(lines_.begin(), lines_.end(), [&](const std::string& l) {
            return whole ? l == start : l.compare(0, start.size(), start) == 0;
        }), lines_.end());
    }
    bool write(std::string& error) const
    {
        std::string text;
        if (lines_.empty() || lines_[0].compare(0, 1, "#") != 0) text = "# Bluesglow settings\n";
        for (const std::string& l : lines_) text += l + "\n";
        return replaceFile(userSettingsFile(), text, error);
    }

    std::vector<std::string> lines_;
};

} // namespace bf
