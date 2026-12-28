// Bluesglow – what the window knows and does (plugin/Session.hpp), without a window: a host that writes down
// what it is told, and a clock that the test moves
#include "Session.hpp"
#include "Presets.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace bf;

namespace {

int failures = 0;
void check(const char* what, bool ok)
{
    std::printf("   %-86s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok) ++failures;
}

struct Host : SessionHost {
    std::map<int, float> sent;                 // since the last look
    std::map<std::string, std::string> texts;  // of the project
    std::map<int, int> holding;
    bool order = true;                         // every value between "held" and "let go"
    double t = 100.0;

    void held(int p, bool on) override
    {
        holding[p] += on ? 1 : -1;
        order = order && (holding[p] == 0 || holding[p] == 1);
    }
    void send(int p, float v) override { sent[p] = v; order = order && holding[p] == 1; }
    void store(const char* key, const char* text) override { texts[key] = text; }
    void repaint() noexcept override {}
    double now() const override { return t; }
    double sampleRate() const override { return 48000.0; }
    bool quiet() const
    {
        for (const auto& h : holding) if (h.second != 0) return false;
        return order;
    }
};

void wait(Host& h, Session& s, double seconds)
{
    for (const double end = h.t + seconds; h.t < end;) { h.t += 0.03; s.idle(); }
}
// a new project: the host sends the empty texts of a new instance
void begin(Host& h, Session& s)
{
    s.hostText("ir_file", "");
    s.hostText("compare", "");
    s.hostText("preset", "");
    wait(h, s, 0.6);
}
bool same(const AmpParams& a, const AmpParams& b)
{
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) if (a[i] != b[i]) return false;
    return true;
}
bool writeWav(const fs::path& path)   // 48 kHz, 16 bit, a click
{
    std::FILE* f = openPath(path, true);
    if (!f) return false;
    const auto u32 = [f](unsigned v) { for (int k = 0; k < 4; ++k) std::fputc(static_cast<int>((v >> (8 * k)) & 255u), f); };
    const auto u16 = [f](unsigned v) { for (int k = 0; k < 2; ++k) std::fputc(static_cast<int>((v >> (8 * k)) & 255u), f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + 512); std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(1); u32(48000); u32(96000); u16(2); u16(16);
    std::fwrite("data", 1, 4, f); u32(512);
    for (int i = 0; i < 256; ++i) u16(i == 0 ? 20000 : 0);
    return std::fclose(f) == 0;
}

} // namespace

int main()
{
    const fs::path dir = fs::temp_directory_path() / "bluesglow_session_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str());
#else
    setenv("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str(), 1);
#endif
    const int first = findPreset("Bluesglow Default"), edge = findPreset("Edge of Breakup");

    std::printf("== Undo and redo\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        const AmpParams start = s.settings();
        check("a new project shows the default preset, nothing to undo", s.preset() == first && !s.modified() && !s.canUndo() && !s.canRedo());
        s.nudge(kBass, start[kBass] + 1.0f);
        const bool atOnce = s.canUndo();
        s.undo();
        check("the very first change with the wheel can be undone at once", atOnce && s.value(kBass) == start[kBass] && !s.canUndo() && s.canRedo());
        s.nudge(kBass, start[kBass] + 1.0f);
        check("            and nothing is left to do again after another one", !s.canRedo());
        s.undo();
        s.take(kTreble);
        for (int i = 1; i <= 20; ++i) s.turn(kTreble, start[kTreble] + 0.1f * static_cast<float>(i));
        s.letGo();
        const float turned = s.value(kTreble);
        check("turning a knob: the host gets the last value, the preset counts as changed", h.sent[kTreble] == turned && s.modified() && h.quiet());
        s.take(kBass);
        s.turn(kBass, 1.0f);
        s.turn(kBass, start[kBass]);
        s.letGo();
        s.set(kBright, s.on(kBright) ? 1.0f : 0.0f);
        s.undo();
        check("one step for the whole turn, none for a knob that came back", same(s.settings(), start) && !s.modified() && !s.canUndo() && s.canRedo());
        check("its message", s.message() == "Undone: Treble");
        s.redo();
        check("redo", s.value(kTreble) == turned && s.modified() && !s.canRedo() && s.message() == "Done again: Treble");

        for (int i = 0; i < 5; ++i) { s.nudge(kBass, s.value(kBass) + 0.25f); wait(h, s, 0.1); }
        const float wheeled = s.value(kBass);
        wait(h, s, 1.0);
        s.nudge(kBass, wheeled + 0.25f);
        s.undo();
        check("the wheel: a pause begins a new step", std::fabs(s.value(kBass) - wheeled) < 1e-6f);
        s.undo();
        check("            turns in a row are one", s.value(kBass) == start[kBass] && s.value(kTreble) == turned);
        s.set(kMiddle, 1.0f);
        check("something new after undo: no redo", !s.canRedo());

        // the automation of the host is none of our business
        s.hostValue(kPresence, 9.0f, 50.0f);
        s.set(kMiddle, 2.0f);
        s.hostValue(kPresence, 3.0f, 50.0f);
        s.undo();
        check("automation in the meantime stays", s.value(kPresence) == 3.0f && s.value(kMiddle) == 1.0f);
        s.take(kMaster);
        s.turn(kMaster, 1.0f);
        const float middle = s.value(kMiddle);
        s.undo();
        check("no undo while a control is held", s.value(kMaster) == 1.0f && s.value(kMiddle) == middle && s.isHeld());
        s.letGo();
        // an amp with its cabinet is one step, chosen or with the wheel
        const float amp = s.value(kAmpModel), cabinet = s.value(kCabinet);
        s.setAmp(6, 8, false);
        const bool both = s.value(kAmpModel) == 6.0f && s.value(kCabinet) == 8.0f && h.sent.at(kCabinet) == 8.0f && h.quiet();
        s.undo();
        check("an amp with its cabinet: one step", both && s.value(kAmpModel) == amp && s.value(kCabinet) == cabinet);
        s.redo();
        const bool again = s.value(kAmpModel) == 6.0f && s.value(kCabinet) == 8.0f;
        s.setAmp(7, -1, false);
        const bool alone = s.value(kAmpModel) == 7.0f && s.value(kCabinet) == 8.0f;
        s.undo();
        check("            without it the cabinet stays", again && alone && s.value(kAmpModel) == 6.0f);
        s.setAmp(7, 7, true);
        wait(h, s, 0.1);
        s.setAmp(0, 1, true);
        const bool wheel = s.value(kAmpModel) == 0.0f && s.value(kCabinet) == 1.0f && h.quiet();
        wait(h, s, 1.0);
        s.undo();
        check("            two notches of the wheel are one step, too", wheel && s.value(kAmpModel) == 6.0f && s.value(kCabinet) == 8.0f);
        s.undo();
        const float master = s.value(kMaster);
        for (int p : { kTunerOn, kTunerMute, kQuality }) s.set(p, s.on(p) ? 0.0f : 1.0f);
        s.undo();
        check("tuner and quality are no steps", s.value(kMaster) != master && s.on(kTunerOn) && s.on(kQuality) && h.quiet());
    }

    std::printf("== Presets\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        s.set(kInput, 3.0f);
        s.set(kTunerOn, 1.0f);
        s.loadPreset(edge);
        const AmpParams at = s.settings();
        check("a preset: every setting, its name in the project; INPUT and the tuner stay",
              s.preset() == edge && !s.modified() && h.texts["preset"] == "factory/Edge of Breakup" && at[kAmpModel] == kPresets[edge].params[kAmpModel]
                  && at[kInput] == 3.0f && at[kTunerOn] == 1.0f && h.quiet());
        s.set(kTreble, 1.0f);
        s.stepPreset(1);
        const int next = s.preset();
        s.undo();
        check("undo of a preset: the changed one before it is back", s.preset() == edge && s.modified() && s.value(kTreble) == 1.0f && h.texts["preset"] == "factory/Edge of Breakup");
        s.undo();
        check("            and then it is as it was loaded", s.preset() == edge && !s.modified() && same(s.settings(), at));
        s.redo();
        s.redo();
        check("redo of both", s.preset() == next && !s.modified());

        // the arrows visit every preset once
        std::vector<int> seen(static_cast<size_t>(s.numPresets()), 0);
        for (int i = 0; i < s.numPresets(); ++i) { ++seen[static_cast<size_t>(s.preset())]; s.stepPreset(1); }
        bool all = s.preset() == next;
        for (int n : seen) all = all && n == 1;
        check("the arrows visit every preset once", all);

        // search and filter; the arrows stay in what was found
        PresetQuery q;
        q.text = " BRIT  62 ";
        s.search(q);
        bool brit = !s.found().empty();
        for (int i : s.found()) brit = brit && static_cast<int>(kPresets[i].params[kAmpModel] + 0.5f) == 3;
        q = PresetQuery();
        q.amp = 3;
        s.search(q);
        size_t count = 0;
        for (int i = 0; i < kNumPresets; ++i) count += static_cast<int>(kPresets[i].params[kAmpModel] + 0.5f) == 3;
        check("search for an amp, filter by it", brit && s.found().size() == count);
        s.loadPreset(first);
        s.stepPreset(1);
        check("the arrows go to what was found", s.preset() == s.found().front());
        size_t styles = 0;
        for (const std::string& style : s.styles()) {
            q = PresetQuery();
            q.style = style;
            s.search(q);
            styles += s.found().size();
        }
        check("every preset but the default one has one style", styles == static_cast<size_t>(kNumPresets) - 1);
        q = PresetQuery();
        q.text = "no such thing";
        s.search(q);
        const int before = s.preset();
        s.stepPreset(1);
        check("nothing found: the arrows go through all of them", s.found().empty() && s.preset() >= 0 && s.preset() != before);
        s.search(PresetQuery());
    }

    std::printf("== Own presets and favourites\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        const std::string name = s.suggestedName();
        s.set(kTreble, 2.5f);
        s.savePreset("Late: Night/1");
        const int mine = s.preset();
        check("saved: its name without letters that files cannot have, shown at once", s.isUser(mine) && !s.modified() && name == "My Preset 01"
              && h.texts["preset"] == std::string("user/") + s.presetName(mine) && std::string(s.presetName(mine)).find('/') == std::string::npos);
        s.savePreset("   ");
        check("no preset without a name", s.numPresets() == kNumPresets + 1);
        s.loadPreset(edge);
        PresetQuery q;
        q.show = PresetQuery::Mine;
        s.search(q);
        s.stepPreset(1);
        check("found under Mine, brings its settings", s.found().size() == 1 && s.preset() == mine && s.value(kTreble) == 2.5f);
        s.toggleFavourite(mine);
        s.toggleFavourite(edge);
        q.show = PresetQuery::Favourites;
        s.search(q);
        check("favourites in the order in which they were added", s.found() == std::vector<int>({ mine, edge }));
        Host h2;
        Session other(h2);
        begin(h2, other);
        check("another project has them, too", other.isFavourite(mine) && other.isFavourite(edge) && other.numPresets() == kNumPresets + 1);
        s.toggleFavourite(mine);
        s.stepPreset(1);
        check("without its star: the arrow goes on from the same place", s.preset() == edge);
        s.toggleFavourite(mine);
        s.loadPreset(mine);
        s.deletePreset(edge);
        s.deletePreset(mine);
        check("deleted: only own ones, the name disappears, the sound stays", s.numPresets() == kNumPresets && s.preset() == -1 && !s.isFavourite(mine)
              && h.texts["preset"].empty() && s.value(kTreble) == 2.5f && std::string(s.presetName(-1)) == "Custom");
        s.undo();
        check("undo of loading it: the one before", s.preset() == edge);
        s.redo();
        check("redo of loading it: its settings, but no name any more", s.preset() == -1 && s.value(kTreble) == 2.5f);
    }

    std::printf("== A and B\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        s.set(kTreble, 2.0f);
        const AmpParams a = s.settings();
        s.switchSlot(1);
        check("B starts as a copy of A, with nothing to undo", same(s.settings(), a) && s.slot() == 1 && !s.canUndo());
        s.loadPreset(edge);
        const AmpParams b = s.settings();
        s.switchSlot(0);
        check("A is back, every setting", same(s.settings(), a) && s.preset() == first && s.modified() && h.texts["compare"].rfind("active=A\n", 0) == 0);
        s.undo();
        check("undo in A leaves B alone", s.value(kTreble) == kParamInfo[kTreble].def && (s.switchSlot(1), same(s.settings(), b)) && s.canUndo());
        // the project with both is opened again
        Host h2;
        Session s2(h2);
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) s2.hostValue(i, b[i], 50.0f);
        s2.hostText("ir_file", h.texts["ir_file"]);
        s2.hostText("compare", h.texts["compare"]);
        s2.hostText("preset", h.texts["preset"]);
        wait(h2, s2, 0.6);
        check("opened again: B plays, nothing is sent to the host", s2.slot() == 1 && s2.preset() == edge && !s2.modified() && h2.sent.empty() && h2.texts.empty());
        s2.switchSlot(0);
        check("            and A is still there", s2.value(kTreble) == kParamInfo[kTreble].def && s2.preset() == first);
        s2.copySlot();
        s2.switchSlot(1);
        check("COPY", s2.preset() == first && !s2.canUndo());
        // the host opens another project in the same window
        s2.set(kTreble, 9.0f);
        s2.hostText("preset", "factory/Sparkling Clean");
        check("another project: nothing to undo", !s2.canUndo() && !s2.canRedo());
    }

    std::printf("== Order of the pedals\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        const PedalOrder usual { kPedalWah, kPedalComp, kPedalBoost, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalVibe, kPedalEcho };
        const AmpParams start = s.settings();
        check("a new project: eight on the board, four on the shelf", s.order() == usual && s.order().usual() == usual && usual.shelfEnd() - usual.shelf() == 4 && usual.shelf()[0] == kPedalTreble
              && usual.shelf()[2] == kPedalBreaker);
        s.placePedal(kPedalWah, 7);
        const PedalOrder last { kPedalComp, kPedalBoost, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalVibe, kPedalEcho, kPedalWah };
        check("the wah goes behind all others, which nobody hears", s.order() == last && !s.modified() && h.quiet() && !h.sent.count(kWahOn) && h.sent.at(kOrderWah) == 8.0f);
        s.undo();
        check("one step to undo", s.order() == usual && !s.modified() && same(s.settings(), start) && !s.canUndo() && s.message() == "Undone: Order of the pedals");
        s.redo();
        s.placePedal(kPedalScreamer, 3);
        s.placePedal(-1, 3);
        s.placePedal(kNumPedals, 3);
        s.placePedal(kPedalFuzz, 8);
        s.placePedal(kPedalTreble, 8);
        s.placePedal(kPedalTreble, -1);
        s.setOrder(s.order());
        check("a move to the same place or to nowhere is none", s.order() == last && (s.undo(), !s.canUndo()));
        s.placePedal(kPedalWah, 7);
        s.placePedal(kPedalWah, 0);
        check("back where it was", s.order() == usual && !s.modified());
        s.loadPreset(findPresetExact("Two Drives Lead"));
        const PedalOrder drives = s.order();
        check("two pedals that are on", drives == (PedalOrder { kPedalScreamer, kPedalBreaker }) && !s.modified());
        s.placePedal(kPedalScreamer, 1);
        const bool turned = s.modified();
        s.placePedal(kPedalScreamer, 0);
        check("            change places: another sound, and back it is the preset again", turned && !s.modified());
        s.loadPreset(edge);
        for (int pedal : usual) s.placePedal(pedal, static_cast<int>(s.order().size()));   // all of them behind each other

        s.placePedal(kPedalEcho, 0);
        s.savePreset("Echo first");
        const int mine = s.preset();
        const PedalOrder first_ = s.order();
        s.loadPreset(edge);
        check("a factory preset without pedals: the board is empty", s.order().size() == 0 && !s.modified());
        s.loadPreset(mine);
        check("an own preset brings its own", s.order() == first_ && first_[0] == kPedalEcho && !s.modified());
        s.switchSlot(1);
        s.setOrder(usual);
        s.switchSlot(0);
        const bool a = s.order() == first_;
        s.switchSlot(1);
        check("A and B each have their own", a && s.order() == usual);
        s.switchSlot(0);
        s.deletePreset(mine);

        // the shelf
        s.loadPreset(edge);
        s.setOrder(usual);
        h.sent.clear();
        s.placePedal(kPedalTreble, 3);
        const PedalOrder swapped { kPedalWah, kPedalComp, kPedalBoost, kPedalTreble, kPedalScreamer, kPedalHorse, kPedalVibe, kPedalEcho };
        check("a full board: the pedal from the shelf takes the place of the fuzz", s.order() == swapped && s.order().find(kPedalFuzz) < 0 && s.value(kOrderFuzz) == kOnShelf && !s.modified()
              && h.quiet() && !h.sent.count(kTrebleOn) && h.sent.at(kOrderTreble) == 4.0f);
        s.undo();
        check("one step to undo", s.order() == usual && !s.modified() && s.message() == "Undone: Pedals on the board");
        s.redo();
        s.placePedal(kPedalVibe, -1);
        s.placePedal(kPedalVibe, 8);
        check("onto the shelf: seven are left, and no place behind the end", s.order().size() == 7 && s.order().find(kPedalVibe) < 0 && s.order().find(kPedalEcho) == 6);
        s.placePedal(kPedalRadio, 7);
        check("into the gap at the end", s.order().size() == 8 && s.order().find(kPedalRadio) == 7);
        s.savePreset("With the boosters");
        const PedalOrder own = s.order();
        const int other = s.preset();
        s.loadPreset(edge);
        const bool gone = s.order().size() == 0;
        s.loadPreset(other);
        check("an own preset keeps its board and its shelf, also what is off", gone && s.order() == own && !s.modified());
        {   // an own preset from before 12.0 knows nothing of the two boosters
            std::ifstream in(userPresetFile("With the boosters"));
            std::string all, line;
            while (std::getline(in, line)) if (line.find("name=") != 0 && line.find("treble_") != 0 && line.find("radio_") != 0 && line.find("order_") != 0 && line.find("gain_normal") != 0
                                              && line.find("breaker_") != 0 && line.find("octave_") != 0) all += line + "\n";
            in.close();
            std::ofstream(userPresetFile("From 11")) << all;
        }
        s.set(kTrebleOn, 1.0f);
        s.set(kRadioOn, 1.0f);
        s.refreshUserPresets();
        for (int i = kNumPresets; i < s.numPresets(); ++i) if (std::string("From 11") == s.presetName(i)) { s.loadPreset(i); break; }
        check("an own preset from before 12.0 puts the boosters back onto the shelf, switched off", s.order().find(kPedalTreble) < 0 && s.order().find(kPedalRadio) < 0
              && s.value(kTrebleOn) == 0.0f && s.value(kRadioOn) == 0.0f && s.order().size() == 8 && std::string("From 11") == s.presetName(s.preset()) && !s.modified());
        s.deletePreset(s.preset());

        // a click on the shelf: to the usual place, and on
        s.loadPreset(edge);
        s.usePedal(kPedalEcho);
        s.usePedal(kPedalScreamer);
        s.usePedal(kPedalBoost);
        s.usePedal(kPedalScreamer);   // it stands there already
        s.usePedal(-1);
        s.usePedal(kNumPedals);
        check("used from the shelf: at their usual places, and on", s.order() == (PedalOrder { kPedalBoost, kPedalScreamer, kPedalEcho }) && s.value(kEchoOn) == 1.0f && s.value(kTsOn) == 1.0f
              && s.value(kBoostOn) == 1.0f && s.modified() && h.quiet());
        s.undo();
        check("            each one step to undo", s.order() == (PedalOrder { kPedalScreamer, kPedalEcho }) && s.value(kBoostOn) == 0.0f);
        s.usePedal(kPedalBoost);
        for (int k : { kPedalWah, kPedalComp, kPedalFuzz, kPedalHorse, kPedalVibe }) s.usePedal(k);
        s.usePedal(kPedalOctave);
        check("            a full board, all on: none has to go", s.order() == usual && s.value(kOctaveOn) == 0.0f && !s.messageIsError() && !s.message().empty());
        s.toggle(kFuzzOn);
        s.usePedal(kPedalOctave);
        check("            one that is off makes room", s.order().size() == 8 && s.order().find(kPedalFuzz) < 0 && s.order().find(kPedalOctave) == 3 && s.value(kOctaveOn) == 1.0f);

        // pedals that stay on the board
        s.loadPreset(edge);
        s.setStays(kPedalWah, true);
        s.setStays(kPedalEcho, true);
        check("a pedal that stays does not come by itself", s.order().size() == 0 && s.stays(kPedalWah) && !s.stays(kPedalComp));
        s.loadPreset(findPresetExact("Two Drives Lead"));
        check("            but with the next preset, switched off", s.order() == (PedalOrder { kPedalWah, kPedalScreamer, kPedalBreaker, kPedalEcho }) && s.value(kWahOn) == 0.0f && s.value(kEchoOn) == 0.0f && !s.modified());
        {
            Host h1;
            Session next(h1);
            begin(h1, next);
            check("            also in the next project", next.stays(kPedalWah) && next.stays(kPedalEcho) && !next.stays(kPedalVibe));
            next.setStays(kPedalEcho, false);
        }
        s.setStays(kPedalWah, false);
        s.setStays(kPedalEcho, false);
        s.loadPreset(edge);
        check("            until it is told to go", s.order().size() == 0);

        for (int k = 0; k < kNumPedals; ++k) s.placePedal(k, -1);
        check("an empty board", s.order().size() == 0);
        s.placePedal(kPedalRadio, 0);
        check("            and a first pedal on it", s.order() == (PedalOrder { kPedalRadio }) && s.text(kOrderWah, s.value(kOrderWah)) == "On the shelf");
        s.loadPreset(edge);
        s.deletePreset(other);

        // a project from before 11.0: no places in it, the boost on Pre
        Host h2;
        Session old(h2);
        AmpParams p = factorySettings(edge);
        p[kBoostPos] = 0;
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) if (i < static_cast<int>(kOrderWah)) old.hostValue(i, p[i], 50.0f);
        old.hostText("preset", "factory/Edge of Breakup");
        wait(h2, old, 0.6);
        const PedalOrder pre { kPedalWah, kPedalComp, kPedalBoost, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalVibe, kPedalEcho };
        check("an older project with the boost on Pre: it stands in front of the fuzz", old.order() == pre && !old.modified() && h2.sent.empty());
        old.placePedal(kPedalEcho, 0);
        check("the first move makes it a place of its own, the order stays what one sees", old.order()[0] == kPedalEcho && old.order()[3] == kPedalBoost && old.value(kOrderBoost) == 4.0f);
        old.undo();
        check("            undo: as in the older project", old.value(kOrderBoost) == 0.0f && old.order() == pre);

        // the same with the boost on Post, as nearly all of them have it: behind the drive pedals, but still the preset
        const PedalOrder post { kPedalWah, kPedalComp, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalBoost, kPedalVibe, kPedalEcho };
        for (const char* name : { "Edge of Breakup", "Boosted Tweed Solo", "Gold Echo Lead", "Modern Blues - Boosted Lead", "Carbon Singing Lead" }) {
            Host h3;
            Session older(h3);
            AmpParams q = factorySettings(findPresetExact(name));
            q[kBoostPos] = 1;
            for (int i = 0; i < static_cast<int>(kOrderWah); ++i) older.hostValue(i, q[i], 50.0f);
            older.hostText("preset", (std::string("factory/") + name).c_str());
            wait(h3, older, 0.6);
            const bool unchanged = older.order() == post && !older.modified() && h3.sent.empty();
            older.toggle(kBoostOn);
            older.toggle(kTsOn);
            older.toggle(kBoostOn);
            const bool changed = older.modified();
            older.undo();
            older.undo();
            older.undo();
            const bool back = !older.modified();
            older.placePedal(kPedalBoost, 2);   // the boost to where it stands in a new project
            check((std::string("an older project with the boost on Post, ") + name).c_str(), unchanged && changed && back && older.order() == usual && older.value(kOrderBoost) == 3.0f);
        }
    }

