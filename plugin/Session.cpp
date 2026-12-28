// Bluesglow – what the window knows and does, see Session.hpp
#include "Session.hpp"

#include "GuitarInput.hpp"
#include "ImpulseResponse.hpp"
#include "NoiseGate.hpp"
#include "PureBoost.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

namespace bf {

namespace {
// peaks of a guitar if the interface is not set, dBFS (0.1 .. 0.4 V)
constexpr float kGoodLow = -20.0f, kGoodHigh = -8.0f;
constexpr double kGuitarMost = 3.0;                    // V: louder than any passive pickup
constexpr double kHintHold = 3.0;                      // s: the hint goes by the loudest note of this time
constexpr double kLearnWait = 0.7, kLearnTime = 3.0;   // s: let go of the button and strings, then listen
// AUTO: the hardest strokes come to -10 dBFS, a little below the upper end of what is good
constexpr float kAutoTarget = -10.0f, kAutoNote = -45.0f;   // dBFS; quieter than this is no playing
constexpr double kAutoSettle = 0.4, kAutoPatience = 12.0, kAutoTime = 5.0;   // s
constexpr float kMeterFall = 24.0f;                    // dB per second, a little less than the meter of the engine really falls
constexpr double kAutoNoteTime = 8.0;
constexpr double kWheelPause = 0.6;                    // s: turning the wheel again after this is a new step to undo
constexpr double kMessageTime = 2.5;
constexpr int kCarbon = 5;

template <class... T> std::string print(const char* format, T... v)
{
    char b[160];
    std::snprintf(b, sizeof b, format, v...);
    return b;
}
// a real minus sign
std::string withMinus(std::string s)
{
    if (!s.empty() && s[0] == '-') s.replace(0, 1, "\xE2\x88\x92");
    return s;
}
// how a pedal is called in the settings of the user: "ts", "comp" ...
std::string pedalKey(int pedal)
{
    const std::string on = kParamInfo[kPedalPlaces[pedal].onParam].symbol;   // ts_on
    return on.substr(0, on.size() - 3);
}
} // namespace

Session::Session(SessionHost& host) : host_(host)
{
    for (int i = 0; i < static_cast<int>(kNumParams); ++i) values_[i] = kParamInfo[i].def;
    takeOverFromBluesface();
    refreshUserPresets();
    glow_ = settings_.tubeGlow();
    insideRate_ = settings_.insideRate();
    cabinetFollows_ = settings_.cabinetFollows();
    for (const std::string& name : settings_.stayingPedals())
        for (int pedal = 0; pedal < kNumPedals; ++pedal) if (name == pedalKey(pedal)) staying_ |= 1u << pedal;
}

// ---------------------------------------------------------------- values
int Session::choice(int param) const noexcept
{
    const int most = kParamInfo[param].type == PType::Toggle ? 1 : std::max(kParamInfo[param].numLabels, 1) - 1;
    return std::clamp(static_cast<int>(values_[param] + 0.5f), 0, most);
}
AmpParams Session::settings() const noexcept
{
    AmpParams p;
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) p[i] = values_[i];
    return p;
}
bool Session::logarithmic(int param) noexcept { return param == kEchoTime || param == kDelayTime || param == kGateRelease; }
float Session::positionOf(int param, float v) noexcept
{
    const ParamInfo& p = kParamInfo[param];
    return logarithmic(param) ? std::log(v / p.min) / std::log(p.max / p.min) : (v - p.min) / (p.max - p.min);
}
float Session::position(int param) const noexcept { return positionOf(param, values_[param]); }
float Session::valueAt(int param, float position) noexcept
{
    const ParamInfo& p = kParamInfo[param];
    const float n = std::clamp(position, 0.0f, 1.0f);
    return logarithmic(param) ? p.min * std::pow(p.max / p.min, n) : p.min + n * (p.max - p.min);
}

std::string Session::name(int param) const { return param == kPresence && choice(kAmpModel) == kCarbon ? "Contour" : kParamInfo[param].name; }

