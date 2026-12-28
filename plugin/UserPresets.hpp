// Bluesglow – user presets
//
// Stored as small text files ("symbol=value" per line, *.bfpreset) in
//   Linux:   $XDG_CONFIG_HOME/Bluesglow/presets  (default ~/.config/Bluesglow/presets)
//   Windows: %APPDATA%\Bluesglow\presets
//   macOS:   ~/Library/Application Support/Bluesglow/presets
// The files can be copied between computers and shared. Numbers are written
// and parsed without the C locale functions, so a German (comma) locale in the
// host can never break them. Global settings (input, gate, quality, tuner) are
// not part of a preset. Unknown keys are ignored and missing ones take their
// default value, so presets stay compatible with future versions.
#pragma once

#include "OldProjects.hpp"
#include "Params.hpp"
#include "Presets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace bf {

namespace fs = std::filesystem;

struct UserPreset {
    std::string name;
    fs::path file;
};

inline std::string pathToUtf8(const fs::path& p)
{
    const auto u = p.u8string();   // std::string in C++17, std::u8string in C++20
    return std::string(u.begin(), u.end());
}

inline fs::path utf8ToPath(const std::string& s)
{
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(s.begin(), s.end()));
#else
    return fs::u8path(s);
#endif
}

// FILE* I/O: std::fstream of MinGW cannot open non-ASCII paths on Windows
inline std::FILE* openPath(const fs::path& p, bool write)
{
#ifdef _WIN32
    return _wfopen(p.c_str(), write ? L"wb" : L"rb");
#else
    return std::fopen(p.c_str(), write ? "wb" : "rb");
#endif
}

inline bool readLine(std::FILE* f, std::string& line)
{
    line.clear();
    int c;
    bool any = false;
    while ((c = std::fgetc(f)) != EOF) {
        any = true;
        if (c == '\n') break;
        if (line.size() < 4096) line.push_back(static_cast<char>(c));
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return any;
}

// the folder of a program for the files of the user, for example ~/.config/<name>
inline fs::path userFolder(const char* name)
{
#ifdef _WIN32
    if (const wchar_t* a = _wgetenv(L"APPDATA"))
        if (*a) return fs::path(a) / name;
    if (const wchar_t* u = _wgetenv(L"USERPROFILE"))
        if (*u) return fs::path(u) / L"AppData" / L"Roaming" / name;
    return fs::path(name);
#elif defined(__APPLE__)
    const char* h = std::getenv("HOME");
    return fs::path(h ? h : ".") / "Library" / "Application Support" / name;
#else
    if (const char* x = std::getenv("XDG_CONFIG_HOME"))
        if (*x == '/') return fs::path(x) / name;
    const char* h = std::getenv("HOME");
    return fs::path(h ? h : ".") / ".config" / name;
#endif
}

inline fs::path userPresetDir()
{
    if (const char* d = std::getenv("BLUESGLOW_PRESET_DIR"))   // tests / portable setups
        if (*d) return utf8ToPath(d);
    return userFolder("Bluesglow") / "presets";
}

// Copies the presets and the settings of the user from one folder to another that does not exist yet. The old
// folder stays as it is. The new one appears all at once, so two windows that open at the same time cannot
// disturb each other. A file that cannot be read is left out.
inline bool takeOverUserFiles(const fs::path& from, const fs::path& to)
{
    std::error_code ec;
    if (fs::exists(to, ec) || ec || !fs::is_directory(from, ec)) return false;
    fs::path half = to;
    half += "." + std::to_string(std::random_device()()) + ".tmp";
    bool done = fs::create_directories(half / "presets", ec);
    if (done) {
        fs::copy_file(from / "settings.txt", half / "settings.txt", ec);
        fs::directory_iterator it(from / "presets", ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            std::error_code ec2;
            if (it->path().extension() == ".bfpreset") fs::copy_file(it->path(), half / "presets" / it->path().filename(), ec2);
        }
        fs::rename(half, to, ec);
        done = !ec;
    }
    if (!done) fs::remove_all(half, ec);
    return done;
}

// up to 13.0.0 the plugin was called Bluesface: its presets, favourites and settings are taken over once
inline void takeOverFromBluesface()
{
    if (const char* d = std::getenv("BLUESGLOW_PRESET_DIR"))
        if (*d) return;
    takeOverUserFiles(userFolder("Bluesface"), userFolder("Bluesglow"));
}

// a name that is safe as a file name on every system (UTF-8 is kept)
inline std::string sanitizePresetName(const std::string& in)
{
    std::string out;
    for (unsigned char c : in) {
        if (c < 0x20 || c == 0x7F || std::strchr("/\\:*?\"<>|", c) != nullptr)
            continue;
        if (c == ' ' && !out.empty() && out.back() == ' ')
            continue;   // "A / B" -> "A B", not "A  B"
        out.push_back(static_cast<char>(c));
    }
    // trim spaces and dots (Windows does not allow trailing dots)
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    size_t start = 0;
    while (start < out.size() && out[start] == ' ') ++start;
    out.erase(0, start);
    // at most 40 bytes, without cutting a UTF-8 sequence
    if (out.size() > 40) {
        size_t n = 40;
        while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0) == 0x80) --n;
        out.resize(n);
        while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    }
    return out;
}