    std::printf("== AUTO for INPUT\n");
    {
        // the engine and the interface: peaks in dBFS at the interface, one after the other, 0.3 s each
        // looks: how often the window looks at the meter, every so many 30 ms
        const auto play = [](Host& h, Session& s, const std::vector<float>& peaks, int looks = 1) {
            static float meter = -60.0f;
            static int holds = 0, turn = 0;   // the meter stands for 0.25 s, then it falls
            for (float peak : peaks)
                for (int i = 0; i < 10; ++i) {
                    h.t += 0.03;
                    const float now = std::fmin(i == 0 ? peak + s.value(kInput) : -60.0f, 6.0f);
                    if (--holds < 0) meter = std::fmax(meter - 24.8f * 0.03f, -60.0f);
                    if (now >= meter) { meter = now; holds = 8; }
                    if (++turn % looks != 0) continue;
                    s.hostValue(kMeterIn, meter, 38.0f);
                    s.idle();
                }
        };
        const std::vector<float> chords { -30, -24, -19.3f, -22, -28, -21, -25, -20, -26, -30, -24, -22, -20, -25, -30, -28, -24, -22, -30, -30 };
        for (float before : { 0.0f, 18.0f, -12.0f }) {
            Host h;
            Session s(h);
            begin(h, s);
            s.set(kInput, before);
            play(h, s, { -12, -14, -13 });   // before, louder than what comes
            s.autoInput();
            check("AUTO: waits, INPUT is 0 meanwhile", s.autoState() == Session::Auto::Waiting && s.value(kInput) == 0.0f && (before == 0.0f || h.sent.at(kInput) == 0.0f));
            play(h, s, { -60, -58, -60, -60, -60, -60, -60, -60 });
            const bool waits = s.autoState() == Session::Auto::Waiting;
            play(h, s, { -32 });
            const bool listens = s.autoState() == Session::Auto::Listening;
            play(h, s, chords);
            check("      from the first note on it listens, then the hardest stroke is at -10 dBFS",
                  waits && listens && s.autoState() == Session::Auto::Off && std::fabs(-19.3f + s.value(kInput) + 10.0f) <= 0.26f && s.autoNote().mood == Session::Mood::Good
                      && s.autoNote().text == "INPUT is set to +9.5 dB" && s.inputHint().text == "Input level good" && h.quiet());
            s.undo();
            check("      one step to undo, to the INPUT of before", s.value(kInput) == before && (s.undo(), s.value(kInput) == 0.0f));
        }
        {
            Host h;
            Session s(h);
            begin(h, s);
            s.autoInput();
            play(h, s, { -60, -60, -60 }, 7);
            play(h, s, chords, 7);
            play(h, s, chords, 7);
            check("      the same INPUT when the window is slow, five looks a second", s.value(kInput) == 9.5f);
        }
        Host h;
        Session s(h);
        begin(h, s);
        s.set(kInput, 4.0f);
        s.autoInput();
        play(h, s, { -20, 0, -20 });
        check("the interface clips: says so, INPUT as before", s.autoState() == Session::Auto::Off && s.value(kInput) == 4.0f && s.autoNote().mood == Session::Mood::Bad);
        wait(h, s, 9.0);
        check("      and not for ever", s.autoNote().text.empty());
        s.autoInput();
        play(h, s, std::vector<float>(45, -70.0f));
        check("nobody plays: gives up", s.autoState() == Session::Auto::Off && s.value(kInput) == 4.0f && s.autoNote().text.rfind("Nothing heard", 0) == 0);
        s.autoInput();
        play(h, s, std::vector<float>(25, -36.0f));
        check("far too quiet: asks for more gain at the interface", s.value(kInput) == 4.0f && s.autoNote().text.rfind("Too quiet", 0) == 0);
        play(h, s, { -8, -8, -8, -8 });
        s.autoInput();
        wait(h, s, 20.0);
        check("the host stands still with a level on the meter: nothing heard", s.value(kInput) == 4.0f && s.autoNote().text.rfind("Nothing heard", 0) == 0);
        s.autoInput();
        s.autoInput();
        check("AUTO again: gives up, INPUT as before", s.autoState() == Session::Auto::Off && s.value(kInput) == 4.0f);
        s.autoInput();
        s.set(kInput, 2.0f);
        check("INPUT turned meanwhile: that counts", s.autoState() == Session::Auto::Off && s.value(kInput) == 2.0f && (s.undo(), s.value(kInput) == 4.0f));
        s.autoInput();
        s.hostValue(kInput, 0.000001f, 50.0f);   // what it got, rounded
        const bool on = s.autoState() == Session::Auto::Waiting;
        s.hostValue(kInput, 6.0f, 50.0f);
        check("      by the host as well", on && s.autoState() == Session::Auto::Off && s.value(kInput) == 6.0f);
        s.autoInput();
        s.closing();
        check("the window closes: INPUT as before", s.value(kInput) == 6.0f && h.quiet());
        s.set(kInterface, 12.0f);
        s.autoInput();
        check("not with INTERFACE set", s.autoState() == Session::Auto::Off && s.value(kInput) == 6.0f);
    }