std::string Session::text(int param, float v) const
{
    const ParamInfo& p = kParamInfo[param];
    if (p.type == PType::Toggle) return v > 0.5f ? "On" : "Off";
    if (p.type == PType::Enum) return p.labels[std::clamp(static_cast<int>(v + 0.5f), 0, p.numLabels - 1)];
    if (param == kBoostGain) return v < 0.005f ? std::string("Off") : withMinus(print("%+.1f dB", PureBoost::kGainDb + 20.0 * std::log10(0.1 * v)));
    if (p.type == PType::Knob) return print("%.1f", v);
    if (param == kGate && v <= -89.5f) return "Off";
    if (param == kInterface) return v < kInterfaceOff ? std::string("Not set") : print("%.1f dBu", v);
    if (param == kDelayTime && on(kDelaySync)) return text(kDelaySync, values_[kDelaySync]);
    if (param == kMicPan || param == kMic2Pan) return std::fabs(v) < 0.05f ? std::string("Centre") : print("%s %.1f", v < 0.0f ? "L" : "R", std::fabs(v));
    if (param == kPitchShift) return withMinus(print("%+.0f st", std::round(v) + 0.0f));
    if (param == kGuitarCable) return print("%.1f m", v);
    if (isOrderParam(param)) return v < 0.5f ? std::string("Pre / Post") : v >= kOnShelf - 0.5f ? std::string("On the shelf") : print("Place %.0f", v);
    if (std::strcmp(p.unit, "ms") == 0) return print("%.0f ms", v);
    if (std::strcmp(p.unit, "dB") == 0) return withMinus(print(p.min < 0.0f && p.max > 0.0f && std::fabs(v) >= 0.05f ? "%+.1f dB" : "%.1f dB", std::fabs(v) < 0.05f ? 0.0f : v));
    return print("%.1f", v);
}
bool Session::ampInUse(int amp) const noexcept { return choice(kAmpModel) == amp || (on(kAmpBOn) && choice(kAmpBModel) == amp); }

// ---------------------------------------------------------------- by hand
void Session::closeStep()
{
    wheelUntil_ = 0.0;
    history_[slot_].close(around());
}
void Session::write(int param, float value)
{
    const ParamInfo& p = kParamInfo[param];
    value = std::clamp(value, p.min, p.max);
    if (param == kPitchShift) value = std::round(value);   // whole semitones
    if (param == kInterface) { value = 0.1f * std::round(10.0f * value); interfaceTurnedAt_ = host_.now(); }
    if (values_[param] != value) {
        // tuner and quality do not belong to the sound
        if (param != kTunerOn && param != kTunerMute && param != kQuality) history_[slot_].change(param, values_[param], value);
        values_[param] = value;
        host_.send(param, value);
        checkPresetModified();
    }
    host_.repaint();
}
void Session::take(int param)
{
    if (param == kInput || param == kInterface) endAuto();
    if (held_.empty()) {
        closeStep();
        history_[slot_].open(name(param), around());
    }
    held_.push_back(param);
    host_.held(param, true);
}
void Session::turn(int param, float value) { write(param, value); }
void Session::letGo()
{
    for (int p : held_) host_.held(p, false);
    held_.clear();
    closeStep();
    host_.repaint();
}
void Session::set(int param, float value)
{
    take(param);
    write(param, value);
    letGo();
}
void Session::nudge(int param, float value)
{
    if (param == kInput || param == kInterface) endAuto();
    if (wheelUntil_ <= 0.0 || wheelParam_ != param) {
        closeStep();
        history_[slot_].open(name(param), around());
        wheelParam_ = param;
    }
    wheelUntil_ = host_.now() + kWheelPause;
    host_.held(param, true);
    write(param, value);
    host_.held(param, false);
}

void Session::setAmp(int model, int cabinet, bool wheel)
{
    if (wheel) {   // the step stays open for the next notch
        nudge(kAmpModel, static_cast<float>(model));
        if (cabinet < 0) return;
        host_.held(kCabinet, true);
        write(kCabinet, static_cast<float>(cabinet));
        host_.held(kCabinet, false);
        return;
    }
    take(kAmpModel);
    if (cabinet >= 0) take(kCabinet);
    write(kAmpModel, static_cast<float>(model));
    if (cabinet >= 0) write(kCabinet, static_cast<float>(cabinet));
    letGo();
}

