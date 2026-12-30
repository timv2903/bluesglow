// Bluesglow – central parameter table
//
// Single source of truth for the DSP engine, the plugin wrapper and the GUI.
// IMPORTANT: never reorder or remove entries, only append before
// kNumInputParams. The indices are the parameter IDs stored in DAW projects
// (IDs 0..17 are identical to version 1.x, 0..52 to version 2.x, 0..66 to 3.x,
// 0..71 to 4.x, 0..87 to 5.x, 0..98 to 6.1, 0..110 to 6.3, 0..117 to 7.0, 0..118 to 8.0, 0..120 to 10.0,
// 0..128 to 11.0, 0..138 to 12.0, the rest from 13.0). Parameters that are
// no longer used keep their slot (kLegacy...): old projects still load, the values are ignored.
#pragma once

#include <cstdint>

namespace bf {

enum ParamId : uint32_t {
    // ---- version 1.x parameters (do not change) ----
    kInput = 0,
    kGate,
    kTsOn,
    kTsDrive,
    kTsTone,
    kTsLevel,
    kBright,
    kGain,          // was "Volume" in 1.x (same function: preamp volume)
    kTreble,
    kMiddle,
    kBass,
    kSpring,        // amp spring reverb
    kTremSpeed,
    kTremDepth,
    kMaster,
    kSag,
    kCabinet,
    kOutput,
    // ---- version 2.0 ----
    kAmpModel,
    kPresence,
    kCompOn,
    kCompSustain,
    kCompLevel,
    kCompBlend,
    kHorseOn,
    kHorseGain,
    kHorseTreble,
    kHorseOutput,
    kMicType,
    kMicPosition,
    kMicDistance,
    kDelayOn,
    kDelayTime,
    kDelaySync,
    kDelayFeedback,
    kDelayMix,
    kDelayMod,
    kDelayTone,
    kDelayPingPong,
    kVerbOn,
    kVerbType,
    kVerbMix,
    kVerbDecay,
    kVerbPredelay,
    kVerbTone,
    kEqOn,
    kEq80,
    kEq250,
    kEq800,
    kEq2k5,
    kEq6k,
    // ---- version 3.0 ----
    kQuality,
    kWahOn,
    kWahMode,
    kWahPedal,
    kWahSens,
    kWahReso,
    kFuzzOn,
    kFuzzFuzz,
    kFuzzVolume,
    kFuzzBias,
    kVibeOn,
    kVibeSpeed,
    kVibeIntensity,
    kVibeMode,
    kTunerOn,
    kTunerMute,
    // ---- version 4.0 ----
    kLegacyEngine,  // 4.x/5.x: Classic / Circuit engine (6.0: always the circuit). From 9.0 on it is 2, see OldProjects.hpp
    kVariac,        // mains voltage, 5 = 100 %
    kRectifier,     // stock / tube / silicon
    kBias,          // power tube bias, 5 = nominal
    kTubeAge,       // 0 = new tubes
    // ---- version 5.0 ----
    kPitchOn,       // transpose (pitch shifter in front of everything)
    kPitchShift,    // semitones -12 .. +12
    kPitchMix,      // 10 = shifted signal only
    kDoublerOn,     // stereo double tracking after the cabinet
    kLegacyDoublerMix,
    kLegacyDoublerWidth,
    kAmpBOn,        // dual amp: a second circuit amp in parallel
    kAmpBModel,
    kAmpBGain,
    kAmpBBlend,     // 0 = amp A only, 10 = amp B only
    kAmpBSpread,    // 0 = mono, 10 = A left / B right
    kGuitarOn,      // pickup / cable / guitar volume model at the input
    kGuitarPickup,  // single coil / humbucker
    kGuitarCable,   // cable length in m (2 m = like the DI recording)
    kGuitarVolume,  // volume pot of the guitar
    kLegacyClassicLevel,
    // ---- version 6.0 ----
    kBoostOn,       // Pure Boost: clean boost pedal
    kBoostGain,     // its volume pot, up to 12.0 decibels: 10 = +24 dB
    kBoostFat,      // more low mids, for single coils
    kBoostPos,      // Pre: in front of the first drive pedal, Post: behind the last one. Counts until the boost has a place (kOrderBoost)
    kLegacyTsMode,  // Green Screamer: TS / BB voice up to 12.0. From 13.0 on BB is a pedal of its own, see OldProjects.hpp
    kDoublerTime,   // delay of the second take in ms
    kEchoOn,        // Bucket Echo: analog delay in front of the amp
    kEchoTime,      // ms
    kEchoRepeats,
    kEchoMix,       // echo level, the dry signal stays
    kGateRelease,   // fade of the noise gate down to -60 dB, in ms
    // ---- version 6.2 ----
    kMicLevel,      // first microphone, dB
    kMicPan,        // -10 left .. +10 right
    kMic2On,        // second microphone on the same cabinet
    kMic2Type,
    kMic2Position,
    kMic2Distance,
    kMic2Level,
    kMic2Pan,
    kAmpALevel,     // dual amp: level of each amp in dB (single amp: no effect)
    kAmpBLevel,
    kLowFilter,     // Steel: step filters behind the tone stack
    kHighFilter,
    // ---- version 7.0 ----
    kSpeakerDrive,  // travel of the speaker cone: 0 = linear, 5 = as the real one
    kInterface,     // input level of the audio interface at 0 dBFS in dBu, 0 = not set
    kLegacyCircuit, // the scales of the knobs, see OldProjects.hpp (a switch in test builds of 7.0 to 9.0)
    kSpringSend,    // drive into the spring reverb, 5 = as up to 6.3
    kMidSwitch,     // Carbon: the switches next to Bright
    kDeepSwitch,
    kSpringTank,    // which springs, see SpringTank
    // ---- version 8.0 ----
    kCabBody,       // bass of the cabinets: 0 = lean, 10 = full (as in 7.0)
    // ---- version 8.1 ----
    kRoom,          // room microphones: 0 = none (as up to 8.0), 10 = as loud as those at the speaker
    kRoomSize,
    // ---- version 11.0 ----
    kOrderWah,      // where the pedals stand between guitar and amp, see PedalOrder.hpp
    kOrderComp,
    kOrderFuzz,
    kOrderScreamer,
    kOrderHorse,
    kOrderBoost,
    kOrderVibe,
    kOrderEcho,
    // ---- version 12.0 ----
    kGain2,         // Stack: volume of the normal channel, jumpered with the bright one. 0 = bright channel alone
    kTrebleOn,      // London Treble: treble booster with one germanium transistor
    kTrebleBoost,
    kTrebleRange,   // input capacitor: treble as the original, mid, full
    kRadioOn,       // Radio Boost: the audio part of an early wireless system
    kRadioInput,
    kRadioLimit,
    kRadioOutput,
    kOrderTreble,   // 16: on the shelf, as they are in every project from before 12.0
    kOrderRadio,
    // ---- version 13.0 ----
    kBreakerOn,     // Velvet Breaker: soft overdrive
    kBreakerGain,
    kBreakerTone,
    kBreakerVolume,
    kOctaveOn,      // Octave Fuzz: fuzz with a rectifier behind a transformer
    kOctaveFuzz,
    kOctaveVolume,
    kOctaveSwitch,  // 0: the rectifier is out of the way
    kOrderBreaker,
    kOrderOctave,
    kNumInputParams,
    // ---- outputs (meters), read-only for the host ----
    kMeterIn = kNumInputParams,
    kMeterOut,
    kMeterComp,
    kMeterTuner,    // detected frequency in Hz, 0 = no pitch
    kMeterIr,       // user IR status: 0 none, 1 loaded, 2 error
    kMeterNoise,    // loudest input level of the last 0.25 s as the gate sees it
    kMeterGate,     // 1 = gate open
    kMeterTubes,    // plate current of one power tube in mA (amp A)
    kMeterRadio,    // Radio Boost: how much its limiter takes back, dB
    kMeterInside,   // no level: the number under which the window finds the amp of its plugin, see InsideLink.hpp
    kNumParams
};

enum class PType { Knob, Toggle, Enum, Value, Meter };

struct ParamInfo {
    const char* name;
    const char* symbol;
    const char* shortName;   // GUI label
    float min, max, def;
    const char* unit;
    PType type;
    const char* const* labels;
    int numLabels;
};

static const char* const kAmpLabels[] = { "Blackface '65", "Tweed '57", "Gold ODS", "Brit '62", "Steel '79", "Carbon '06",
                                          "Texas '64", "Stack '70" };
static const char* const kCabLabels[] = { "Off (external IR)", "1x12 Open Back", "2x12 Open Back", "4x10 Tweed",
                                          "1x12 Closed", "User IR", "2x12 Oval Back", "4x12 Closed", "1x15 Open Back" };
constexpr int kCabUserIr = 5;   // index of "User IR" in kCabLabels
constexpr int kNumAmps = static_cast<int>(sizeof(kAmpLabels) / sizeof(kAmpLabels[0]));
constexpr double kInterfaceOff = 0.05;   // kInterface below this: not set

static const char* const kMicLabels[] = { "Dynamic", "Ribbon", "Condenser" };
static const char* const kSyncLabels[] = { "Free", "1/2", "1/4", "1/8 dotted", "1/8", "1/4 triplet", "1/16" };
static const char* const kVerbLabels[] = { "Plate", "Hall", "Room" };
// stored values stay compatible: 0 and 1 as before, Eco appended
static const char* const kQualityLabels[] = { "Normal", "High", "Eco" };
static const char* const kPickupLabels[] = { "Single Coil", "Humbucker" };
static const char* const kWahModeLabels[] = { "Manual", "Auto" };
static const char* const kVibeModeLabels[] = { "Chorus", "Vibrato" };
static const char* const kLegacyEngineLabels[] = { "Classic", "Circuit", "9.0" };
static const char* const kLegacyCircuitLabels[] = { "-", "8.1", "9.0", "13.0" };
static const char* const kSpringTankLabels[] = { "2 Long", "3 Long", "3 Short" };
static const char* const kRoomSizeLabels[] = { "Small", "Medium", "Large" };
static const char* const kBoostPosLabels[] = { "Pre", "Post" };
static const char* const kTsModeLabels[] = { "TS", "BB" };
static const char* const kTrebleRangeLabels[] = { "Treble", "Mid", "Full" };
static const char* const kFilterLabels[] = { "1", "2", "3", "4", "5", "6" };
static const char* const kRectLabels[] = { "Stock", "Tube", "Silicon" };

#define BF_KNOB(n, s, sh, d) { n, s, sh, 0.0f, 10.0f, d, "", PType::Knob, nullptr, 0 }
#define BF_TOGGLE(n, s, sh, d) { n, s, sh, 0.0f, 1.0f, d, "", PType::Toggle, nullptr, 0 }
#define BF_ENUM(n, s, sh, d, l) { n, s, sh, 0.0f, float(sizeof(l) / sizeof(l[0]) - 1), d, "", PType::Enum, l, int(sizeof(l) / sizeof(l[0])) }
#define BF_VALUE(n, s, sh, mn, mx, d, u) { n, s, sh, mn, mx, d, u, PType::Value, nullptr, 0 }
#define BF_PLACE(n, s, lo, d) { n, s, "-", lo, 16.0f, d, "", PType::Value, nullptr, 0 }   // 16: on the shelf, see PedalOrder.hpp
#define BF_METER(n, s, sh) { n, s, sh, -60.0f, 6.0f, -60.0f, "dB", PType::Meter, nullptr, 0 }

static const ParamInfo kParamInfo[] = {
    BF_VALUE("Input", "input", "INPUT", -12.0f, 18.0f, 0.0f, "dB"),
    BF_VALUE("Noise Gate", "gate", "GATE", -90.0f, -30.0f, -90.0f, "dB"),
    BF_TOGGLE("Screamer On", "ts_on", "ON", 0.0f),
    BF_KNOB("Screamer Drive", "ts_drive", "DRIVE", 4.0f),
    BF_KNOB("Screamer Tone", "ts_tone", "TONE", 5.0f),
    BF_KNOB("Screamer Level", "ts_level", "LEVEL", 7.0f),
    BF_TOGGLE("Bright", "bright", "BRIGHT", 0.0f),
    BF_KNOB("Gain", "volume", "GAIN", 6.0f),
    BF_KNOB("Treble", "treble", "TREBLE", 5.5f),
    BF_KNOB("Middle", "middle", "MIDDLE", 5.0f),
    BF_KNOB("Bass", "bass", "BASS", 5.0f),
    BF_KNOB("Spring Reverb", "reverb", "REVERB", 2.0f),
    BF_KNOB("Tremolo Speed", "trem_speed", "SPEED", 5.0f),
    BF_KNOB("Tremolo Intensity", "trem_depth", "INTENSITY", 0.0f),
    BF_KNOB("Master", "master", "MASTER", 7.0f),
    BF_KNOB("Sag", "sag", "SAG", 5.0f),
    BF_ENUM("Cabinet", "cabinet", "CABINET", 1.0f, kCabLabels),
    BF_VALUE("Output", "output", "OUTPUT", -24.0f, 12.0f, -0.4f, "dB"),

    BF_ENUM("Amp Model", "amp_model", "AMP", 0.0f, kAmpLabels),
    BF_KNOB("Presence", "presence", "PRESENCE", 5.0f),
    BF_TOGGLE("Compressor On", "comp_on", "ON", 0.0f),
    BF_KNOB("Compressor Sustain", "comp_sustain", "SUSTAIN", 5.0f),
    BF_KNOB("Compressor Level", "comp_level", "LEVEL", 5.0f),
    BF_KNOB("Compressor Blend", "comp_blend", "BLEND", 7.0f),
    // up to 13.0.0 it had another name. Symbols never change
    BF_TOGGLE("Golden Blend On", "horse_on", "ON", 0.0f),
    BF_KNOB("Golden Blend Gain", "horse_gain", "GAIN", 3.0f),
    BF_KNOB("Golden Blend Treble", "horse_treble", "TREBLE", 5.0f),
    BF_KNOB("Golden Blend Output", "horse_output", "OUTPUT", 6.0f),
    BF_ENUM("Mic Type", "mic_type", "MIC", 0.0f, kMicLabels),
    BF_KNOB("Mic Position", "mic_position", "POSITION", 3.0f),
    BF_KNOB("Mic Distance", "mic_distance", "DISTANCE", 2.0f),
    BF_TOGGLE("Delay On", "delay_on", "ON", 0.0f),
    BF_VALUE("Delay Time", "delay_time", "TIME", 40.0f, 1500.0f, 380.0f, "ms"),
    BF_ENUM("Delay Sync", "delay_sync", "SYNC", 0.0f, kSyncLabels),
    BF_KNOB("Delay Feedback", "delay_feedback", "FEEDBACK", 3.0f),
    BF_KNOB("Delay Mix", "delay_mix", "MIX", 2.5f),
    BF_KNOB("Delay Modulation", "delay_mod", "MOD", 3.0f),
    BF_KNOB("Delay Tone", "delay_tone", "TONE", 5.0f),
    BF_TOGGLE("Delay Ping-Pong", "delay_pingpong", "PING-PONG", 0.0f),
    BF_TOGGLE("Reverb On", "verb_on", "ON", 0.0f),
    BF_ENUM("Reverb Type", "verb_type", "TYPE", 0.0f, kVerbLabels),
    BF_KNOB("Reverb Mix", "verb_mix", "MIX", 2.5f),
    BF_KNOB("Reverb Decay", "verb_decay", "DECAY", 5.0f),
    BF_VALUE("Reverb Pre-Delay", "verb_predelay", "PRE-DELAY", 0.0f, 200.0f, 20.0f, "ms"),
    BF_KNOB("Reverb Tone", "verb_tone", "TONE", 5.0f),
    BF_TOGGLE("EQ On", "eq_on", "ON", 0.0f),
    BF_VALUE("EQ 80 Hz", "eq_80", "80", -12.0f, 12.0f, 0.0f, "dB"),
    BF_VALUE("EQ 250 Hz", "eq_250", "250", -12.0f, 12.0f, 0.0f, "dB"),
    BF_VALUE("EQ 800 Hz", "eq_800", "800", -12.0f, 12.0f, 0.0f, "dB"),
    BF_VALUE("EQ 2.5 kHz", "eq_2k5", "2.5K", -12.0f, 12.0f, 0.0f, "dB"),
    BF_VALUE("EQ 6 kHz", "eq_6k", "6K", -12.0f, 12.0f, 0.0f, "dB"),

    BF_ENUM("Oversampling Quality", "quality", "QUALITY", 0.0f, kQualityLabels),
    BF_TOGGLE("Wah On", "wah_on", "ON", 0.0f),
    BF_ENUM("Wah Mode", "wah_mode", "MODE", 0.0f, kWahModeLabels),
    BF_KNOB("Wah Pedal", "wah_pedal", "PEDAL", 5.0f),
    BF_KNOB("Wah Sensitivity", "wah_sens", "SENS", 5.0f),
    BF_KNOB("Wah Resonance", "wah_reso", "RESO", 5.0f),
    BF_TOGGLE("Fuzz On", "fuzz_on", "ON", 0.0f),
    BF_KNOB("Fuzz Fuzz", "fuzz_fuzz", "FUZZ", 7.0f),
    BF_KNOB("Fuzz Volume", "fuzz_volume", "VOLUME", 5.0f),
    BF_KNOB("Fuzz Bias", "fuzz_bias", "BIAS", 5.0f),
    BF_TOGGLE("Vibe On", "vibe_on", "ON", 0.0f),
    BF_KNOB("Vibe Speed", "vibe_speed", "SPEED", 4.0f),
    BF_KNOB("Vibe Intensity", "vibe_intensity", "INTENSITY", 6.0f),
    BF_ENUM("Vibe Mode", "vibe_mode", "MODE", 0.0f, kVibeModeLabels),
    BF_TOGGLE("Tuner", "tuner_on", "TUNER", 0.0f),
    BF_TOGGLE("Tuner Mutes Output", "tuner_mute", "MUTE", 1.0f),

    BF_ENUM("(unused) Engine", "engine", "-", 2.0f, kLegacyEngineLabels),
    BF_KNOB("Variac", "variac", "VARIAC", 5.0f),
    BF_ENUM("Rectifier", "rectifier", "RECT", 0.0f, kRectLabels),
    BF_KNOB("Bias", "bias", "BIAS", 5.0f),
    BF_KNOB("Tube Age", "tube_age", "AGE", 0.0f),
    BF_TOGGLE("Transpose On", "pitch_on", "ON", 0.0f),
    BF_VALUE("Transpose", "pitch_shift", "SHIFT", -12.0f, 12.0f, 0.0f, "st"),
    BF_KNOB("Transpose Mix", "pitch_mix", "MIX", 10.0f),
    BF_TOGGLE("Doubler On", "doubler_on", "ON", 0.0f),
    BF_KNOB("(unused) Doubler Mix", "doubler_mix", "-", 9.0f),
    BF_KNOB("(unused) Doubler Width", "doubler_width", "-", 10.0f),
    BF_TOGGLE("Amp B On", "ampb_on", "DUAL", 0.0f),
    BF_ENUM("Amp B Model", "ampb_model", "AMP B", 2.0f, kAmpLabels),
    BF_KNOB("Amp B Gain", "ampb_gain", "GAIN", 5.0f),
    BF_KNOB("Amp B Blend", "ampb_blend", "BLEND", 5.0f),
    BF_KNOB("Amp B Spread", "ampb_spread", "SPREAD", 7.0f),
    BF_TOGGLE("Guitar On", "guitar_on", "ON", 0.0f),
    BF_ENUM("Pickup", "guitar_pickup", "PICKUP", 0.0f, kPickupLabels),
    BF_VALUE("Cable Length", "guitar_cable", "CABLE", 0.0f, 10.0f, 5.0f, "m"),
    BF_KNOB("Guitar Volume", "guitar_volume", "VOLUME", 10.0f),
    BF_VALUE("(unused) Classic Level", "classic_level", "-", -24.0f, 24.0f, 0.0f, "dB"),
    BF_TOGGLE("Pure Boost On", "boost_on", "ON", 0.0f),
    BF_KNOB("Pure Boost", "boost_gain", "BOOST", 2.5f),
    BF_TOGGLE("Pure Boost Fat", "boost_fat", "FAT", 0.0f),
    BF_ENUM("Pure Boost Position", "boost_pos", "POSITION", 0.0f, kBoostPosLabels),
    BF_ENUM("(unused) Screamer Mode", "ts_mode", "-", 0.0f, kTsModeLabels),
    BF_VALUE("Doubler Time", "doubler_time", "TIME", 5.0f, 40.0f, 15.0f, "ms"),
    BF_TOGGLE("Bucket Echo On", "echo_on", "ON", 0.0f),
    BF_VALUE("Bucket Echo Time", "echo_time", "TIME", 40.0f, 600.0f, 130.0f, "ms"),
    BF_KNOB("Bucket Echo Repeats", "echo_repeats", "REPEATS", 2.0f),
    BF_KNOB("Bucket Echo Mix", "echo_mix", "MIX", 5.0f),
    BF_VALUE("Noise Gate Release", "gate_release", "RELEASE", 20.0f, 1000.0f, 200.0f, "ms"),

    BF_VALUE("Mic Level", "mic_level", "LEVEL", -24.0f, 6.0f, 0.0f, "dB"),
    BF_VALUE("Mic Pan", "mic_pan", "PAN", -10.0f, 10.0f, 0.0f, ""),
    BF_TOGGLE("Mic 2 On", "mic2_on", "ON", 0.0f),
    BF_ENUM("Mic 2 Type", "mic2_type", "MIC 2", 1.0f, kMicLabels),
    BF_KNOB("Mic 2 Position", "mic2_position", "POSITION", 4.0f),
    BF_KNOB("Mic 2 Distance", "mic2_distance", "DISTANCE", 1.0f),
    BF_VALUE("Mic 2 Level", "mic2_level", "LEVEL", -24.0f, 6.0f, 0.0f, "dB"),
    BF_VALUE("Mic 2 Pan", "mic2_pan", "PAN", -10.0f, 10.0f, 0.0f, ""),
    BF_VALUE("Amp A Level", "ampa_level", "LEVEL A", -12.0f, 12.0f, 0.0f, "dB"),
    BF_VALUE("Amp B Level", "ampb_level", "LEVEL B", -12.0f, 12.0f, 0.0f, "dB"),
    BF_ENUM("Low Filter", "low_filter", "LOW", 2.0f, kFilterLabels),
    BF_ENUM("High Filter", "high_filter", "HIGH", 3.0f, kFilterLabels),
    BF_KNOB("Speaker Drive", "speaker_drive", "DRIVE", 0.0f),
    BF_VALUE("Interface Level", "interface_level", "INTERFACE", 0.0f, 26.0f, 0.0f, "dBu"),
    BF_ENUM("(unused) Circuit", "circuit", "-", 3.0f, kLegacyCircuitLabels),
    BF_KNOB("Spring Reverb Send", "reverb_send", "SEND", 5.0f),
    BF_TOGGLE("Mid Switch", "mid_switch", "MID", 0.0f),
    BF_TOGGLE("Deep Switch", "deep_switch", "DEEP", 0.0f),
    BF_ENUM("Spring Tank", "spring_tank", "SPRINGS", 0.0f, kSpringTankLabels),
    BF_KNOB("Cabinet Body", "cab_body", "BODY", 10.0f),
    BF_KNOB("Room", "room", "ROOM", 0.0f),
    BF_ENUM("Room Size", "room_size", "SIZE", 1.0f, kRoomSizeLabels),
    BF_PLACE("Pedal Order Wah", "order_wah", 1.0f, 1.0f),
    BF_PLACE("Pedal Order Compressor", "order_comp", 1.0f, 2.0f),
    BF_PLACE("Pedal Order Fuzz", "order_fuzz", 1.0f, 3.0f),
    BF_PLACE("Pedal Order Screamer", "order_ts", 1.0f, 4.0f),
    BF_PLACE("Pedal Order Golden Blend", "order_horse", 1.0f, 5.0f),
    BF_PLACE("Pedal Order Pure Boost", "order_boost", 0.0f, 0.0f),   // 0: where "Pure Boost Position" puts it
    BF_PLACE("Pedal Order Vibe", "order_vibe", 1.0f, 7.0f),
    BF_PLACE("Pedal Order Bucket Echo", "order_echo", 1.0f, 8.0f),
    BF_KNOB("Gain Normal Channel", "gain_normal", "VOLUME II", 4.0f),
    BF_TOGGLE("London Treble On", "treble_on", "ON", 0.0f),
    BF_KNOB("London Treble Boost", "treble_boost", "BOOST", 6.0f),
    BF_ENUM("London Treble Range", "treble_range", "RANGE", 0.0f, kTrebleRangeLabels),
    BF_TOGGLE("Radio Boost On", "radio_on", "ON", 0.0f),
    BF_KNOB("Radio Boost Input", "radio_input", "INPUT", 5.0f),
    BF_KNOB("Radio Boost Limiter", "radio_limit", "LIMIT", 5.0f),
    BF_KNOB("Radio Boost Output", "radio_output", "OUTPUT", 5.0f),
    BF_PLACE("Pedal Order London Treble", "order_treble", 1.0f, 16.0f),
    BF_PLACE("Pedal Order Radio Boost", "order_radio", 1.0f, 16.0f),
    BF_TOGGLE("Velvet Breaker On", "breaker_on", "ON", 0.0f),
    BF_KNOB("Velvet Breaker Gain", "breaker_gain", "GAIN", 4.0f),
    BF_KNOB("Velvet Breaker Tone", "breaker_tone", "TONE", 5.0f),
    BF_KNOB("Velvet Breaker Volume", "breaker_volume", "VOLUME", 7.0f),
    BF_TOGGLE("Octave Fuzz On", "octave_on", "ON", 0.0f),
    BF_KNOB("Octave Fuzz Fuzz", "octave_fuzz", "FUZZ", 7.0f),
    BF_KNOB("Octave Fuzz Volume", "octave_volume", "VOLUME", 6.0f),
    BF_TOGGLE("Octave Fuzz Octave", "octave_switch", "OCTAVE", 1.0f),
    BF_PLACE("Pedal Order Velvet Breaker", "order_breaker", 1.0f, 16.0f),
    BF_PLACE("Pedal Order Octave Fuzz", "order_octave", 1.0f, 16.0f),

    BF_METER("Input Level", "meter_in", "IN"),
    BF_METER("Output Level", "meter_out", "OUT"),
    { "Compression", "meter_comp", "GR", 0.0f, 30.0f, 0.0f, "dB", PType::Meter, nullptr, 0 },
    { "Tuner Frequency", "meter_tuner", "HZ", 0.0f, 2000.0f, 0.0f, "Hz", PType::Meter, nullptr, 0 },
    { "User IR Status", "meter_ir", "IR", 0.0f, 2.0f, 0.0f, "", PType::Meter, nullptr, 0 },
    { "Input Noise", "meter_noise", "NOISE", -120.0f, 6.0f, -120.0f, "dB", PType::Meter, nullptr, 0 },
    { "Gate Open", "meter_gate", "GATE", 0.0f, 1.0f, 1.0f, "", PType::Meter, nullptr, 0 },
    { "Tube Current", "meter_tubes", "TUBES", 0.0f, 300.0f, 0.0f, "mA", PType::Meter, nullptr, 0 },
    { "Radio Boost Limiting", "meter_radio", "LIMIT", 0.0f, 30.0f, 0.0f, "dB", PType::Meter, nullptr, 0 },
    { "(internal) Window Link", "meter_inside", "-", 0.0f, 65535.0f, 0.0f, "", PType::Meter, nullptr, 0 },
};

static_assert(sizeof(kParamInfo) / sizeof(kParamInfo[0]) == kNumParams, "parameter table out of sync with ParamId");

#undef BF_KNOB
#undef BF_TOGGLE
#undef BF_ENUM
#undef BF_VALUE
#undef BF_PLACE
#undef BF_METER

// Test build of 13.2: three cabinets as in 13.1, to compare. It uses a parameter that has had no meaning
// since 6.0; presets and A/B leave it alone
constexpr int kCabinets131 = kLegacyDoublerMix;
inline bool cabinetsOf131(float value) noexcept { return value < 0.5f; }

// no longer used, only kept so that parameter IDs of older projects stay valid
inline bool isLegacyParam(int id) noexcept
{
    return id == kLegacyEngine || id == kLegacyClassicLevel || id == kLegacyDoublerMix || id == kLegacyDoublerWidth
        || id == kLegacyCircuit || id == kLegacyTsMode;
}

// complete set of user parameter values (index = ParamId)
struct AmpParams {
    float v[kNumInputParams];

    AmpParams() noexcept
    {
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
            v[i] = kParamInfo[i].def;
    }
    float& operator[](int i) noexcept { return v[i]; }
    float operator[](int i) const noexcept { return v[i]; }
};

} // namespace bf
