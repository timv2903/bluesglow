// Bluesglow – the list of the presets: its order, search and filter
//
// Every preset has a folder path ("" = top level, "Classic Styles/Texas Blues" = sub folder). The browser
// shows all presets in the order of these folders, or those that fit the search; the arrow buttons step
// through what it shows.
#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace bf {

constexpr const char* kUserFolder = "User Presets";

struct PresetItem {
    int index;            // program index (factory presets first, then user presets)
    std::string folder;
    std::string name;
    int amp = 0;          // model of amp A
    bool user = false;
};

inline std::string parentFolder(const std::string& f)
{
    const size_t p = f.rfind('/');
    return p == std::string::npos ? std::string() : f.substr(0, p);
}

// the style of a preset: "Classic Styles/Texas Blues" -> "Texas Blues"
inline std::string folderName(const std::string& f)
{
    const size_t p = f.rfind('/');
    return p == std::string::npos ? f : f.substr(p + 1);
}

// direct sub folders of folder, in order of first appearance
inline std::vector<std::string> subFolders(const std::vector<PresetItem>& items, const std::string& folder)
{
    std::vector<std::string> out;
    const std::string prefix = folder.empty() ? std::string() : folder + "/";
    for (const PresetItem& it : items) {
        if (it.folder.size() <= prefix.size() || it.folder.compare(0, prefix.size(), prefix) != 0)
            continue;
        const size_t end = it.folder.find('/', prefix.size());
        const std::string child = it.folder.substr(0, end);
        bool seen = false;
        for (const std::string& s : out) seen = seen || s == child;
        if (!seen) out.push_back(child);
    }
    // top level: a fixed order (the rest keeps its order of appearance)
    static const char* const kTopOrder[] = { "Clean", "Warm", "Blues & Crunch", "Lead", "Effects", "Classic Styles", kUserFolder };
    auto rank = [](const std::string& f) {
        int k = 0;
        for (const char* n : kTopOrder) { if (f == n) return k; ++k; }
        return k;
    };
    if (folder.empty())
        std::stable_sort(out.begin(), out.end(), [&](const std::string& a, const std::string& b) { return rank(a) < rank(b); });
    return out;
}

// all presets in the order of the folders (depth first)
inline void inOrder(const std::vector<PresetItem>& items, const std::string& folder, std::vector<PresetItem>& out)
{
    for (const PresetItem& it : items)
        if (it.folder == folder) out.push_back(it);
    for (const std::string& s : subFolders(items, folder)) inOrder(items, s, out);
}
inline std::vector<PresetItem> inOrder(const std::vector<PresetItem>& items)
{
    std::vector<PresetItem> out;
    inOrder(items, std::string(), out);
    return out;
}

// the styles there are, in the same order
inline std::vector<std::string> presetStyles(const std::vector<PresetItem>& ordered)
{
    std::vector<std::string> out;
    for (const PresetItem& it : ordered) {
        const std::string s = folderName(it.folder);
        if (!it.user && !s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
    return out;
}

// ---------------------------------------------------------------- search and filter
struct PresetQuery {
    enum Show { All, Favourites, Factory, Mine };
    std::string text;     // words, in any order: name, amp or folder
    Show show = All;
    int amp = -1;         // -1: all
    std::string style;    // empty: all

    bool operator==(const PresetQuery& q) const { return text == q.text && show == q.show && amp == q.amp && style == q.style; }
    bool everything() const noexcept { return text.find_first_not_of(' ') == std::string::npos && show == All && amp < 0 && style.empty(); }
};

// small letters, and no apostrophes: "brit 62" finds "Brit '62"
inline std::string searchable(const std::string& s)
{
    std::string out;
    for (const char c : s) {
        if (c >= 'A' && c <= 'Z') out += static_cast<char>(c - 'A' + 'a');
        else if (c != '\'' && c != '`') out += c;
    }
    return out;
}

inline bool fits(const PresetItem& it, const std::string& ampName, bool favourite, const PresetQuery& q)
{
    if ((q.show == PresetQuery::Favourites && !favourite) || (q.show == PresetQuery::Factory && it.user) || (q.show == PresetQuery::Mine && !it.user)) return false;
    if (q.amp >= 0 && it.amp != q.amp) return false;
    if (!q.style.empty() && folderName(it.folder) != q.style) return false;
    const std::string in = searchable(it.name + "\n" + ampName + "\n" + it.folder), words = searchable(q.text);
    for (size_t at = 0; at < words.size();) {
        size_t end = words.find(' ', at);
        if (end == std::string::npos) end = words.size();
        if (end > at && in.find(words.substr(at, end - at)) == std::string::npos) return false;
        at = end + 1;
    }
    return true;
}

// the indices of the presets that fit. favourites: in the order in which they were added, which they keep
inline std::vector<int> findPresets(const std::vector<PresetItem>& ordered, const std::vector<int>& favourites, const char* const* ampNames,
                                    int numAmps, const PresetQuery& q)
{
    const auto starred = [&](int i) { return std::find(favourites.begin(), favourites.end(), i) != favourites.end(); };
    std::vector<int> out;
    for (const PresetItem& it : ordered)
        if (fits(it, it.amp >= 0 && it.amp < numAmps ? ampNames[it.amp] : "", starred(it.index), q)) out.push_back(it.index);
    if (q.show == PresetQuery::Favourites)
        std::sort(out.begin(), out.end(), [&](int a, int b) {
            return std::find(favourites.begin(), favourites.end(), a) < std::find(favourites.begin(), favourites.end(), b);
        });
    return out;
}

// the preset an arrow button goes to (dir -1 or +1), -1 if there is none. at: place of the current one,
// remembered from call to call, so that stepping goes on where it was after its star was taken away
inline int stepInList(const std::vector<int>& list, int current, int dir, size_t& at)
{
    const size_t n = list.size();
    if (n == 0) return -1;
    const auto it = std::find(list.begin(), list.end(), current);
    if (it != list.end()) at = (static_cast<size_t>(it - list.begin()) + (dir > 0 ? 1 : n - 1)) % n;
    else at = dir > 0 ? at % n : (std::min(at, n) + n - 1) % n;
    return list[at];
}

} // namespace bf