// ---------------------------------------------------------------- order of the pedals
void Session::setOrder(const PedalOrder& o)
{
    const PedalOrder was = order();
    if (o == was) return;
    AmpParams p = settings();
    setPedalOrder(p, o);
    closeStep();
    history_[slot_].open(o.usual() == was.usual() ? "Order of the pedals" : "Pedals on the board", around());
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
        if (!isOrderParam(i) || values_[i] == p[i]) continue;
        host_.held(i, true);
        write(i, p[i]);
        host_.held(i, false);
    }
    closeStep();
    host_.repaint();
}
void Session::placePedal(int pedal, int to)
{
    PedalOrder o = order();
    const int last = static_cast<int>(o.size()) - (o.find(pedal) >= 0 || o.size() == static_cast<size_t>(kBoardRoom) ? 1 : 0);
    if (pedal < 0 || pedal >= kNumPedals || to > last) return;
    o.place(pedal, to);
    setOrder(o);
}
void Session::usePedal(int pedal)
{
    PedalOrder o = order();
    if (pedal < 0 || pedal >= kNumPedals || o.find(pedal) >= 0) return;
    AmpParams p = settings();
    if (!putOn(o, pedal, p)) { say("The board is full. Drag the pedal onto the one it is to replace"); return; }
    setPedalOrder(p, o);
    p[kPedalPlaces[pedal].onParam] = 1.0f;
    closeStep();
    history_[slot_].open("Pedals on the board", around());
    applyValues(p);
    closeStep();
    host_.repaint();
}
void Session::setStays(int pedal, bool on)
{
    if (stays(pedal) == on) return;
    staying_ ^= 1u << pedal;
    std::string error;
    if (!settings_.setStayingPedal(pedalKey(pedal), on, error)) say(error, true);
    else say(on ? "Stays on the board with every preset" : "Comes with the presets that use it");
    host_.repaint();
}
// to its usual place. On a full board one that is off makes room, but none that is to stay
bool Session::putOn(PedalOrder& o, int pedal, const AmpParams& p) const noexcept
{
    if (o.size() >= static_cast<size_t>(kBoardRoom)) {
        int away = -1;
        for (int k : o) if (p[kPedalPlaces[k].onParam] <= 0.5f && !stays(k)) away = k;
        if (away < 0) return false;
        o.putAway(away);
    }
    o.putOn(pedal, o.usualPlace(pedal));
    return true;
}

// ---------------------------------------------------------------- undo
void Session::applyStep(const HistoryStep& s, bool back)
{
    for (const HistoryStep::Change& c : s.changes) {
        host_.held(c.param, true);
        write(c.param, back ? c.before : c.after);   // no step is open: this is not recorded
        host_.held(c.param, false);
    }
    const HistoryStep::Around& to = back ? s.before : s.after;
    if (to.irFile != irFile_) setIr(to.irFile);
    if (to.preset != presetId(preset_)) {
        if (!selectPreset(to.preset)) { preset_ = -1; modified_ = false; }
        storePresetName();
    }
    say((back ? "Undone: " : "Done again: ") + s.name);
}
void Session::undo()
{
    if (isHeld() || !canUndo()) return;
    endAuto();
    closeStep();
    if (canUndo()) applyStep(history_[slot_].undo(), true);
}
void Session::redo()
{
    if (isHeld() || !canRedo()) return;
    endAuto();
    closeStep();
    if (canRedo()) applyStep(history_[slot_].redo(), false);
}

// ---------------------------------------------------------------- presets
const char* Session::presetName(int i) const
{
    if (i >= 0 && i < kNumPresets) return kPresets[i].name;
    return isUser(i) ? user_[static_cast<size_t>(i - kNumPresets)].name.c_str() : "Custom";
}
// "factory/<name>", "user/<name>": how a preset is called in projects and settings
std::string Session::presetId(int i) const { return i < 0 ? std::string() : (isUser(i) ? "user/" : "factory/") + std::string(presetName(i)); }
int Session::findPresetId(const std::string& id) const
{
    const size_t slash = id.find('/');
    const std::string kind = id.substr(0, slash), name = slash == std::string::npos ? std::string() : id.substr(slash + 1);
    if (kind == "factory") return findPreset(name.c_str());
    if (kind == "user")
        for (size_t i = 0; i < user_.size(); ++i)
            if (user_[i].name == name) return kNumPresets + static_cast<int>(i);
    return -1;
}
bool Session::presetParams(int index, AmpParams& p) const
{
    if (index < 0 || index >= numPresets()) return false;
    p = settings();
    if (index < kNumPresets) {
        applyPreset(p, index);
        return true;
    }
    std::string name, ir;
    return loadUserPreset(user_[static_cast<size_t>(index - kNumPresets)].file, p, name, ir);
}

