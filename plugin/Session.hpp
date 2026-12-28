// Bluesglow – everything the window knows and does, without a single line about how it looks:
// values, presets, favourites, A/B compare, undo, the user cabinet, INTERFACE, LEARN of the gate
//
// The window calls it for every click; it talks to the host through SessionHost. Used by the tests, too.
#pragma once

#include "CompareSlots.hpp"
#include "History.hpp"
#include "Params.hpp"
#include "PedalOrder.hpp"
#include "PresetList.hpp"
#include "UserPresets.hpp"
#include "UserSettings.hpp"

#include <string>
#include <vector>

namespace bf {

// what the session needs from the plugin format
class SessionHost {
public:
    virtual ~SessionHost() = default;
    virtual void held(int param, bool on) = 0;                    // a control is taken / let go (automation)
    virtual void send(int param, float value) = 0;
    virtual void store(const char* key, const char* text) = 0;    // texts that belong to the project
    virtual void repaint() noexcept = 0;
    virtual double now() const = 0;                               // s
    virtual double sampleRate() const = 0;
};

class Session {
public:
    explicit Session(SessionHost& host);

    // ---------------------------------------------------------------- values
    float value(int param) const noexcept { return values_[param]; }
    bool on(int param) const noexcept { return values_[param] > 0.5f; }
    int choice(int param) const noexcept;               // of a list, always a valid one
    AmpParams settings() const noexcept;
    static bool logarithmic(int param) noexcept;        // control with more room for the small values
    float position(int param) const noexcept;           // 0 .. 1 on the way of the control
    static float positionOf(int param, float value) noexcept;
    static float valueAt(int param, float position) noexcept;
    static float defaultOf(int param) noexcept { return kParamInfo[param].def; }
    std::string text(int param) const { return text(param, values_[param]); }
    std::string text(int param, float value) const;
    std::string name(int param) const;                  // "Contour" where the amp calls its Presence so
    bool ampInUse(int amp) const noexcept;              // as amp A or as amp B of the dual amp

    // ---------------------------------------------------------------- by hand
    void take(int param);                               // a control is taken, turned and let go: one step to undo
    void turn(int param, float value);
    void letGo();
    void set(int param, float value);                   // at once
    void nudge(int param, float value);                 // with the wheel: many small steps are one to undo
    void toggle(int param) { set(param, on(param) ? 0.0f : 1.0f); }
    void setAmp(int model, int cabinet, bool wheel);    // both are one step to undo; cabinet below 0: stays as it is
    bool isHeld() const noexcept { return !held_.empty(); }

    // ---------------------------------------------------------------- order of the pedals
    PedalOrder order() const noexcept { return pedalOrder(settings()); }
    void setOrder(const PedalOrder& o);
    void placePedal(int pedal, int to);                 // to a place on the board, below 0: onto the shelf (PedalOrder::place)
    void usePedal(int pedal);                           // from the shelf to its usual place, and on
    // pedals that stay on the board: a preset brings only the ones it uses, and these
    bool stays(int pedal) const noexcept { return (staying_ >> pedal & 1u) != 0; }
    void setStays(int pedal, bool on);

    // ---------------------------------------------------------------- undo
    bool canUndo() const noexcept { return history_[slot_].canUndo(); }
    bool canRedo() const noexcept { return history_[slot_].canRedo(); }
    void undo();
    void redo();

    // ---------------------------------------------------------------- presets
    int numPresets() const { return kNumPresets + static_cast<int>(user_.size()); }
    bool isUser(int i) const { return i >= kNumPresets && i < numPresets(); }
    const char* presetName(int i) const;
    int preset() const noexcept { return preset_; }     // -1: none
    bool modified() const noexcept { return modified_; }
    const std::vector<PresetItem>& allPresets() const noexcept { return ordered_; }
    const std::vector<std::string>& styles() const noexcept { return styles_; }
    const std::vector<int>& found() const noexcept { return found_; }   // what the browser shows
    const PresetQuery& query() const noexcept { return query_; }
    void search(const PresetQuery& q);
    void loadPreset(int index);
    void stepPreset(int dir);
    void refreshUserPresets();
    bool isFavourite(int i) const;
    void toggleFavourite(int i);
    std::string suggestedName() const;                  // for SAVE
    bool replaces(const std::string& name) const { return userPresetFileExists(name); }
    void savePreset(const std::string& name);
    void deletePreset(int i);

    // ---------------------------------------------------------------- A/B
    int slot() const noexcept { return slot_; }
    void switchSlot(int to);
    void copySlot();

    // ---------------------------------------------------------------- cabinet file
    const std::string& irFile() const noexcept { return irFile_; }
    std::string irName() const;                         // without the folders
    std::string irFolder() const;
    bool userCabinet() const noexcept { return choice(kCabinet) == kCabUserIr; }
    bool irActive() const noexcept { return userCabinet() && !irFile_.empty(); }
    bool irFailed() const noexcept { return values_[kMeterIr] > 1.5f; }
    void loadIr(const std::string& file);
    void removeIr();