    std::printf("== Cabinet file\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        const std::string file = pathToUtf8(dir / "Room 1.wav");
        const float cabinet = s.value(kCabinet);
        check("a file to load", writeWav(dir / "Room 1.wav"));
        s.loadIr(file);
        check("loaded: file and cabinet, one step", s.irActive() && s.irName() == "Room 1.wav" && h.texts["ir_file"] == file && s.value(kCabinet) == kCabUserIr && s.message() == "IR loaded");
        s.removeIr();
        check("removed", !s.irActive() && s.userCabinet() && h.texts["ir_file"].empty());
        s.undo();
        check("undo brings the file back", s.irActive() && h.texts["ir_file"] == file);
        s.undo();
        check("undo of loading: file and cabinet as before", s.irFile().empty() && s.value(kCabinet) == cabinet && h.texts["ir_file"].empty());
        s.loadIr(pathToUtf8(dir / "gone.wav"));
        check("a file that is not there: says so", s.messageIsError());
    }

    std::printf("== What the host does\n");
    {
        Host h;
        Session s(h);
        begin(h, s);
        // an older project: no name of a preset, but its settings
        const AmpParams p = factorySettings(edge);
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) s.hostValue(i, p[i], 50.0f);
        s.hostText("preset", "factory/Not there any more");
        wait(h, s, 0.6);
        check("a project without a known preset: found by its settings", s.preset() == edge && !s.modified());
        // the host changes the program: first the settings, then their number, or the other way round
        const AmpParams q = factorySettings(first);
        s.hostProgram(first);
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) { s.hostValue(i, q[i], 50.0f); if (i % 20 == 0) wait(h, s, 0.03); }
        wait(h, s, 0.3);
        check("the host loads a program", s.preset() == first && !s.modified());
        s.hostProgram(edge);
        wait(h, s, 1.5);
        check("a program number without its settings changes nothing", s.preset() == first && !s.modified());

        // knobs with the scales of an older project
        Host h2;
        Session old(h2);
        old.hostValue(kLegacyEngine, 1.0f, 50.0f);
        old.hostValue(kLegacyCircuit, 1.0f, 50.0f);
        const float gain = old.defaultOf(kGain);
        old.loadPreset(edge);
        check("an older project: its own scales, until a preset brings the new ones", onOldScales(s.settings()) == false && gain > 5.5f && !onOldScales(old.settings()) && old.defaultOf(kGain) == kParamInfo[kGain].def);

        // a project of 12.0 with the BB voice of the Screamer
        Host h3;
        Session bb(h3);
        AmpParams was = AmpParams();
        setScales(was, 2);
        was[kTsOn] = was[kLegacyTsMode] = 1.0f;
        was[kTsDrive] = 3.5f;
        was[kTsLevel] = 6.5f;
        for (int i = 0; i < static_cast<int>(kBreakerOn); ++i) bb.hostValue(i, was[i], 50.0f);
        wait(h3, bb, 3.0);
        const AmpParams now = bb.settings();
        check("a project of 12.0: converted once, the BB voice is the Velvet Breaker, in its place", !onOldScales(now) && now[kBreakerOn] == 1.0f && now[kTsOn] == 0.0f && now[kBreakerGain] == 3.5f
              && now[kBreakerVolume] == 6.5f && bb.order().find(kPedalScreamer) < 0 && bb.order().find(kPedalBreaker) == 4 && !bb.canUndo() && h3.quiet() && h3.sent.at(kLegacyCircuit) == 3.0f);
        h3.sent.clear();
        wait(h3, bb, 3.0);
        check("            and then left alone", h3.sent.empty());
    }

    std::printf("== INTERFACE, input, gate\n");
    {
        // the first start: the window points at INTERFACE until there is an answer
        const auto asks = [&](bool project) {
            Host h0;
            Session first(h0);
            if (project) first.hostText("preset", "factory/Bluesglow Default");
            begin(h0, first);
            return first.asksForInterface();
        };
        check("a new project of a new user asks for the interface, also the next one, an existing one does not", asks(false) && asks(false) && !asks(true));
        {
            Host h0;
            Session first(h0);
            begin(h0, first);
            first.answerInterface(false);
            const bool shown = !first.asksForInterface() && asks(false);   // looked at, but nothing set
            first.answerInterface(true);
            check("       after \"no, thanks\" none does, and nothing is set", shown && !first.asksForInterface() && !asks(false) && first.value(kInterface) == 0.0f && !first.canUndo() && first.message().empty());
        }
        Host h;
        Session s(h);
        begin(h, s);
        s.set(kInterface, 12.53f);
        wait(h, s, 1.0);
        Host h2;
        Session next(h2);
        begin(h2, next);
        check("a new project takes over INTERFACE, and that is no step to undo", std::fabs(next.value(kInterface) - 12.5f) < 1e-4f && !next.canUndo() && h2.texts["preset"] == "factory/Bluesglow Default");
        Host h3;
        Session existing(h3);
        existing.hostText("preset", "factory/Bluesglow Default");
        wait(h3, existing, 1.0);
        check("an existing one does not", existing.value(kInterface) == 0.0f && h3.sent.empty());

        // the hint goes by the loudest note of the last seconds
        const auto level = [&](Session& to, Host& of, float db) { to.hostValue(kMeterIn, db, 50.0f); wait(of, to, 0.06); };
        level(existing, h3, -14.0f);
        level(existing, h3, -50.0f);
        check("input: a good level, and it stays for a moment", existing.inputHint().mood == Session::Mood::Good && existing.loudest() == -14.0f);
        wait(h3, existing, 4.0);
        level(existing, h3, -30.0f);
        check("       too low", existing.inputHint().mood == Session::Mood::Warn);
        level(existing, h3, 0.0f);
        check("       clips", existing.inputHint().mood == Session::Mood::Bad);
        level(s, h, -12.0f);
        check("       with INTERFACE the voltage of the guitar", std::fabs(s.guitarVolts() - 0.7746 * std::sqrt(2.0) * std::pow(10.0, 0.05 * (12.5 - 12.0))) < 0.01);

        s.learn();
        for (int i = 0; i < 200 && s.learning(); ++i) { s.hostValue(kMeterNoise, -72.0f, 50.0f); wait(h, s, 0.03); }
        const float threshold = s.value(kGate);
        check("LEARN sets the threshold a little above the noise", !s.learning() && s.gateOn() && threshold > -72.0f && threshold < -50.0f && s.gateNote() == "Threshold set");
        s.toggleGate();
        const bool off = !s.gateOn();
        s.toggleGate();
        check("switched off and on again: the same threshold", off && s.value(kGate) == threshold);
        s.learn();
        for (int i = 0; i < 200 && s.learning(); ++i) { s.hostValue(kMeterNoise, -10.0f, 50.0f); wait(h, s, 0.03); }
        check("LEARN while playing changes nothing", s.value(kGate) == threshold && s.gateNote() == "Too loud, mute the strings");
        s.setTubeGlow(2);
        Host h4;
        check("the glow of the tubes is remembered", Session(h4).tubeGlow() == 2);
        const int usual = existing.insideRate();
        bool kept = true;
        for (const int rate : { 1, 5, 30, 2, 30 }) { s.setInsideRate(rate); Host other; kept &= Session(other).insideRate() == rate && s.insideRate() == rate; }
        check("Inside the Amp: two values per second at first, the choice is remembered", usual == 2 && kept);
        s.setCabinetFollows(true);
        check("WITH ITS CABINET is off at first, and remembered", !existing.cabinetFollows() && Session(h4).cabinetFollows());
    }

    std::printf("== The files of Bluesface, as the plugin was called up to 13.0.0\n");
    {
        const auto put = [](const fs::path& file, const std::string& text) {
            std::string error;
            return replaceFile(file, text, error);
        };
        const auto read = [](const fs::path& file) {
            std::string all, line;
            if (std::FILE* f = openPath(file, false)) { while (readLine(f, line)) all += line + "\n"; std::fclose(f); }
            return all;
        };
        // the folder for all programs, so that the plugin finds the two by their real names
        const fs::path home = dir / utf8ToPath("Prog\xC3\xA4mme");
#ifdef _WIN32
        _putenv_s("BLUESGLOW_PRESET_DIR", "");
        _wputenv_s(L"APPDATA", home.c_str());
        const fs::path before = home / "Bluesface", now = home / "Bluesglow";
#elif defined(__APPLE__)
        unsetenv("BLUESGLOW_PRESET_DIR");
        setenv("HOME", pathToUtf8(home).c_str(), 1);
        const fs::path before = home / "Library/Application Support/Bluesface", now = home / "Library/Application Support/Bluesglow";
#else
        unsetenv("BLUESGLOW_PRESET_DIR");
        setenv("XDG_CONFIG_HOME", pathToUtf8(home).c_str(), 1);
        const fs::path before = home / "Bluesface", now = home / "Bluesglow";
#endif
        {
            Host h;
            Session s(h);
            check("a new user: there is nothing to take over", s.numPresets() == kNumPresets && !fs::exists(now, ec) && userPresetDir() == now / "presets");
        }
        const std::string settings = "# Bluesface settings\ninterface_level=12\nfavourite=factory/Horse Push\nfavourite=user/M\xC3\xBCller Lead\nfavourite=factory/Modern Blues - Gravity Groove\n";
        const std::string mine = "# Bluesface preset\nname=M\xC3\xBCller Lead\nversion=8\namp_model=2\nhorse_on=1\nhorse_gain=4.5\n";
        bool written = put(before / "settings.txt", settings) && put(before / "presets" / utf8ToPath("M\xC3\xBCller Lead.bfpreset"), mine) && put(before / "presets" / "Second.bfpreset", "name=Second\nbass=3\n")
                       && put(before / "presets" / "notes.txt", "not a preset");
        Host h;
        Session s(h);
        int own = kNumPresets;
        while (own < s.numPresets() && s.presetName(own) != std::string("M\xC3\xBCller Lead")) ++own;
        const int push = findPreset("Golden Push"), groove = findPreset("Modern Blues - Half-Time Groove");
        check("own presets, favourites and settings are there", written && s.numPresets() == kNumPresets + 2 && s.isUser(own) && s.isFavourite(own) && s.isFavourite(push) && s.isFavourite(groove) && push >= 0 && groove >= 0);
        s.loadPreset(own);
        check("       and an own preset has its sound", s.value(kAmpModel) == 2.0f && s.value(kHorseOn) == 1.0f && s.value(kHorseGain) == 4.5f);
        begin(h, s);
        Host h2;
        Session next(h2);
        begin(h2, next);
        check("       INTERFACE, too, without asking for it again", next.value(kInterface) == 12.0f && !next.asksForInterface());
        s.toggleFavourite(push);
        check("a favourite with its old name can be taken away", !s.isFavourite(push) && read(now / "settings.txt").find("Horse Push") == std::string::npos && !Session(h2).isFavourite(push));
        check("the old folder stays as it was", read(before / "settings.txt") == settings && read(before / "presets" / utf8ToPath("M\xC3\xBCller Lead.bfpreset")) == mine);
        s.deletePreset(own);
        put(before / "presets" / "Third.bfpreset", "name=Third\nbass=3\n");
        check("this happens only once: what is deleted now does not come back", Session(h2).numPresets() == kNumPresets + 1);
        size_t left = 0;
        for (const auto& e : fs::directory_iterator(home, ec)) { (void)e; ++left; }
        check("nothing else is left behind", left == 2 && !fs::exists(now / "presets" / "notes.txt", ec));
        for (const auto& [was, is] : { std::pair { "Bluesface Default", "Bluesglow Default" }, { "Modern Blues - Gravity Groove", "Modern Blues - Half-Time Groove" }, { "Brown Sugar Breakup", "Warm Brit Breakup" },
                                       { "Horse Push", "Golden Push" }, { "Blues Rock - Gold Horse Lead", "Blues Rock - Pushed Gold Lead" } }) {
            Host h3;
            Session old(h3);
            old.hostText("preset", std::string("factory/") + was);
            wait(h3, old, 0.2);
            check((std::string("a project with the preset \"") + was + "\"").c_str(), findPreset(was) >= 0 && findPreset(was) == findPresetExact(is) && old.preset() == findPresetExact(is));
        }
    }

    fs::remove_all(dir, ec);
    std::printf(failures ? "\n%d FAILED\n" : "\nALL OK\n", failures);
    return failures ? 1 : 0;
}