void Session::refreshUserPresets()
{
    const std::string current = isUser(preset_) ? presetName(preset_) : "";
    user_ = listUserPresets();
    if (!current.empty()) preset_ = findPresetId("user/" + current);
    userAmps_.assign(user_.size(), 0);
    for (size_t i = 0; i < user_.size(); ++i) {
        AmpParams p;
        std::string name, ir;
        if (loadUserPreset(user_[i].file, p, name, ir)) userAmps_[i] = std::clamp(static_cast<int>(p[kAmpModel] + 0.5f), 0, kNumAmps - 1);
    }
    settings_.read();
    listPresets();
}
void Session::listPresets()
{
    std::vector<PresetItem> items;
    for (int i = 0; i < kNumPresets; ++i)
        items.push_back({ i, kPresets[i].folder, kPresets[i].name, static_cast<int>(kPresets[i].params[kAmpModel] + 0.5f), false });
    for (size_t i = 0; i < user_.size(); ++i) items.push_back({ kNumPresets + static_cast<int>(i), kUserFolder, user_[i].name, userAmps_[i], true });
    ordered_ = inOrder(items);
    styles_ = presetStyles(ordered_);
    findFavourites();
}
// the favourites that exist, in the order in which they were added
void Session::findFavourites()
{
    favourites_.clear();
    for (const std::string& id : settings_.favourites()) {
        const int i = findPresetId(id);
        if (i >= 0 && !isFavourite(i)) favourites_.push_back(i);
    }
    search(query_);
}
bool Session::isFavourite(int i) const { return std::find(favourites_.begin(), favourites_.end(), i) != favourites_.end(); }
void Session::toggleFavourite(int i)
{
    if (i < 0) return;
    const bool on = !isFavourite(i);
    if (!on && i == preset_) {   // the arrows go on from this place
        const auto it = std::find(found_.begin(), found_.end(), i);
        if (it != found_.end()) at_ = static_cast<size_t>(it - found_.begin());
    }
    std::string error;
    // a preset that was renamed since: take away the line with the old name, too
    std::vector<std::string> ids { presetId(i) };
    for (const std::string& id : settings_.favourites())
        if (!on && id != ids[0] && findPresetId(id) == i) ids.push_back(id);
    bool ok = true;
    for (const std::string& id : ids) ok = settings_.setFavourite(id, on, error) && ok;
    if (!ok) say(error, true);
    settings_.read();
    findFavourites();
    host_.repaint();
}
void Session::search(const PresetQuery& q)
{
    if (!(query_ == q)) at_ = 0;   // the arrows begin at the top of a new list
    query_ = q;
    found_ = findPresets(ordered_, favourites_, kAmpLabels, kNumAmps, q);
}
// what the browser shows, or all presets if that is nothing
void Session::stepPreset(int dir)
{
    if (!found_.empty()) { loadPreset(stepInList(found_, preset_, dir, at_)); return; }
    std::vector<int> all;
    for (const PresetItem& it : ordered_) all.push_back(it.index);
    size_t at = 0;
    loadPreset(stepInList(all, preset_, dir, at));
}

void Session::applyValues(const AmpParams& p)
{
    const auto send = [&](int i) {
        if (isGlobalParam(i) || values_[i] == p[i]) return;
        host_.held(i, true);
        write(i, p[i]);
        host_.held(i, false);
    };
    send(kLegacyEngine);   // first the scales of the knobs, then their values
    send(kLegacyCircuit);
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) send(i);
}
// A project from an older version: its knobs go to where they mean the same on the scales of today, once, when the
// host has sent them all
void Session::oldProjectIdle(double t)
{
    AmpParams p = settings();
    if (!onOldScales(p)) { oldSince_ = 0.0; return; }
    if (oldSince_ <= 0.0) oldSince_ = t;
    if (isHeld() || (t < valueAt_ + 0.3 && t < oldSince_ + 1.0)) return;
    closeStep();
    convertScales(p);
    applyValues(p);
    history_[0].clear();
    history_[1].clear();
    oldSince_ = 0.0;
    say("Older project: same sound, knobs moved to the new scales");
}
void Session::loadPreset(int index)
{
    if (index < 0 || index >= numPresets()) return;
    AmpParams p = settings();
    std::string name, ir;
    if (index < kNumPresets) {
        applyPreset(p, index);
    } else if (!loadUserPreset(user_[static_cast<size_t>(index - kNumPresets)].file, p, name, ir)) {
        say("Cannot read this preset", true);
        refreshUserPresets();
        return;
    }
    if (staying_ != 0) {
        PedalOrder o = pedalOrder(p);
        for (int pedal = 0; pedal < kNumPedals; ++pedal) if (stays(pedal) && o.find(pedal) < 0) putOn(o, pedal, p);
        setPedalOrder(p, o);
    }
    closeStep();
    history_[slot_].open(std::string("Preset ") + presetName(index), around());
    applyValues(p);
    if (!ir.empty() && static_cast<int>(p[kCabinet] + 0.5f) == kCabUserIr) setIr(ir);
    preset_ = index;
    presetValues_ = p;
    modified_ = false;
    storePresetName();
    closeStep();
    host_.repaint();
}