    // ---------------------------------------------------------------- input: level and gate
    enum class Mood { Neutral, Good, Warn, Bad };
    struct Hint { std::string text; Mood mood; };
    Hint inputHint() const;
    float loudest() const noexcept { return hintPeak_; } // note of the last seconds, dBFS
    // a new project of someone who has never set INTERFACE: the window points at it, until the answer
    bool asksForInterface() const noexcept { return askInterface_ && values_[kInterface] < kInterfaceOff; }
    void answerInterface(bool without);                 // true: never ask again
    // AUTO: one plays as hard as one ever does, then INPUT is set so that this is just right. Once: it does
    // not move while one plays. Not with INTERFACE set, the real level needs no INPUT
    void autoInput();                                   // starts, or gives up
    enum class Auto { Off, Waiting, Listening };        // for the first note, to the playing
    Auto autoState() const noexcept { return autoStart_ <= 0.0 ? Auto::Off : autoHeard_ <= 0.0 ? Auto::Waiting : Auto::Listening; }
    float autoProgress() const;                         // 0 .. 1
    const Hint& autoNote() const noexcept { return autoNote_; }   // what came out of it, for some seconds
    double guitarVolts() const;                         // peak, 0: too quiet or INTERFACE not set
    bool gateOn() const noexcept { return values_[kGate] > -89.5f; }
    void toggleGate();
    void learn();                                       // starts, or gives up
    bool learning() const noexcept { return learnStart_ > 0.0; }
    float learnProgress() const;                        // 0 .. 1
    float noise() const noexcept { return noiseShown_; }
    const std::string& gateNote() const noexcept { return gateNote_; }

    // ---------------------------------------------------------------- window
    int tubeGlow() const noexcept { return glow_; }
    void setTubeGlow(int g);
    int insideRate() const noexcept { return insideRate_; }   // numbers per second in "Inside the Amp"
    void setInsideRate(int perSecond);
    bool cabinetFollows() const noexcept { return cabinetFollows_; }
    void setCabinetFollows(bool on);
    int windowSize() const { return settings_.windowSize(); }
    void setWindowSize(int percent);

    void say(const std::string& text, bool error = false);
    const std::string& message() const noexcept { return message_; }
    bool messageIsError() const noexcept { return messageIsError_; }

    // ---------------------------------------------------------------- from the host
    // true if this can be seen: pixels is the height of the level meters
    bool hostValue(int param, float value, float pixels);
    void hostProgram(int index);
    void hostText(const std::string& key, const std::string& text);
    void idle();
    void closing();

private:
    HistoryStep::Around around() const { return { presetId(preset_), irFile_ }; }
    void closeStep();
    void write(int param, float value);                 // to the host, and into the open step
    void applyValues(const AmpParams& p);
    void oldProjectIdle(double t);
    void applyStep(const HistoryStep& s, bool back);
    void setIr(const std::string& file);
    bool putOn(PedalOrder& o, int pedal, const AmpParams& p) const noexcept;

    std::string presetId(int i) const;
    int findPresetId(const std::string& id) const;
    bool presetParams(int index, AmpParams& p) const;
    bool selectPreset(const std::string& id);
    void searchPreset();
    void restorePreset(const std::string& id);
    void storePresetName();
    void checkPresetModified();
    void checkProgram();
    void listPresets();
    void findFavourites();

    bool rememberInterface(std::string& error);
    bool untouched() const;
    void setUpNewInstance();
    CompareSlot playing() const;
    void gateIdle(double t);
    void autoIdle(double t);
    void endAuto();                                     // INPUT as it was before

    SessionHost& host_;
    float values_[kNumParams];
    double valueAt_ = 0.0, oldSince_ = 0.0;   // the last value from the host; since when they are those of an older version

    // hand
    std::vector<int> held_;
    History history_[2];                  // of the sounds A and B
    double wheelUntil_ = 0.0;             // > 0: the open step belongs to the wheel on wheelParam_
    int wheelParam_ = -1;

    // presets
    std::vector<UserPreset> user_;
    std::vector<int> userAmps_;
    std::vector<PresetItem> ordered_;
    std::vector<std::string> styles_;
    std::vector<int> found_;
    PresetQuery query_;
    size_t at_ = 0;                       // place of the current preset in found_
    UserSettings settings_;
    std::vector<int> favourites_;
    int preset_ = -1;                     // index into factory + user list, -1 = none
    AmpParams presetValues_;
    bool modified_ = false;
    bool nameHeard_ = false, firstName_ = false;   // the name of the preset in the project has arrived; it is the first one
    int program_ = -1;                    // the host says that this program was loaded, see checkProgram()
    double programUntil_ = 0.0;
    double searchPresetAt_ = 0.0;         // time of the search for a preset by its settings (0: none)

    int slot_ = 0;                        // that is playing (0 = A, 1 = B)
    CompareSlot other_;
    std::string irFile_;
    bool askInterface_ = false;
    double interfaceTurnedAt_ = 0.0;      // > 0: INTERFACE was set by hand and is still to be remembered

    // input
    float hintPeak_ = -60.0f;
    double hintAt_ = 0.0;
    float noiseFloor_ = 0.0f, noiseShown_ = -120.0f, learnMax_ = -120.0f;
    double noiseTime_ = 0.0, learnStart_ = 0.0, gateNoteUntil_ = 0.0;   // learnStart_ > 0: listening
    std::string gateNote_;
    double autoStart_ = 0.0, autoHeard_ = 0.0, autoNoteUntil_ = 0.0;    // > 0: AUTO is running, since the first note
    float autoWas_ = 0.0f, autoRest_ = 0.0f, autoPeak_ = 0.0f;          // INPUT before; what the meter still shows of before
    bool meterNews_ = false;              // the host has sent a level since the last look
    Hint autoNote_ { "", Mood::Neutral };
    float gateWas_ = -62.0f;              // threshold before it was switched off

    int glow_ = 1, insideRate_ = 2;
    unsigned staying_ = 0;                // bits of Pedal
    bool cabinetFollows_ = false;
    std::string message_;
    bool messageIsError_ = false;
    double messageUntil_ = 0.0;
};

} // namespace bf