inline std::string formatNumber(double v)
{
    long long q = std::llround(v * 1e6);
    std::string s;
    if (q < 0) { s.push_back('-'); q = -q; }
    s += std::to_string(q / 1000000);
    std::string frac = std::to_string(q % 1000000);
    frac.insert(0, 6 - frac.size(), '0');
    while (!frac.empty() && frac.back() == '0') frac.pop_back();
    if (!frac.empty()) { s.push_back('.'); s += frac; }
    return s;
}

inline bool parseNumber(const std::string& s, double& out)
{
    size_t i = 0;
    while (i < s.size() && s[i] == ' ') ++i;
    bool neg = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; ++i; }
    double v = 0.0;
    bool digits = false;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') { v = v * 10.0 + (s[i] - '0'); ++i; digits = true; }
    if (i < s.size() && (s[i] == '.' || s[i] == ',')) {
        ++i;
        double scale = 0.1;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') { v += (s[i] - '0') * scale; scale *= 0.1; ++i; digits = true; }
    }
    while (i < s.size() && (s[i] == ' ' || s[i] == '\r')) ++i;
    if (!digits || i != s.size())
        return false;
    out = neg ? -v : v;
    return true;
}

inline std::vector<UserPreset> listUserPresets()
{
    std::vector<UserPreset> list;
    std::error_code ec;
    const fs::path dir = userPresetDir();
    fs::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        if (p.extension() != ".bfpreset")
            continue;
        std::error_code ec2;
        if (!fs::is_regular_file(p, ec2))
            continue;
        std::string name = pathToUtf8(p.stem());
        if (std::FILE* f = openPath(p, false)) {
            std::string line;
            for (int n = 0; n < 4 && readLine(f, line); ++n) {
                if (line.compare(0, 5, "name=") == 0) {
                    const std::string nm = sanitizePresetName(line.substr(5));
                    if (!nm.empty()) name = nm;
                    break;
                }
            }
            std::fclose(f);
        }
        list.push_back({ name, p });
    }
    std::sort(list.begin(), list.end(), [](const UserPreset& a, const UserPreset& b) {
        std::string x = a.name, y = b.name;
        for (char& c : x) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        for (char& c : y) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return x < y;
    });
    return list;
}

inline fs::path userPresetFile(const std::string& sanitizedName)
{
    return userPresetDir() / utf8ToPath(sanitizedName + ".bfpreset");
}