// shows the preset with this id without loading it
bool Session::selectPreset(const std::string& id)
{
    const int found = findPresetId(id);
    AmpParams p;
    if (found < 0 || !presetParams(found, p)) return false;
    preset_ = found;
    presetValues_ = p;
    checkPresetModified();
    return true;
}
void Session::checkPresetModified()
{
    if (preset_ < 0) return;
    bool mod = false;
    AmpParams now = settings();
    convertScales(now);
    for (int i = 0; i < static_cast<int>(kNumInputParams) && !mod; ++i) {
        if (isGlobalParam(i) || isOrderParam(i) || std::fabs(presetValues_[i] - now[i]) <= 1e-3f) continue;
        // loaded before INTERFACE was set (or the other way round): still the same preset
        if (i == kOutput && preset_ < kNumPresets
            && (std::fabs(presetOutput(preset_, 0.0) - now[i]) <= 1e-3f || std::fabs(presetOutput(preset_, 1.0) - now[i]) <= 1e-3f)) continue;
        mod = true;
    }
    // the same preset as long as one hears no other order: pedals that are off may stand anywhere
    modified_ = mod || !sameOrderOfThoseOn(now, pedalOrder(now), pedalOrder(presetValues_));
}
// remember the shown preset in the project
void Session::storePresetName()
{
    searchPresetAt_ = 0.0;
    host_.store("preset", presetId(preset_).c_str());
}

// the preset stored with the project. An empty or unknown name (projects of older versions): look for a
// preset with exactly these settings, once the host has sent all of them (see idle)
void Session::restorePreset(const std::string& id)
{
    firstName_ = !nameHeard_ && id.empty();
    nameHeard_ = true;
    if (id != presetId(preset_)) {   // another project: there is nothing to go back to
        history_[0].clear();
        history_[1].clear();
    }
    searchPresetAt_ = selectPreset(id) ? 0.0 : host_.now() + 0.3;
    host_.repaint();
}
void Session::searchPreset()
{
    searchPresetAt_ = 0.0;
    preset_ = -1;
    modified_ = false;
    for (int i = 0; i < numPresets() && preset_ < 0; ++i) {
        AmpParams p;
        if (!presetParams(i, p)) continue;
        presetValues_ = p;
        preset_ = i;
        checkPresetModified();
        if (modified_) { preset_ = -1; modified_ = false; }
    }
    host_.repaint();
}

// The host says that this program was loaded. VST3 hosts also say so after opening a project, about a program
// whose settings are long gone: it only counts if the settings are those of the program now, and no longer
// those of the preset that is shown (called until the host has sent all of them)
void Session::hostProgram(int index)
{
    if (index < 0 || index >= kNumPresets) return;
    program_ = index;
    programUntil_ = host_.now() + 1.0;
}
void Session::checkProgram()
{
    AmpParams p;
    if ((preset_ < 0 || modified_) && preset_ != program_ && presetParams(program_, p)) {
        const int shown = preset_;
        const AmpParams values = presetValues_;
        const bool modified = modified_;
        preset_ = program_;
        presetValues_ = p;
        checkPresetModified();
        if (!modified_) {
            program_ = -1;
            host_.repaint();
            return;
        }
        preset_ = shown;
        presetValues_ = values;
        modified_ = modified;
    }
    if (host_.now() > programUntil_) program_ = -1;
}

// ---- own presets
std::string Session::suggestedName() const
{
    if (isUser(preset_)) return presetName(preset_);
    for (int n = 1; n < 1000; ++n) {
        const std::string s = print("My Preset %02d", n);
        bool taken = userPresetFileExists(s);
        for (const UserPreset& u : user_) taken = taken || u.name == s;
        if (!taken) return s;
    }
    return std::string();
}
void Session::savePreset(const std::string& typed)
{
    const std::string name = sanitizePresetName(typed);
    if (name.empty()) { say("Enter a name first"); return; }
    AmpParams p = settings();
    convertScales(p);
    fs::path file;
    std::string error;
    if (!saveUserPreset(name, p, userCabinet() ? irFile_ : std::string(), file, error)) {
        say("Not saved: " + error, true);
        return;
    }
    closeStep();
    refreshUserPresets();
    preset_ = findPresetId("user/" + name);
    presetValues_ = p;
    modified_ = false;
    storePresetName();
    say("Saved: " + name);
}
void Session::deletePreset(int i)
{
    if (!isUser(i)) return;
    const std::string name = presetName(i);
    if (!deleteUserPreset(user_[static_cast<size_t>(i - kNumPresets)].file)) {
        say("Cannot delete " + name, true);
        return;
    }
    if (isFavourite(i)) toggleFavourite(i);
    const bool shown = i == preset_;
    if (shown) preset_ = -1;
    refreshUserPresets();
    if (shown) storePresetName();
    say("Deleted: " + name);
}

// ---------------------------------------------------------------- A/B
CompareSlot Session::playing() const
{
    CompareSlot s;
    s.used = true;
    s.params = settings();
    s.preset = presetId(preset_);
    s.irFile = irFile_;
    return s;
}
void Session::switchSlot(int to)
{
    if (to == slot_) return;
    closeStep();
    const CompareSlot now = playing(), next = other_.used ? other_ : now;   // B starts as a copy of A
    other_ = now;
    slot_ = to;
    applyValues(next.params);
    if (next.irFile != irFile_) setIr(next.irFile);
    if (!selectPreset(next.preset)) { preset_ = -1; modified_ = false; }
    storePresetName();
    host_.store("compare", compareText(slot_, other_).c_str());
    host_.repaint();
}
void Session::copySlot()
{
    closeStep();
    other_ = playing();
    history_[1 - slot_].clear();
    host_.store("compare", compareText(slot_, other_).c_str());
    say(slot_ == 0 ? "A copied to B" : "B copied to A");
}

// ---------------------------------------------------------------- cabinet file
std::string Session::irName() const
{
    const size_t p = irFile_.find_last_of("/\\");
    return p == std::string::npos ? irFile_ : irFile_.substr(p + 1);
}
std::string Session::irFolder() const
{
    const size_t p = irFile_.find_last_of("/\\");
    return p == std::string::npos ? std::string() : irFile_.substr(0, p);
}
void Session::setIr(const std::string& file)
{
    irFile_ = file;
    host_.store("ir_file", file.c_str());
    host_.repaint();
}
void Session::loadIr(const std::string& file)
{
    if (file.empty()) return;
    closeStep();
    history_[slot_].open("Load IR", around());
    setIr(file);
    host_.held(kCabinet, true);
    write(kCabinet, static_cast<float>(kCabUserIr));
    host_.held(kCabinet, false);
    closeStep();
    // the plugin reads the file by itself, but its answer only arrives while the host plays audio
    std::string error;
    if (checkIr(file.c_str(), host_.sampleRate(), error)) say("IR loaded");
    else say("Cannot load IR: " + error, true);
}
void Session::removeIr()
{
    if (irFile_.empty()) return;
    closeStep();
    history_[slot_].open("Remove IR", around());
    setIr(std::string());
    closeStep();
    say("IR removed");
}

// ---------------------------------------------------------------- INTERFACE for new projects
// the last value set by hand, in whatever project
bool Session::rememberInterface(std::string& error)
{
    if (interfaceTurnedAt_ == 0.0) return true;
    interfaceTurnedAt_ = 0.0;
    return settings_.setInterfaceLevel(values_[kInterface], error);
}
// nothing is set in this project yet
bool Session::untouched() const
{
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
        const ParamInfo& p = kParamInfo[i];
        if (std::fabs(values_[i] - p.def) > 1e-3f * (p.max - p.min)) return false;
    }
    return irFile_.empty() && !other_.used;
}
// The window of a new instance is open for the first time: it takes over the INTERFACE of the last project.
// The name of the preset goes into the project, so that this never happens again to the same instance
void Session::setUpNewInstance()
{
    firstName_ = false;
    if (!untouched() || preset_ < 0 || interfaceTurnedAt_ > 0.0) return;
    settings_.read();
    const float level = settings_.interfaceLevel();
    if (level >= kInterfaceOff) {
        set(kInterface, level);
        interfaceTurnedAt_ = 0.0;
        say(print("INTERFACE %.1f dBu, as last time", level));
    }
    askInterface_ = !settings_.interfaceAnswered();
    loadPreset(preset_);   // with the interface set, some have a lower OUTPUT
    history_[slot_].clear();
}

void Session::answerInterface(bool without)
{
    askInterface_ = false;
    std::string error;
    if (without && !settings_.setInterfaceLevel(0.0f, error)) say(error, true);
    host_.repaint();
}