// would saving under this name replace a preset? The file system decides:
// on Windows "blues" and "Blues" are the same file
inline bool userPresetFileExists(const std::string& rawName)
{
    const std::string name = sanitizePresetName(rawName);
    std::error_code ec;
    return !name.empty() && fs::exists(userPresetFile(name), ec);
}

// a sound as text: one "symbol=value" per line, without the global settings
inline std::string settingsText(const AmpParams& p)
{
    std::string text;
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
        if (!isGlobalParam(i)) text += std::string(kParamInfo[i].symbol) + "=" + formatNumber(p[i]) + "\n";
    return text;
}

// takes over one such line; false if it is none (or not a number)
inline bool readSetting(const std::string& key, const std::string& val, AmpParams& p)
{
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
        if (isGlobalParam(i) || key != kParamInfo[i].symbol) continue;
        double v;
        if (!parseNumber(val, v)) return false;
        const ParamInfo& info = kParamInfo[i];
        p[i] = static_cast<float>(std::clamp(v, static_cast<double>(info.min), static_cast<double>(info.max)));
        return true;
    }
    return false;
}

// writes a file as a whole, with its folder. Atomic: a crash never leaves half of it
inline bool replaceFile(const fs::path& file, const std::string& text, std::string& error)
{
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    if (ec) { error = "cannot create " + pathToUtf8(file.parent_path()); return false; }
    fs::path tmp = file;
    tmp += ".tmp";
    std::FILE* f = openPath(tmp, true);
    if (!f) { error = "cannot write " + pathToUtf8(file); return false; }
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (std::fclose(f) != 0 || !ok) { error = "write error (disk full?)"; fs::remove(tmp, ec); return false; }
    fs::rename(tmp, file, ec);
    if (ec) {
        fs::remove(file, ec);
        fs::rename(tmp, file, ec);
        if (ec) { error = "cannot write " + pathToUtf8(file); return false; }
    }
    return true;
}

// writes <dir>/<name>.bfpreset (replaces a preset with the same name). Version 7: the knobs have the scales of 9.0,
// version 8: those of 13.0 (OldProjects.hpp)
inline bool saveUserPreset(const std::string& rawName, const AmpParams& p, const std::string& irFile,
                           fs::path& written, std::string& error)
{
    const std::string name = sanitizePresetName(rawName);
    if (name.empty()) { error = "empty name"; return false; }
    const fs::path file = userPresetFile(name);
    AmpParams q = p;
    convertScales(q);
    std::string text = "# Bluesglow preset\nname=" + name + "\nversion=8\n" + settingsText(q);
    if (!irFile.empty())
        text += "ir_file=" + irFile + "\n";
    if (!replaceFile(file, text, error)) return false;
    written = file;
    return true;
}

// loads into `p` (which starts at the defaults; global settings are kept from `p`)
inline bool loadUserPreset(const fs::path& file, AmpParams& p, std::string& name, std::string& irFile)
{
    std::FILE* f = openPath(file, false);
    if (!f)
        return false;
    const AmpParams old = p;
    p = AmpParams();
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
        if (isGlobalParam(i)) p[i] = old[i];
    name = pathToUtf8(file.stem());
    irFile.clear();
    std::string line;
    int known = 0;
    int version = 0;
    while (readLine(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "name") { const std::string n = sanitizePresetName(val); if (!n.empty()) name = n; continue; }
        if (key == "ir_file") { irFile = val; continue; }
        if (key == "version") { version = std::atoi(val.c_str()); continue; }
        known += readSetting(key, val, p);
    }
    std::fclose(f);
    setScales(p, version < 7 ? 1 : (version < 8 ? 2 : kScalesNow));
    convertScales(p);
    if (version < 8) setPedalOrder(p, usedPedals(p));   // up to 12.0 all pedals stood on the board, used or not
    return known > 0;
}

inline bool deleteUserPreset(const fs::path& file)
{
    std::error_code ec;
    return fs::remove(file, ec) && !ec;
}

} // namespace bf