// ---------------------------------------------------------------- input: level and gate
double Session::guitarVolts() const
{
    const float peak = std::fmax(hintPeak_, values_[kMeterIn]);
    return values_[kInterface] < kInterfaceOff || peak < -40.0f ? 0.0 : dbToGain(peak) * fullScaleVolts(values_[kInterface]);
}
Session::Hint Session::inputHint() const
{
    const float peak = std::fmax(hintPeak_, values_[kMeterIn]);
    const bool quiet = peak < -40.0f;
    if (peak - values_[kInput] > -0.1f) return { "The interface clips", Mood::Bad };   // itself, in front of INPUT
    if (values_[kInterface] >= kInterfaceOff) {   // the real voltage of the guitar is known
        if (std::fabs(values_[kInput]) > 0.05f) return { "Real level: INPUT at 0", Mood::Warn };
        if (guitarVolts() > kGuitarMost) return { "Is the gain of the interface at its minimum?", Mood::Warn };
        return quiet ? Hint { "Play to check the input", Mood::Neutral } : Hint { "Real level of the guitar", Mood::Good };
    }
    if (quiet) return { "Play to check the input", Mood::Neutral };
    if (peak < kGoodLow) return { "Input low: raise INPUT", Mood::Warn };
    if (peak > kGoodHigh) return { "Input hot: lower INPUT", Mood::Warn };
    return { "Input level good", Mood::Good };
}
void Session::toggleGate()
{
    if (gateOn()) {
        gateWas_ = values_[kGate];
        set(kGate, kParamInfo[kGate].min);
    } else {
        set(kGate, gateWas_);
    }
}
void Session::learn()
{
    endAuto();
    learnStart_ = learnStart_ > 0.0 ? 0.0 : host_.now();
    learnMax_ = -120.0f;
    gateNote_.clear();
    host_.repaint();
}
float Session::learnProgress() const { return learning() ? static_cast<float>(std::clamp((host_.now() - learnStart_) / kLearnTime, 0.0, 1.0)) : 0.0f; }
void Session::gateIdle(double t)
{
    const float v = values_[kMeterNoise];
    // falls at once, creeps up slowly: playing hardly moves it
    const float dt = static_cast<float>(t - noiseTime_);
    if (dt < 0.1f) return;
    noiseTime_ = t;
    const float next = v < noiseFloor_ ? v : std::fmin(v, noiseFloor_ + 0.7f * std::fmin(dt, 1.0f));
    if (std::fabs(next - noiseShown_) >= 0.5f) { noiseShown_ = next; host_.repaint(); }
    noiseFloor_ = next;

    if (!gateNote_.empty() && t > gateNoteUntil_) { gateNote_.clear(); host_.repaint(); }
    if (!learning()) return;
    host_.repaint();   // progress bar
    const double run = t - learnStart_;
    if (run < kLearnWait) return;
    learnMax_ = std::fmax(learnMax_, v);
    if (run < kLearnTime) return;
    learnStart_ = 0.0;
    gateNoteUntil_ = t + 4.0;
    if (learnMax_ > NoiseGate::kLearnLoud) gateNote_ = "Too loud, mute the strings";
    else if (learnMax_ < -110.0f) gateNote_ = "No input signal";
    else {
        set(kGate, static_cast<float>(NoiseGate::learnedThreshold(learnMax_)));
        noiseFloor_ = noiseShown_ = learnMax_;
        gateNote_ = "Threshold set";
    }
}

// ---- AUTO
// INPUT is 0 meanwhile, so that the meter shows what the interface gives; that is nothing to undo
void Session::autoInput()
{
    autoNote_.text.clear();
    host_.repaint();
    if (autoStart_ > 0.0) { endAuto(); return; }
    if (values_[kInterface] >= kInterfaceOff) return;
    learnStart_ = 0.0;
    closeStep();
    autoWas_ = values_[kInput];
    autoStart_ = host_.now();
    autoHeard_ = 0.0;
    autoPeak_ = -120.0f;
    host_.held(kInput, true);
    write(kInput, 0.0f);
    host_.held(kInput, false);
}
void Session::endAuto()
{
    if (autoStart_ <= 0.0) return;
    autoStart_ = 0.0;
    closeStep();
    host_.held(kInput, true);
    write(kInput, autoWas_);
    host_.held(kInput, false);
}
float Session::autoProgress() const { return autoHeard_ > 0.0 ? static_cast<float>(std::clamp((host_.now() - autoHeard_) / kAutoTime, 0.0, 1.0)) : 0.0f; }
void Session::autoIdle(double t)
{
    if (!autoNote_.text.empty() && t > autoNoteUntil_) { autoNote_.text.clear(); host_.repaint(); }
    if (autoStart_ <= 0.0) return;
    if (values_[kInterface] >= kInterfaceOff) { endAuto(); return; }   // set by the host
    host_.repaint();   // progress bar
    const float v = values_[kMeterIn];
    const bool news = std::exchange(meterNews_, false);   // a host that is not running leaves the last level standing
    const double run = t - autoStart_ - kAutoSettle;
    if (run < 0.0) { autoRest_ = v; return; }
    const auto finish = [&](const std::string& text, Mood mood) {
        endAuto();
        autoNote_ = { text, mood };
        autoNoteUntil_ = t + kAutoNoteTime;
    };
    // louder than what is left on the meter of the time with the INPUT of before
    if (news && v > autoRest_ - kMeterFall * static_cast<float>(run) + 1.0f) {
        if (v > -0.1f) { finish("The interface clips: turn its gain down, then AUTO again", Mood::Bad); return; }
        autoPeak_ = std::fmax(autoPeak_, v);
        if (autoHeard_ <= 0.0 && v > kAutoNote) autoHeard_ = t;
    }
    if (autoHeard_ <= 0.0) {
        if (run > kAutoPatience) finish("Nothing heard: is the guitar plugged in?", Mood::Warn);
        return;
    }
    if (t < autoHeard_ + kAutoTime) return;
    const float input = 0.5f * std::round(2.0f * (kAutoTarget - autoPeak_));
    if (input > kParamInfo[kInput].max) { finish("Too quiet: turn the gain of the interface up, then AUTO again", Mood::Warn); return; }
    finish("INPUT is set to " + text(kInput, input), Mood::Good);
    set(kInput, input);   // one step to undo
    hintPeak_ = std::fmax(autoPeak_ + input, values_[kMeterIn]);   // the hint goes by these strokes, too
    hintAt_ = t;
}

// ---------------------------------------------------------------- window
void Session::setTubeGlow(int g)
{
    glow_ = std::clamp(g, 0, 2);
    std::string error;
    if (!settings_.setTubeGlow(glow_, error)) say(error, true);
    host_.repaint();
}
void Session::setInsideRate(int perSecond)
{
    std::string error;
    if (!settings_.setInsideRate(perSecond, error)) say(error, true);
    insideRate_ = perSecond;
    host_.repaint();
}
void Session::setCabinetFollows(bool on)
{
    cabinetFollows_ = on;
    std::string error;
    if (!settings_.setCabinetFollows(on, error)) say(error, true);
    host_.repaint();
}
void Session::setWindowSize(int percent)
{
    std::string error;
    if (!settings_.setWindowSize(percent, error)) say(error, true);
}
void Session::say(const std::string& text, bool error)
{
    message_ = text;
    messageIsError_ = error;
    messageUntil_ = host_.now() + kMessageTime;
    host_.repaint();
}

// ---------------------------------------------------------------- from the host
bool Session::hostValue(int param, float value, float pixels)
{
    if (param < 0 || param >= static_cast<int>(kNumParams)) return false;
    if (param < static_cast<int>(kNumInputParams)) {
        if (values_[param] == value) return false;
        // the host turns it: that counts, AUTO gives up (some send back what they got, rounded)
        if (param == kInput && std::fabs(values_[param] - value) > 0.02f) autoStart_ = 0.0;
        values_[param] = value;
        valueAt_ = host_.now();
        checkPresetModified();
        return true;
    }
    if (param == kMeterIn) meterNews_ = true;
    float least = 0.5f;
    switch (param) {
    case kMeterIn: case kMeterOut:
        least = param == kMeterIn && autoStart_ > 0.0 ? 0.05f : 66.0f / std::fmax(pixels, 1.0f);   // one pixel (66 dB over their height)
        break;
    case kMeterTuner: least = std::fmax(0.0005f * value, 0.01f); break;
    case kMeterIr: case kMeterGate: least = 0.1f; break;
    case kMeterNoise: case kMeterComp: case kMeterRadio: least = 0.2f; break;
    default: break;
    }
    if (std::fabs(values_[param] - value) < least) return false;
    values_[param] = value;
    return true;
}
void Session::hostText(const std::string& key, const std::string& text)
{
    if (key == "ir_file") irFile_ = text;
    else if (key == "preset") restorePreset(text);
    else if (key == "compare") readCompareText(text, slot_, other_);
    host_.repaint();
}
void Session::idle()
{
    const double t = host_.now();
    if (!message_.empty() && t > messageUntil_) { message_.clear(); host_.repaint(); }
    if (wheelUntil_ > 0.0 && t > wheelUntil_ && !isHeld()) { closeStep(); host_.repaint(); }
    if (program_ >= 0) checkProgram();
    oldProjectIdle(t);
    if (searchPresetAt_ > 0.0 && t > searchPresetAt_) {
        searchPreset();
        if (firstName_) setUpNewInstance();   // no name in the project
    }
    if (interfaceTurnedAt_ > 0.0 && !isHeld() && t > interfaceTurnedAt_ + 0.5) {
        std::string error;
        if (!rememberInterface(error)) say(error, true);
    }
    const float in = values_[kMeterIn];
    if (in >= hintPeak_) { hintPeak_ = in; hintAt_ = t; }
    else if (t > hintAt_ + kHintHold) { hintPeak_ = in; hintAt_ = t; host_.repaint(); }
    gateIdle(t);
    autoIdle(t);
}
void Session::closing()
{
    endAuto();
    std::string error;
    rememberInterface(error);
}

} // namespace bf
