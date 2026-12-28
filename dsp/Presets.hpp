// Bluesglow – factory presets
//
// Presets change every parameter except the global ones (Input, Noise Gate,
// Quality, Tuner), so your input level calibration is kept. The Output values
// level-match the presets at a typical level of an interface (peaks around -15 dBFS).
// With INTERFACE set, the amps get the real voltage of the guitar, on hard strokes a good deal
// more: a driven amp stays as loud as it was, a clean one gets louder, up to and beyond full
// scale. These presets take back their Output then (realTrim). Both values are matched to
// recordings of a real guitar, by loudness (K-weighting) and not only by level.
#pragma once

#include "Params.hpp"
#include "PedalOrder.hpp"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace bf {

struct Preset {
    const char* name;
    const char* folder;   // "" = top level, "A/B" = sub folder B of A
    AmpParams params;
    float realTrim = 0.0f;   // dB on top of Output while INTERFACE is set
};

// The board of a preset holds the pedals that it uses, in the usual order
inline AmpParams makePreset(std::initializer_list<std::pair<ParamId, float>> values)
{
    AmpParams p;   // starts at the defaults
    for (const auto& kv : values)
        p[kv.first] = kv.second;
    PedalOrder o = usedPedals(p);
    for (int pedal = 0; pedal < kNumPedals; ++pedal)
        if (p[kPedalPlaces[pedal].onParam] > 0.5f) o.putOn(pedal, o.usualPlace(pedal));
    setPedalOrder(p, o);
    p[kBoostPos] = 0.0f;   // has done its work
    return p;
}

static const Preset kPresets[] = {
    // preset 0 is exactly the plugin's default state (what a fresh instance sounds like)
    { "Bluesglow Default", "", AmpParams() },

    { "Sparkling Clean", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 4.0f }, { kTreble, 5.1f }, { kMiddle, 3.2f }, { kBass, 6.0f }, { kSpring, 2.5f },
        { kMaster, 7.0f }, { kCabinet, 2 }, { kMicPosition, 3.0f }, { kCompOn, 1 }, { kCompSustain, 3.0f },
        { kCompBlend, 5.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 1 },
        { kOutput, 2.9f } }) },

    { "Edge of Breakup", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 7.6f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 5.2f },
        { kSpring, 1.3f }, { kMaster, 7.5f }, { kCabinet, 1 }, { kOutput, -0.6f } }) },

    { "Blues Lead (Screamer)", "Lead", makePreset({
        { kAmpModel, 0 }, { kGain, 6.7f }, { kTreble, 5.1f }, { kMiddle, 3.8f }, { kBass, 4.8f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 4.0f }, { kTsTone, 7.5f }, { kTsLevel, 7.5f }, { kSpring, 0.8f }, { kMaster, 7.5f },
        { kCabinet, 1 }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 2.5f },
        { kOutput, -2.6f } }) },

    { "Texas Lead", "Lead", makePreset({
        { kAmpModel, 0 }, { kGain, 8.0f }, { kTreble, 6.0f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 1 },
        { kTsOn, 1 }, { kTsDrive, 5.5f }, { kTsTone, 8.0f }, { kTsLevel, 5.5f }, { kSpring, 2.5f }, { kMaster, 8.0f },
        { kPresence, 6.0f }, { kCabinet, 3 }, { kOutput, -1.8f } }) },

    { "Golden Clean", "Clean", makePreset({
        { kAmpModel, 2 }, { kGain, 4.3f }, { kTreble, 4.0f }, { kMiddle, 6.0f }, { kBass, 6.3f }, { kSpring, 0.0f },
        { kMaster, 6.6f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 4.0f }, { kMicDistance, 3.0f },
        { kCompOn, 1 }, { kCompSustain, 4.0f }, { kCompBlend, 6.0f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 2.5f }, { kVerbDecay, 4.5f }, { kDelayOn, 1 }, { kDelaySync, 4 }, { kDelayMix, 1.2f },
        { kDelayFeedback, 2.0f }, { kBright, 0 }, { kOutput, -3.4f } }) },

    { "Golden Lead", "Lead", makePreset({
        { kAmpModel, 2 }, { kGain, 8.5f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.3f }, { kBass, 5.7f },
        { kSpring, 3.2f }, { kMaster, 6.6f }, { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 },
        { kMicPosition, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 3 }, { kDelayMix, 2.2f }, { kDelayFeedback, 3.0f },
        { kDelayMod, 4.0f }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2.0f }, { kVerbDecay, 5.0f },
        { kOutput, -5.0f } }) },

    { "Smooth Overdrive", "Warm", makePreset({
        { kAmpModel, 2 }, { kGain, 6.5f }, { kBright, 0 }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 6.0f },
        { kHorseOn, 1 }, { kHorseGain, 3.0f }, { kHorseTreble, 6.0f }, { kHorseOutput, 5.5f }, { kSpring, 3.2f },
        { kMaster, 6.6f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 3.5f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 1.8f }, { kOutput, -4.6f } }) },

    { "Tweed Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 9.2f }, { kBright, 1 }, { kTreble, 3.6f }, { kMiddle, 4.2f },
        { kBass, 4.8f }, { kSpring, 0.5f }, { kMaster, 8.0f }, { kSag, 6.5f }, { kCabinet, 3 },
        { kMicDistance, 3.5f }, { kRoom, 3.0f }, { kOutput, -5.1f } }) },

    { "Chicago Blues", "Blues & Crunch", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 5.3f }, { kBass, 4.8f },
        { kBright, 0 }, { kSpring, 0.2f }, { kMaster, 8.5f }, { kSag, 7.0f }, { kCabinet, 3 }, { kMicType, 1 },
        { kMicDistance, 5.0f }, { kRoom, 4.0f }, { kRoomSize, 0 }, { kOutput, -7.2f } }) },

    { "Golden Push", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 5.2f },
        { kHorseOn, 1 }, { kHorseGain, 2.0f }, { kHorseTreble, 7.5f }, { kHorseOutput, 8.0f }, { kSpring, 1.8f },
        { kMaster, 7.5f }, { kCabinet, 1 }, { kOutput, -2.6f } }) },

    { "Slow Blues Ballad", "Warm", makePreset({
        { kAmpModel, 0 }, { kGain, 5.9f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 2.5f }, { kTsTone, 7.5f }, { kTsLevel, 6.5f }, { kSpring, 1.3f }, { kMaster, 7.0f },
        { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 },
        { kDelayMix, 2.0f }, { kDelayFeedback, 3.5f }, { kDelayTone, 4.0f }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 2.5f }, { kVerbDecay, 6.0f }, { kOutput, -1.3f } }) },

    { "Surf Trem Clean", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 4.8f }, { kTreble, 5.1f }, { kMiddle, 2.8f }, { kBass, 6.0f },
        { kSpringSend, 8.0f }, { kSpring, 3.2f }, { kTremSpeed, 4.3f }, { kTremDepth, 8.0f }, { kMaster, 7.0f },
        { kCabinet, 2 }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 1 }, { kOutput, 5.1f } }) },

    { "Cranked Vintage", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 10.0f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 4.1f }, { kBright, 0 },
        { kSpring, 0.8f }, { kMaster, 9.0f }, { kSag, 6.0f }, { kCabinet, 1 }, { kMicDistance, 3.0f },
        { kRoom, 3.5f }, { kOutput, -0.9f } }) },

    { "Funk Clean Comp", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 3.4f }, { kTreble, 6.0f }, { kMiddle, 2.8f }, { kBass, 5.4f }, { kCompOn, 1 },
        { kCompSustain, 7.0f }, { kCompLevel, 5.0f }, { kCompBlend, 8.0f }, { kSpring, 0.2f }, { kMaster, 7.0f },
        { kCabinet, 2 }, { kMicType, 2 }, { kMicPosition, 2.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.0f }, { kBright, 0 }, { kOutput, 1.2f } }) },
    // ---- v3: Brit '62, Wah, Fuzz, Vibe (appended so older program numbers stay the same) ----
    { "Brit '62 Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.6f }, { kMiddle, 4.7f }, { kBass, 5.2f },
        { kBright, 0 }, { kSpring, 0.8f }, { kMaster, 8.0f }, { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 },
        { kMicPosition, 3.5f }, { kOutput, -8.4f } }) },

    { "Brit Blues Lead", "Lead", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 5.3f }, { kBass, 4.8f },
        { kBright, 0 }, { kTsOn, 1 }, { kTsDrive, 3.0f }, { kTsTone, 7.0f }, { kTsLevel, 7.5f }, { kMaster, 8.0f },
        { kPresence, 5.0f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 4.0f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 1.6f }, { kDelayFeedback, 2.5f }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 1.6f }, { kVerbDecay, 4.5f }, { kSpring, 1.8f }, { kOutput, -9.6f } }) },

    { "Fuzz & Vibe", "Effects", makePreset({
        { kAmpModel, 0 }, { kGain, 7.2f }, { kTreble, 6.9f }, { kMiddle, 3.5f }, { kBass, 4.8f }, { kBright, 0 },
        { kFuzzOn, 1 }, { kFuzzFuzz, 7.5f }, { kFuzzVolume, 5.5f }, { kFuzzBias, 5.0f }, { kVibeOn, 1 },
        { kVibeSpeed, 3.5f }, { kVibeIntensity, 6.5f }, { kVibeMode, 0 }, { kSpring, 2.5f }, { kMaster, 8.0f },
        { kCabinet, 3 }, { kMicDistance, 3.0f }, { kOutput, -0.5f } }) },

    { "Germanium Fuzz Lead", "Effects", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 8.4f }, { kBright, 1 }, { kTreble, 4.8f }, { kMiddle, 4.7f },
        { kBass, 4.8f }, { kFuzzOn, 1 }, { kFuzzFuzz, 9.0f }, { kFuzzVolume, 4.2f }, { kFuzzBias, 6.0f },
        { kSpring, 0.2f }, { kMaster, 8.0f }, { kSag, 6.0f }, { kCabinet, 3 }, { kDelayOn, 1 }, { kDelaySync, 2 },
        { kDelayMix, 1.8f }, { kDelayFeedback, 3.0f }, { kOutput, -8.7f } }) },

    { "Wah Blues", "Effects", makePreset({
        { kAmpModel, 0 }, { kGain, 7.6f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 0 },
        { kWahOn, 1 }, { kWahMode, 0 }, { kWahPedal, 7.3f }, { kWahReso, 6.0f }, { kTsOn, 1 }, { kTsDrive, 4.5f },
        { kTsTone, 6.5f }, { kTsLevel, 6.0f }, { kSpring, 0.8f }, { kMaster, 7.5f }, { kCabinet, 1 },
        { kOutput, -3.6f } }) },

    { "Auto-Wah Funk", "Effects", makePreset({
        { kAmpModel, 0 }, { kGain, 4.0f }, { kBright, 1 }, { kTreble, 6.0f }, { kMiddle, 2.8f }, { kBass, 4.8f },
        { kWahOn, 1 }, { kWahMode, 1 }, { kWahSens, 6.0f }, { kWahReso, 6.0f }, { kCompOn, 1 },
        { kCompSustain, 6.0f }, { kCompBlend, 7.0f }, { kSpring, 0.5f }, { kMaster, 7.0f }, { kCabinet, 2 },
        { kMicType, 2 }, { kOutput, 1.4f } }) },

    { "Vibe Rhythm", "Effects", makePreset({
        { kAmpModel, 0 }, { kGain, 5.9f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 5.2f },
        { kVibeOn, 1 }, { kVibeSpeed, 3.0f }, { kVibeIntensity, 7.0f }, { kVibeMode, 0 }, { kSpring, 1.8f },
        { kMaster, 7.0f }, { kCabinet, 2 }, { kMicPosition, 3.5f }, { kOutput, 1.1f } }) },
    // ---- v5: warm tones, more cleans/crunch/leads, classic styles (appended: program numbers stay) ----
    // The folders of "Classic Styles" describe a style, not a person.
    { "Warm Jazz Clean", "Warm", makePreset({
        { kAmpModel, 0 }, { kGain, 3.8f }, { kTreble, 3.5f }, { kMiddle, 3.5f }, { kBass, 5.7f }, { kBright, 0 },
        { kSpring, 0.5f }, { kMaster, 6.5f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 5.0f },
        { kMicDistance, 3.0f }, { kRectifier, 1 }, { kVariac, 4.5f }, { kRoom, 3.0f }, { kOutput, 8.2f } }), -3.5f },

    { "Velvet Neck Pickup", "Warm", makePreset({
        { kAmpModel, 2 }, { kGain, 4.5f }, { kTreble, 2.8f }, { kMiddle, 6.3f }, { kBass, 6.0f }, { kSpring, 0.0f },
        { kMaster, 6.6f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 4.5f }, { kMicDistance, 2.5f },
        { kCompOn, 1 }, { kCompSustain, 3.5f }, { kCompBlend, 5.0f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 2.2f }, { kVerbDecay, 4.5f }, { kVerbTone, 4.0f }, { kBright, 0 }, { kOutput, -3.3f } }) },

    { "Warm Tweed Glow", "Warm", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 2.3f }, { kMiddle, 4.2f },
        { kBass, 5.2f }, { kSpring, 0.5f }, { kMaster, 7.5f }, { kSag, 6.0f }, { kCabinet, 3 }, { kMicType, 1 },
        { kMicDistance, 3.5f }, { kRectifier, 1 }, { kVariac, 4.5f }, { kTubeAge, 3.0f }, { kRoom, 3.0f },
        { kRoomSize, 0 }, { kOutput, 2.7f } }), -4.8f },

    { "Warm Brit Breakup", "Warm", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 8.8f }, { kTreble, 2.3f }, { kMiddle, 4.7f }, { kBass, 5.2f },
        { kBright, 0 }, { kSpring, 2.5f }, { kMaster, 7.5f }, { kPresence, 4.0f }, { kCabinet, 4 }, { kMicType, 1 },
        { kMicPosition, 4.0f }, { kMicDistance, 3.0f }, { kVariac, 4.0f }, { kTubeAge, 2.0f }, { kRoom, 3.0f },
        { kOutput, -5.4f } }), -1.2f },

    { "Midnight Ballad", "Warm", makePreset({
        { kAmpModel, 0 }, { kGain, 5.5f }, { kTreble, 4.6f }, { kMiddle, 3.5f }, { kBass, 5.4f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 2.0f }, { kTsTone, 7.5f }, { kTsLevel, 6.5f }, { kSpring, 0.8f }, { kMaster, 7.0f },
        { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 },
        { kDelayMix, 1.8f }, { kDelayFeedback, 3.0f }, { kDelayTone, 3.5f }, { kDelayMod, 4.0f }, { kVerbOn, 1 },
        { kVerbType, 1 }, { kVerbMix, 2.5f }, { kVerbDecay, 6.5f }, { kVerbTone, 4.0f }, { kOutput, -1.1f } }) },

    { "Smoky Bar Blues", "Warm", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 9.2f }, { kBright, 1 }, { kTreble, 2.7f }, { kMiddle, 4.7f },
        { kBass, 4.8f }, { kSpring, 0.2f }, { kMaster, 8.0f }, { kSag, 6.5f }, { kCabinet, 3 }, { kMicType, 1 },
        { kMicDistance, 5.0f }, { kRectifier, 1 }, { kTubeAge, 4.0f }, { kRoom, 4.0f }, { kRoomSize, 0 },
        { kOutput, -3.7f } }), -0.5f },

    { "Creamy Gold Sustain", "Warm", makePreset({
        { kAmpModel, 2 }, { kGain, 7.2f }, { kBright, 0 }, { kTreble, 3.0f }, { kMiddle, 6.7f }, { kBass, 5.7f },
        { kHorseOn, 1 }, { kHorseGain, 2.0f }, { kHorseTreble, 5.0f }, { kHorseOutput, 5.0f }, { kSpring, 3.2f },
        { kMaster, 6.6f }, { kPresence, 4.5f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 3.5f },
        { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.6f }, { kDelayFeedback, 2.5f }, { kDelayTone, 4.0f },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 2.0f }, { kVerbDecay, 5.0f }, { kOutput, -4.6f } }) },

    { "Old Tubes Warm Crunch", "Warm", makePreset({
        { kAmpModel, 0 }, { kGain, 9.1f }, { kTreble, 4.6f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 0 },
        { kSpring, 1.8f }, { kMaster, 8.0f }, { kSag, 6.0f }, { kCabinet, 1 }, { kMicType, 1 },
        { kMicPosition, 3.5f }, { kRectifier, 1 }, { kVariac, 4.0f }, { kBias, 4.0f }, { kTubeAge, 6.0f },
        { kRoom, 3.0f }, { kOutput, 1.9f } }) },

    { "Soft Brit Rhythm", "Warm", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 7.8f }, { kTreble, 2.7f }, { kMiddle, 4.2f }, { kBass, 5.2f },
        { kBright, 0 }, { kSpring, 2.5f }, { kMaster, 7.0f }, { kPresence, 4.0f }, { kCabinet, 2 }, { kMicType, 1 },
        { kMicPosition, 3.5f }, { kMicDistance, 3.0f }, { kRoom, 3.0f }, { kOutput, -5.0f } }), -1.4f },

    { "Warm Slide", "Warm", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 2.7f }, { kMiddle, 4.7f },
        { kBass, 4.8f }, { kCompOn, 1 }, { kCompSustain, 5.0f }, { kCompBlend, 5.0f }, { kSpring, 0.2f },
        { kMaster, 8.0f }, { kSag, 6.0f }, { kCabinet, 3 }, { kMicType, 1 }, { kMicDistance, 3.5f },
        { kRectifier, 1 }, { kDelayOn, 1 }, { kDelaySync, 0 }, { kDelayTime, 120.0f }, { kDelayMix, 1.8f },
        { kDelayFeedback, 1.0f }, { kDelayTone, 4.0f }, { kOutput, -8.1f } }) },

    { "Glassy Stage Clean", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 3.2f }, { kTreble, 5.6f }, { kMiddle, 2.8f }, { kBass, 6.3f }, { kBright, 1 },
        { kSpring, 3.2f }, { kMaster, 6.5f }, { kCabinet, 2 }, { kMicType, 0 }, { kMicPosition, 2.5f },
        { kRectifier, 2 }, { kSag, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kMic2Level, -3.0f }, { kOutput, 5.3f } }), -2.5f },

    { "Country Chicken Pickin'", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 4.0f }, { kTreble, 5.6f }, { kMiddle, 2.8f }, { kBass, 5.7f }, { kBright, 1 },
        { kCompOn, 1 }, { kCompSustain, 6.0f }, { kCompBlend, 7.5f }, { kSpring, 0.8f }, { kMaster, 7.0f },
        { kCabinet, 2 }, { kMicType, 0 }, { kMicPosition, 2.0f }, { kRectifier, 2 }, { kDelayOn, 1 },
        { kDelaySync, 0 }, { kDelayTime, 110.0f }, { kDelayMix, 2.0f }, { kDelayFeedback, 1.0f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kMic2Level, -3.0f }, { kOutput, 0.0f } }) },

    { "Ambient Swell Clean", "Clean", makePreset({
        { kAmpModel, 2 }, { kGain, 4.1f }, { kTreble, 4.0f }, { kMiddle, 5.4f }, { kBass, 6.3f }, { kMaster, 6.3f },
        { kCabinet, 2 }, { kMicType, 2 }, { kMicPosition, 3.5f }, { kMicDistance, 4.0f }, { kCompOn, 1 },
        { kCompSustain, 5.0f }, { kCompBlend, 6.0f }, { kDelayOn, 1 }, { kDelaySync, 3 }, { kDelayMix, 3.5f },
        { kDelayFeedback, 5.0f }, { kDelayMod, 5.0f }, { kDelayTone, 4.0f }, { kDelayPingPong, 1 }, { kVerbOn, 1 },
        { kVerbType, 1 }, { kVerbMix, 4.0f }, { kVerbDecay, 8.0f }, { kVerbPredelay, 40.0f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 0 }, { kSpring, 1.8f }, { kOutput, -3.7f } }) },

    { "Tremolo Ballad", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 4.5f }, { kTreble, 5.1f }, { kMiddle, 2.8f }, { kBass, 5.7f }, { kSpring, 3.2f },
        { kTremSpeed, 3.0f }, { kTremDepth, 7.0f }, { kMaster, 7.0f }, { kCabinet, 1 }, { kMicType, 1 },
        { kMicPosition, 3.5f }, { kBright, 0 }, { kOutput, 4.9f } }), -0.8f },

    { "Shuffle Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 3.1f }, { kMiddle, 4.7f },
        { kBass, 4.8f }, { kSpring, 0.5f }, { kMaster, 8.0f }, { kSag, 6.0f }, { kCabinet, 3 },
        { kMicDistance, 3.0f }, { kRoom, 3.5f }, { kRoomSize, 0 }, { kOutput, -5.6f } }) },

    { "Brit Rhythm Edge", "Blues & Crunch", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.6f }, { kMiddle, 4.2f }, { kBass, 5.2f },
        { kBright, 0 }, { kMaster, 8.0f }, { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 },
        { kMicPosition, 3.0f }, { kRoom, 3.0f }, { kSpring, 1.8f }, { kOutput, -8.4f } }) },

    { "Gold Crunch Rhythm", "Blues & Crunch", makePreset({
        { kAmpModel, 2 }, { kGain, 7.8f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 5.7f },
        { kSpring, 3.2f }, { kMaster, 7.0f }, { kPresence, 5.0f }, { kCabinet, 2 }, { kMicType, 0 },
        { kMicPosition, 3.5f }, { kRoom, 3.0f }, { kOutput, -5.3f } }) },

    { "Delta Grit", "Blues & Crunch", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 2.7f }, { kMiddle, 5.3f },
        { kBass, 4.1f }, { kSpring, 0.2f }, { kMaster, 9.0f }, { kSag, 7.5f }, { kCabinet, 4 }, { kMicType, 0 },
        { kMicDistance, 4.0f }, { kRectifier, 1 }, { kVariac, 4.0f }, { kRoom, 4.0f }, { kRoomSize, 0 },
        { kOutput, -5.5f } }) },

    { "Roadhouse", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 10.0f }, { kTreble, 5.6f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 3.0f }, { kTsTone, 7.5f }, { kTsLevel, 6.0f }, { kSpring, 1.8f }, { kMaster, 8.0f },
        { kCabinet, 3 }, { kMicDistance, 3.0f }, { kRoom, 3.5f }, { kOutput, -1.5f } }) },

    { "Singing Gold Lead", "Lead", makePreset({
        { kAmpModel, 2 }, { kGain, 6.2f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.3f }, { kBass, 5.7f },
        { kHorseOn, 1 }, { kHorseGain, 2.5f }, { kHorseTreble, 5.5f }, { kHorseOutput, 5.0f }, { kSpring, 3.2f },
        { kMaster, 6.6f }, { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 3.5f },
        { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 2.2f }, { kDelayFeedback, 3.5f }, { kDelayMod, 4.0f },
        { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2.0f }, { kVerbDecay, 5.5f }, { kOutput, -5.2f } }) },

    { "Brit Lead Sustain", "Lead", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 5.3f }, { kBass, 4.8f },
        { kBright, 0 }, { kTsOn, 1 }, { kTsDrive, 3.5f }, { kTsTone, 7.0f }, { kTsLevel, 7.5f }, { kMaster, 8.5f },
        { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 3.5f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 3.0f }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 1.8f }, { kVerbDecay, 5.0f }, { kSpring, 1.8f }, { kOutput, -10.1f } }) },

    { "Tweed Wail", "Lead", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 3.1f }, { kMiddle, 4.7f },
        { kBass, 4.1f }, { kBoostOn, 1 }, { kBoostGain, 1.80f }, { kSpring, 0.5f }, { kMaster, 9.0f }, { kSag, 7.0f },
        { kCabinet, 3 }, { kMicDistance, 3.0f }, { kDelayOn, 1 }, { kDelaySync, 0 }, { kDelayTime, 140.0f },
        { kDelayMix, 1.5f }, { kDelayFeedback, 1.5f }, { kRoom, 3.0f }, { kRoomSize, 2 }, { kOutput, -7.2f } }) },

    { "Fusion Lead", "Lead", makePreset({
        { kAmpModel, 2 }, { kGain, 7.2f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 5.7f },
        { kCompOn, 1 }, { kCompSustain, 5.0f }, { kCompBlend, 5.0f }, { kSpring, 3.2f }, { kMaster, 6.6f },
        { kPresence, 5.0f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 4.0f }, { kDelayOn, 1 },
        { kDelaySync, 3 }, { kDelayMix, 2.2f }, { kDelayFeedback, 3.0f }, { kDelayMod, 3.5f }, { kDelayPingPong, 1 },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 2.0f }, { kVerbDecay, 4.5f }, { kOutput, -4.8f } }) },

    // Modern blues: glassy, slightly compressed cleans, a smooth edge, a light screamer for leads
    { "Modern Blues - Glassy Clean", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 3.7f }, { kTreble, 5.1f }, { kMiddle, 2.8f }, { kBass, 6.0f }, { kBright, 1 },
        { kCompOn, 1 }, { kCompSustain, 4.0f }, { kCompBlend, 5.0f }, { kSpring, 0.8f }, { kMaster, 6.5f },
        { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 3.0f }, { kMicDistance, 2.5f }, { kRectifier, 2 },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.8f }, { kVerbDecay, 4.0f }, { kOutput, 2.0f } }) },

    { "Modern Blues - Neo-Soul Clean", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 4.2f }, { kTreble, 4.5f }, { kMiddle, 5.4f }, { kBass, 6.3f }, { kCompOn, 1 },
        { kCompSustain, 5.0f }, { kCompBlend, 6.0f }, { kMaster, 6.3f }, { kCabinet, 2 }, { kMicType, 2 },
        { kMicPosition, 3.5f }, { kMicDistance, 3.0f }, { kDelayOn, 1 }, { kDelaySync, 4 }, { kDelayMix, 1.0f },
        { kDelayFeedback, 1.5f }, { kDelayTone, 4.0f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 2.2f },
        { kVerbDecay, 4.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 0 },
        { kSpring, 1.8f }, { kOutput, -2.9f } }) },

    { "Modern Blues - Edge", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 7.0f }, { kTreble, 5.1f }, { kMiddle, 3.2f }, { kBass, 5.4f }, { kBright, 1 },
        { kCompOn, 1 }, { kCompSustain, 3.0f }, { kCompBlend, 4.0f }, { kSpring, 1.3f }, { kMaster, 7.5f },
        { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 3.0f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 1.5f }, { kVerbDecay, 4.0f }, { kOutput, -0.7f } }) },

    { "Modern Blues - Gold Lead", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 6.0f },
        { kTsOn, 1 }, { kTsDrive, 2.5f }, { kTsTone, 5.5f }, { kTsLevel, 5.0f }, { kSpring, 3.2f }, { kMaster, 6.6f },
        { kPresence, 5.0f }, { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 3.5f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 2.5f }, { kDelayTone, 4.5f }, { kVerbOn, 1 },
        { kVerbType, 0 }, { kVerbMix, 1.8f }, { kVerbDecay, 4.5f }, { kOutput, -5.5f } }) },

    { "Modern Blues - Trio Crunch", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 8.1f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 5.4f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 3.0f }, { kTsTone, 8.0f }, { kTsLevel, 6.5f }, { kSpring, 1.3f }, { kMaster, 8.0f },
        { kCabinet, 2 }, { kMicType, 0 }, { kMicPosition, 3.0f }, { kRoom, 3.0f }, { kOutput, -2.0f } }) },

    { "Modern Blues - Warm Ballad", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 4.6f }, { kTreble, 3.0f }, { kMiddle, 6.0f }, { kBass, 6.3f }, { kCompOn, 1 },
        { kCompSustain, 4.0f }, { kCompBlend, 5.0f }, { kMaster, 6.6f }, { kCabinet, 4 }, { kMicType, 1 },
        { kMicPosition, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 3.0f },
        { kDelayMod, 3.5f }, { kDelayTone, 3.5f }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2.5f },
        { kVerbDecay, 6.0f }, { kBright, 0 }, { kSpring, 1.8f }, { kOutput, -4.8f } }) },

    { "Texas Blues - Storm Lead", "Classic Styles/Texas Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 8.5f }, { kTreble, 6.0f }, { kMiddle, 3.5f }, { kBass, 5.4f }, { kBright, 1 },
        { kTsOn, 1 }, { kTsDrive, 2.0f }, { kTsTone, 7.5f }, { kTsLevel, 7.5f }, { kSpring, 2.5f }, { kMaster, 9.0f },
        { kPresence, 6.0f }, { kCabinet, 3 }, { kMicDistance, 2.5f }, { kRectifier, 1 }, { kOutput, -1.7f } }) },

    { "Texas Blues - Ballad Clean", "Classic Styles/Texas Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 5.6f }, { kTreble, 5.1f }, { kMiddle, 3.2f }, { kBass, 6.0f }, { kBright, 1 },
        { kVibeOn, 1 }, { kVibeSpeed, 3.0f }, { kVibeIntensity, 5.0f }, { kVibeMode, 0 }, { kSpring, 2.5f },
        { kMaster, 8.0f }, { kCabinet, 3 }, { kMicDistance, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.0f }, { kOutput, 2.0f } }) },

    { "British Blues - Combo Crunch", "Classic Styles/British Blues", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.6f }, { kMiddle, 5.3f }, { kBass, 4.8f },
        { kBright, 0 }, { kMaster, 9.0f }, { kPresence, 5.5f }, { kCabinet, 2 }, { kMicType, 0 },
        { kMicPosition, 3.0f }, { kRectifier, 1 }, { kSag, 6.5f }, { kRoom, 3.5f }, { kSpring, 1.8f },
        { kOutput, -9.4f } }) },

    { "British Blues - Woman Tone", "Classic Styles/British Blues", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 0.8f }, { kMiddle, 6.7f }, { kBass, 4.8f },
        { kBright, 0 }, { kTsOn, 1 }, { kTsDrive, 4.0f }, { kTsTone, 2.5f }, { kTsLevel, 7.0f }, { kSpring, 2.5f },
        { kMaster, 8.5f }, { kPresence, 3.0f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 4.5f },
        { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 1.8f }, { kVerbDecay, 4.5f }, { kOutput, -10.2f } }) },

    { "Psychedelic - Fuzz & Vibe", "Classic Styles/Psychedelic", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 9.0f }, { kTreble, 5.4f }, { kMiddle, 4.7f }, { kBass, 5.2f },
        { kBright, 0 }, { kFuzzOn, 1 }, { kFuzzFuzz, 8.0f }, { kFuzzVolume, 5.5f }, { kFuzzBias, 5.0f },
        { kVibeOn, 1 }, { kVibeSpeed, 4.0f }, { kVibeIntensity, 7.0f }, { kVibeMode, 0 }, { kSpring, 2.5f },
        { kMaster, 8.5f }, { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 3.5f },
        { kRoom, 3.5f }, { kRoomSize, 2 }, { kOutput, -10.0f } }) },

    { "Psychedelic - Soft Ballad", "Classic Styles/Psychedelic", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 8.4f }, { kTreble, 3.1f }, { kMiddle, 4.2f }, { kBass, 5.2f },
        { kBright, 0 }, { kVibeOn, 1 }, { kVibeSpeed, 3.0f }, { kVibeIntensity, 6.0f }, { kVibeMode, 0 },
        { kSpring, 2.5f }, { kMaster, 8.0f }, { kPresence, 4.5f }, { kCabinet, 4 }, { kMicType, 1 },
        { kMicPosition, 3.5f }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2.0f }, { kVerbDecay, 5.0f },
        { kOutput, -7.5f } }) },

    { "Memphis Blues - Sweet Sustain", "Classic Styles/Memphis Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 7.2f }, { kTreble, 4.6f }, { kMiddle, 4.2f }, { kBass, 4.8f }, { kBright, 0 },
        { kCompOn, 1 }, { kCompSustain, 4.0f }, { kCompBlend, 5.0f }, { kSpring, 1.3f }, { kMaster, 8.0f },
        { kCabinet, 2 }, { kMicType, 1 }, { kMicPosition, 3.5f }, { kRectifier, 2 }, { kRoom, 3.5f },
        { kOutput, -1.0f } }) },

    { "Space Rock - Fuzz Lead", "Classic Styles/Space Rock", makePreset({
        { kAmpModel, 0 }, { kGain, 4.8f }, { kTreble, 6.9f }, { kMiddle, 2.8f }, { kBass, 4.8f }, { kBright, 1 },
        { kFuzzOn, 1 }, { kFuzzFuzz, 8.0f }, { kFuzzVolume, 5.0f }, { kFuzzBias, 5.5f }, { kSpring, 0.0f },
        { kMaster, 7.0f }, { kCabinet, 2 }, { kMicType, 0 }, { kMicPosition, 3.0f }, { kRectifier, 2 },
        { kDelayOn, 1 }, { kDelaySync, 0 }, { kDelayTime, 440.0f }, { kDelayMix, 2.5f }, { kDelayFeedback, 4.0f },
        { kDelayMod, 3.0f }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2.5f }, { kVerbDecay, 6.5f },
        { kOutput, -0.9f } }) },

    { "Space Rock - Clean Echo", "Classic Styles/Space Rock", makePreset({
        { kAmpModel, 0 }, { kGain, 3.3f }, { kTreble, 5.6f }, { kMiddle, 2.8f }, { kBass, 5.7f }, { kBright, 0 },
        { kCompOn, 1 }, { kCompSustain, 5.0f }, { kCompBlend, 6.0f }, { kSpring, 0.0f }, { kMaster, 6.5f },
        { kCabinet, 2 }, { kMicType, 2 }, { kMicPosition, 3.0f }, { kRectifier, 2 }, { kDelayOn, 1 },
        { kDelaySync, 3 }, { kDelayMix, 3.0f }, { kDelayFeedback, 4.0f }, { kDelayMod, 3.0f }, { kVerbOn, 1 },
        { kVerbType, 1 }, { kVerbMix, 2.5f }, { kVerbDecay, 6.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.0f }, { kOutput, 2.4f } }) },

    { "Fingerstyle Rock - Clean", "Classic Styles/Fingerstyle Rock", makePreset({
        { kAmpModel, 0 }, { kGain, 4.8f }, { kTreble, 5.1f }, { kMiddle, 3.8f }, { kBass, 5.4f }, { kBright, 0 },
        { kCompOn, 1 }, { kCompSustain, 4.5f }, { kCompBlend, 6.0f }, { kSpring, 1.3f }, { kMaster, 7.0f },
        { kCabinet, 1 }, { kMicType, 0 }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.0f }, { kRoom, 3.0f }, { kOutput, 0.6f } }) },

    { "Blues Rock - Singing Lead", "Classic Styles/Blues Rock", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 5.3f }, { kBass, 5.2f },
        { kBright, 0 }, { kTsOn, 1 }, { kTsDrive, 4.0f }, { kTsTone, 6.0f }, { kTsLevel, 7.5f }, { kMaster, 9.0f },
        { kPresence, 5.5f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 3.5f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 2.0f }, { kDelayFeedback, 3.5f }, { kDelayMod, 3.0f }, { kVerbOn, 1 },
        { kVerbType, 1 }, { kVerbMix, 2.5f }, { kVerbDecay, 6.5f }, { kSpring, 1.8f }, { kOutput, -10.4f } }) },

    { "Blues Rock - Pushed Gold Lead", "Classic Styles/Blues Rock", makePreset({
        { kAmpModel, 2 }, { kGain, 5.9f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.3f }, { kBass, 5.7f },
        { kHorseOn, 1 }, { kHorseGain, 3.0f }, { kHorseTreble, 5.5f }, { kHorseOutput, 5.0f }, { kSpring, 2.5f },
        { kMaster, 7.0f }, { kPresence, 5.0f }, { kCabinet, 4 }, { kMicType, 0 }, { kMicPosition, 3.5f },
        { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.6f }, { kDelayFeedback, 2.5f }, { kVerbOn, 1 },
        { kVerbType, 0 }, { kVerbMix, 1.8f }, { kVerbDecay, 4.5f }, { kOutput, -5.3f } }) },

    { "Fusion Blues - Overdrive Channel", "Classic Styles/Fusion Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 8.8f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 5.7f },
        { kSpring, 3.2f }, { kMaster, 6.6f }, { kPresence, 5.0f }, { kCabinet, 4 }, { kMicType, 1 },
        { kMicPosition, 3.5f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.4f }, { kDelayFeedback, 2.0f },
        { kDelayTone, 4.5f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.6f }, { kVerbDecay, 4.0f },
        { kOutput, -5.3f } }) },

    // ---- 6.0: Pure Boost, Screamer BB, Bucket Echo, Doubler, dual amp. New presets go to the
    // end: hosts store the program number
    { "Slapback Twang", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 4.8f }, { kTreble, 5.1f }, { kMiddle, 3.2f }, { kBass, 5.7f }, { kCompOn, 1 },
        { kCompSustain, 3 }, { kCompBlend, 5 }, { kEchoOn, 1 }, { kEchoTime, 115 }, { kEchoRepeats, 0.9f },
        { kEchoMix, 5 }, { kSpring, 0.8f }, { kMaster, 7 }, { kCabinet, 2 }, { kMicPosition, 3 }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 1 }, { kOutput, 1.9f } }) },

    { "Fat Single Coil Clean", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 3.4f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 5.4f }, { kBoostOn, 1 },
        { kBoostGain, 0.64f }, { kBoostFat, 1 }, { kSpring, 1.8f }, { kMaster, 7 }, { kCabinet, 1 },
        { kMicPosition, 3.5f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 4 },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 0 }, { kOutput, 1.9f } }) },

    { "Wide Doubled Clean", "Clean", makePreset({
        { kAmpModel, 0 }, { kGain, 3.4f }, { kTreble, 5.1f }, { kMiddle, 3.2f }, { kBass, 5.7f }, { kCompOn, 1 },
        { kCompSustain, 3 }, { kCompBlend, 5 }, { kSpring, 0 }, { kMaster, 7 }, { kCabinet, 2 }, { kMicType, 2 },
        { kMicPosition, 4 }, { kDoublerOn, 1 }, { kDoublerTime, 18 }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 2 }, { kVerbDecay, 4.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kBright, 0 }, { kOutput, 4.9f } }), -2.5f },

    { "Fat Neck Boost", "Warm", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 6.1f }, { kBright, 1 }, { kTreble, 2.7f }, { kMiddle, 4.2f },
        { kBass, 4.8f }, { kBoostOn, 1 }, { kBoostGain, 1.11f }, { kBoostFat, 1 }, { kSpring, 0.8f },
        { kMaster, 7.5f }, { kCabinet, 1 }, { kMicType, 1 }, { kMicPosition, 3 }, { kRoom, 3.0f }, { kOutput, -6.9f } }) },

    { "Dark Echo Ballad", "Warm", makePreset({
        { kAmpModel, 0 }, { kGain, 5.5f }, { kTreble, 4.6f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 0 },
        { kEchoOn, 1 }, { kEchoTime, 380 }, { kEchoRepeats, 3 }, { kEchoMix, 3.4f }, { kSpring, 1.3f },
        { kMaster, 7 }, { kCabinet, 1 }, { kMicType, 1 }, { kMicPosition, 3.5f }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 2 }, { kVerbDecay, 5.5f }, { kOutput, 1.8f } }) },

    { "Velvet BB Drive", "Warm", makePreset({
        { kAmpModel, 2 }, { kGain, 4.5f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6 }, { kBass, 5.7f },
        { kBreakerOn, 1 }, { kBreakerGain, 5.0f }, { kBreakerTone, 9.0f }, { kBreakerVolume, 5.8f }, { kSpring, 0 },
        { kMaster, 6.6f }, { kCabinet, 4 }, { kMicType, 1 }, { kMicPosition, 3.5f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 1.8f }, { kVerbDecay, 4 }, { kOutput, -4.5f } }) },

    { "Rockabilly Slap", "Blues & Crunch", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 8.1f }, { kBright, 1 }, { kTreble, 4.2f }, { kMiddle, 3.7f },
        { kBass, 4.8f }, { kEchoOn, 1 }, { kEchoTime, 125 }, { kEchoRepeats, 0.4f }, { kEchoMix, 5.8f },
        { kSpring, 0.8f }, { kMaster, 7.5f }, { kCabinet, 3 }, { kMicPosition, 3 }, { kRoom, 3.0f }, { kRoomSize, 0 },
        { kOutput, -3.9f } }), -0.8f },

    { "Open BB Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 5.9f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 4.8f },
        { kBreakerOn, 1 }, { kBreakerGain, 5.5f }, { kBreakerTone, 9.0f }, { kBreakerVolume, 5.9f },
        { kSpring, 1.3f }, { kMaster, 7.5f }, { kCabinet, 1 }, { kOutput, -2.8f } }) },

    { "Brit BB Stack", "Blues & Crunch", makePreset({
        { kAmpModel, 3 }, { kGain, 9.2f }, { kBright, 1 }, { kTreble, 3.1f }, { kMiddle, 4.2f }, { kBass, 4.8f },
        { kBreakerOn, 1 }, { kBreakerGain, 6.5f }, { kBreakerTone, 9.0f }, { kBreakerVolume, 6.3f }, { kSpring, 0 },
        { kMaster, 8 }, { kCabinet, 7 }, { kMicPosition, 3 }, { kRoom, 3.5f }, { kRoomSize, 2 }, { kOutput, -9.5f } }) },

    { "Double Track Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 3 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 3.1f }, { kMiddle, 4.2f }, { kBass, 4.8f },
        { kSpring, 0 }, { kMaster, 8 }, { kCabinet, 4 }, { kMicPosition, 3 }, { kDoublerOn, 1 }, { kDoublerTime, 22 },
        { kOutput, -8.3f } }) },

    { "Twin Rig Blues (Dual)", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 5.2f },
        { kSpring, 1.3f }, { kMaster, 7.5f }, { kCabinet, 1 }, { kAmpBOn, 1 }, { kAmpBModel, 1 }, { kAmpBGain, 8.1f },
        { kAmpBBlend, 4.3f }, { kAmpBSpread, 7 }, { kOutput, 0.0f } }), -0.7f },

    { "Boosted Tweed Solo", "Lead", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kBright, 1 }, { kTreble, 3.1f }, { kMiddle, 4.7f },
        { kBass, 4.1f }, { kBoostOn, 1 }, { kBoostGain, 2.37f }, { kSpring, 0.5f }, { kMaster, 8 }, { kSag, 6 },
        { kCabinet, 3 }, { kMicPosition, 3 }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.6f },
        { kDelayFeedback, 2.5f }, { kOutput, -8.1f } }) },

    { "Stacked Drive Lead", "Lead", makePreset({
        { kAmpModel, 0 }, { kGain, 6.7f }, { kTreble, 5.1f }, { kMiddle, 3.8f }, { kBass, 4.8f }, { kBright, 0 },
        { kBreakerOn, 1 }, { kBreakerGain, 5.5f }, { kBreakerTone, 10.0f }, { kBreakerVolume, 5.7f }, { kHorseOn, 1 },
        { kHorseGain, 3.5f }, { kHorseTreble, 5 }, { kHorseOutput, 5.5f }, { kSpring, 1.8f }, { kMaster, 7.5f },
        { kCabinet, 1 }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 2.5f },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.5f }, { kOutput, -3.3f } }) },

    { "Gold Echo Lead", "Lead", makePreset({
        { kAmpModel, 2 }, { kGain, 7.5f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6.3f }, { kBass, 5.7f },
        { kBoostOn, 1 }, { kBoostGain, 1.04f }, { kEchoOn, 1 }, { kEchoTime, 360 }, { kEchoRepeats, 2.6f },
        { kEchoMix, 2.7f }, { kMaster, 6.6f }, { kPresence, 5.5f }, { kSpring, 0 }, { kCabinet, 4 },
        { kMicPosition, 4 }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 1.8f }, { kVerbDecay, 5 },
        { kOutput, -4.5f } }) },

    { "Lo-Fi Echo Trails", "Effects", makePreset({
        { kAmpModel, 0 }, { kGain, 4.0f }, { kBright, 1 }, { kTreble, 5.6f }, { kMiddle, 2.8f }, { kBass, 4.8f },
        { kEchoOn, 1 }, { kEchoTime, 580 }, { kEchoRepeats, 4.8f }, { kEchoMix, 5.8f }, { kSpring, 1.8f },
        { kMaster, 7 }, { kCabinet, 2 }, { kMicType, 2 }, { kMicPosition, 4 }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 3 }, { kVerbDecay, 6.5f }, { kOutput, 3.5f } }) },

    { "Fuzz Echo Drift", "Effects", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 6.1f }, { kBright, 1 }, { kTreble, 4.8f }, { kMiddle, 4.2f },
        { kBass, 4.8f }, { kFuzzOn, 1 }, { kFuzzFuzz, 6.5f }, { kFuzzVolume, 3.4f }, { kFuzzBias, 5 }, { kEchoOn, 1 },
        { kEchoTime, 430 }, { kEchoRepeats, 4.3f }, { kEchoMix, 4.2f }, { kSpring, 0.5f }, { kMaster, 7.5f },
        { kCabinet, 3 }, { kMicType, 1 }, { kMicPosition, 3 }, { kVerbOn, 1 }, { kVerbType, 1 }, { kVerbMix, 2 },
        { kVerbDecay, 5 }, { kOutput, -5.7f } }) },

    { "Modern Blues - Slapback Clean", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 4.8f }, { kTreble, 5.6f }, { kMiddle, 3.2f }, { kBass, 5.7f }, { kCompOn, 1 },
        { kCompSustain, 3.5f }, { kCompBlend, 6 }, { kEchoOn, 1 }, { kEchoTime, 135 }, { kEchoRepeats, 1.3f },
        { kEchoMix, 3.4f }, { kSpring, 1.3f }, { kMaster, 7 }, { kCabinet, 1 }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kBright, 0 }, { kOutput, 1.0f } }) },

    { "Modern Blues - Open BB Crunch", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 4.8f },
        { kBreakerOn, 1 }, { kBreakerGain, 4.5f }, { kBreakerTone, 9.0f }, { kBreakerVolume, 6.4f },
        { kSpring, 1.3f }, { kMaster, 7.5f }, { kCabinet, 2 }, { kMicPosition, 3.5f }, { kOutput, -1.3f } }) },

    { "Modern Blues - Boosted Lead", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 6.0f }, { kBright, 1 }, { kTreble, 3.5f }, { kMiddle, 6 }, { kBass, 5.7f },
        { kTsOn, 1 }, { kTsDrive, 2.5f }, { kTsTone, 5.5f }, { kTsLevel, 4.5f }, { kBoostOn, 1 },
        { kBoostGain, 1.19f }, { kBoostPos, 1 }, { kSpring, 0 }, { kMaster, 6.6f }, { kPresence, 5.5f },
        { kCabinet, 4 }, { kMicPosition, 4 }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.8f },
        { kDelayFeedback, 2.5f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.8f }, { kVerbDecay, 4.5f },
        { kOutput, -4.7f } }) },

    { "Rockabilly - Bright Twang", "Classic Styles/Rockabilly", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 6.7f }, { kBright, 1 }, { kTreble, 4.8f }, { kMiddle, 3.2f },
        { kBass, 4.8f }, { kEchoOn, 1 }, { kEchoTime, 140 }, { kEchoRepeats, 1.3f }, { kEchoMix, 5.8f },
        { kSpring, 1.8f }, { kMaster, 7.5f }, { kCabinet, 2 }, { kMicType, 2 }, { kMicPosition, 3.5f },
        { kOutput, -1.0f } }), -2.0f },

    // 6.2: the Steel, with a dynamic and a ribbon microphone
    { "Steel Big Clean", "Clean", makePreset({
        { kAmpModel, 4 }, { kGain, 4.8f }, { kTreble, 6.6f }, { kMiddle, 3.7f }, { kBass, 5.4f }, { kBright, 0 },
        { kLowFilter, 2 }, { kHighFilter, 3 }, { kSpring, 1.3f }, { kMaster, 7.0f }, { kCabinet, 2 },
        { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kOutput, 5.9f } }), -7.5f },

    { "Steel Edge", "Blues & Crunch", makePreset({
        { kAmpModel, 4 }, { kGain, 6.2f }, { kTreble, 6.6f }, { kMiddle, 4.2f }, { kBass, 5.2f }, { kBright, 0 },
        { kLowFilter, 2 }, { kHighFilter, 3 }, { kSpring, 0.8f }, { kMaster, 7.3f }, { kCabinet, 4 },
        { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kOutput, -3.3f } }), -1.2f },

    { "Modern Blues - Steel Headroom", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 4 }, { kGain, 4.6f }, { kTreble, 6.9f }, { kMiddle, 3.7f }, { kBass, 5.4f }, { kBright, 0 },
        { kLowFilter, 3 }, { kHighFilter, 3 }, { kCompOn, 1 }, { kCompSustain, 3.0f }, { kCompBlend, 5.0f },
        { kSpring, 1.8f }, { kMaster, 6.6f }, { kCabinet, 2 }, { kMicPosition, 3.5f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kOutput, 4.4f } }), -6.0f },

    // slow blues rhythm: at the edge of breakup, thick low mids, plate behind the springs
    { "Modern Blues - Half-Time Groove", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 4 }, { kGain, 5.5f }, { kTreble, 6.3f }, { kMiddle, 4.7f }, { kBass, 5.4f }, { kBright, 0 },
        { kLowFilter, 2 }, { kHighFilter, 3 }, { kCompOn, 1 }, { kCompSustain, 2.5f }, { kCompBlend, 4.0f },
        { kSpring, 1.3f }, { kMaster, 7.0f }, { kPresence, 4.5f }, { kCabinet, 2 }, { kMicPosition, 4.0f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.5f }, { kMic2Distance, 2.0f }, { kVerbOn, 1 },
        { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 4.5f }, { kOutput, -1.5f } }), -2.0f },

    // 7.0: the Carbon in its own cabinet, with the speaker moving as far as the real one.
    // It has headroom to spare: master up, the gain sets how hard the power tubes work
    { "Carbon Clean", "Clean", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.5f }, { kTreble, 5.2f }, { kMiddle, 3.7f }, { kBass, 6.3f },
        { kBright, 1 }, { kDeepSwitch, 1 }, { kSpring, 2.5f }, { kMaster, 7.7f }, { kCabinet, 6 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kOutput, 5.7f } }), -5.7f },

    { "Carbon Spring Wash", "Clean", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.3f }, { kTreble, 5.2f }, { kMiddle, 3.2f }, { kBass, 6.0f },
        { kBright, 0 }, { kDeepSwitch, 1 }, { kSpringSend, 7.5f }, { kSpring, 4.1f }, { kMaster, 7.7f },
        { kPresence, 5.5f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kOutput, 8.5f } }), -7.4f },

    { "Carbon Velvet Neck", "Warm", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.9f }, { kTreble, 5.2f }, { kMiddle, 3.7f }, { kBass, 6.0f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kDeepSwitch, 1 }, { kSpring, 1.8f }, { kMaster, 7.7f },
        { kPresence, 4.0f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicType, 1 }, { kMicPosition, 3.0f },
        { kMicDistance, 2.0f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 4.5f },
        { kOutput, 4.1f } }), -5.7f },

    { "Carbon Edge", "Blues & Crunch", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 7.4f }, { kTreble, 5.5f }, { kMiddle, 4.2f }, { kBass, 5.2f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kDeepSwitch, 1 }, { kSpring, 1.3f }, { kMaster, 8.5f }, { kCabinet, 6 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kRoom, 3.0f }, { kOutput, -2.0f } }), -0.8f },

    { "Carbon Wide Open", "Blues & Crunch", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 10.0f }, { kTreble, 5.5f }, { kMiddle, 4.7f }, { kBass, 3.5f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kSpring, 0.8f }, { kMaster, 10.0f }, { kPresence, 4.5f },
        { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.0f }, { kRoom, 3.5f }, { kRoomSize, 2 }, { kOutput, -5.2f } }) },

    { "Carbon Singing Lead", "Lead", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 6.6f }, { kTreble, 4.7f }, { kMiddle, 4.7f }, { kBass, 5.4f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kDeepSwitch, 1 }, { kHorseOn, 1 }, { kHorseGain, 5.0f },
        { kHorseTreble, 7.5f }, { kHorseOutput, 7.0f }, { kBoostOn, 1 }, { kBoostGain, 1.04f }, { kBoostPos, 1 },
        { kSpring, 0.8f }, { kMaster, 8.5f }, { kPresence, 4.5f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f },
        { kMicPosition, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.8f }, { kDelayFeedback, 2.5f },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 4.5f }, { kOutput, -6.4f } }) },

    { "Modern Blues - Carbon Stage", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.5f }, { kTreble, 5.5f }, { kMiddle, 3.2f }, { kBass, 6.0f },
        { kBright, 1 }, { kDeepSwitch, 1 }, { kCompOn, 1 }, { kCompSustain, 3.0f }, { kCompBlend, 5.0f },
        { kSpringSend, 5.5f }, { kSpring, 3.2f }, { kMaster, 7.7f }, { kPresence, 5.5f }, { kCabinet, 6 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.0f }, { kDelayFeedback, 2.0f }, { kOutput, 2.5f } }), -3.1f },

    { "Modern Blues - Carbon Drive", "Classic Styles/Modern Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 6.2f }, { kTreble, 5.2f }, { kMiddle, 3.7f }, { kBass, 5.7f },
        { kBright, 0 }, { kDeepSwitch, 1 }, { kTsOn, 1 }, { kTsDrive, 3.5f }, { kTsTone, 7.5f }, { kTsLevel, 7.5f },
        { kSpring, 1.8f }, { kMaster, 8.1f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kRoom, 3.0f }, { kOutput, -5.3f } }) },
    // 7.0: the guitar sounds of soulful blues pop of the mid 2000s: clean amps with headroom, light
    // pedals in front, single coils. The speaker moves as far as the real one in all of them
    { "Soul Blues - Sunday Groove", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.5f }, { kTreble, 4.7f }, { kMiddle, 4.2f }, { kBass, 5.7f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kCompOn, 1 }, { kCompSustain, 4.0f }, { kCompBlend, 5.5f },
        { kSpring, 0.8f }, { kMaster, 7.7f }, { kPresence, 4.5f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f },
        { kMicPosition, 4.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kRoom, 3.0f },
        { kOutput, 2.9f } }), -3.2f },

    { "Soul Blues - Talking Filter", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.5f }, { kTreble, 5.2f }, { kMiddle, 3.2f }, { kBass, 7.1f },
        { kBright, 1 }, { kDeepSwitch, 1 }, { kWahOn, 1 }, { kWahMode, 1 }, { kWahPedal, 1.8f }, { kWahSens, 4.5f },
        { kWahReso, 2.5f }, { kBoostOn, 1 }, { kBoostGain, 0.56f }, { kBoostFat, 1 }, { kCompOn, 1 },
        { kCompSustain, 4.0f }, { kCompBlend, 5.0f }, { kSpring, 0.8f }, { kMaster, 7.7f }, { kCabinet, 6 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kDelayOn, 1 }, { kDelaySync, 4 }, { kDelayMix, 1.0f }, { kDelayFeedback, 2.0f }, { kDelayTone, 4.0f },
        { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 4.0f }, { kOutput, -0.8f } }) },

    { "Soul Blues - Echo Pulse", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 4 }, { kGain, 5.2f }, { kTreble, 6.6f }, { kMiddle, 3.7f }, { kBass, 5.2f }, { kBright, 0 },
        { kLowFilter, 2 }, { kHighFilter, 3 }, { kHorseOn, 1 }, { kHorseGain, 2.0f }, { kHorseTreble, 7.5f },
        { kHorseOutput, 4.0f }, { kCompOn, 1 }, { kCompSustain, 3.0f }, { kCompBlend, 5.0f }, { kSpring, 0.2f },
        { kMaster, 7.0f }, { kCabinet, 2 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 3 }, { kDelayMix, 3.0f },
        { kDelayFeedback, 3.0f }, { kDelayTone, 4.5f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 1.2f },
        { kVerbDecay, 4.0f }, { kOutput, -5.1f } }) },

    { "Soul Blues - Slow Six-Eight", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 6.2f }, { kTreble, 5.2f }, { kMiddle, 4.2f }, { kBass, 5.7f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kDeepSwitch, 1 }, { kHorseOn, 1 }, { kHorseGain, 2.0f },
        { kHorseTreble, 7.0f }, { kHorseOutput, 4.5f }, { kSpring, 1.8f }, { kMaster, 8.1f }, { kPresence, 4.5f },
        { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 4.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 4.5f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 2.2f }, { kVerbDecay, 5.0f },
        { kOutput, -4.2f } }) },

    { "Soul Blues - Heartland Fingers", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 0 }, { kGain, 3.7f }, { kTreble, 4.6f }, { kMiddle, 3.2f }, { kBass, 5.7f }, { kBright, 0 },
        { kCompOn, 1 }, { kCompSustain, 4.0f }, { kCompBlend, 5.0f }, { kSpring, 1.3f }, { kMaster, 7.5f },
        { kCabinet, 2 }, { kSpeakerDrive, 5.0f }, { kMicType, 1 }, { kMicPosition, 2.5f }, { kMicDistance, 2.0f },
        { kMic2On, 1 }, { kMic2Type, 2 }, { kMic2Position, 4.0f }, { kMic2Level, -8.0f }, { kRoom, 3.5f },
        { kRoomSize, 0 }, { kOutput, 2.8f } }), -1.5f },

    { "Soul Blues - Night Bird", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 6.2f }, { kTreble, 5.5f }, { kMiddle, 3.7f }, { kBass, 4.8f },
        { kBright, 0 }, { kMidSwitch, 1 }, { kBreakerOn, 1 }, { kBreakerGain, 3.0f }, { kBreakerTone, 9.0f },
        { kBreakerVolume, 6.1f }, { kSpring, 0.5f }, { kMaster, 8.1f }, { kPresence, 5.5f }, { kCabinet, 6 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f },
        { kRoom, 3.0f }, { kOutput, -2.7f } }) },

    { "Soul Blues - Ember Rhythm", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 5 }, { kSpringTank, 1 }, { kGain, 5.9f }, { kTreble, 5.5f }, { kMiddle, 3.2f }, { kBass, 6.0f },
        { kBright, 1 }, { kDeepSwitch, 1 }, { kCompOn, 1 }, { kCompSustain, 2.5f }, { kCompBlend, 4.5f },
        { kSpring, 1.8f }, { kMaster, 8.1f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 },
        { kDelayMix, 1.4f }, { kDelayFeedback, 2.5f }, { kDelayTone, 4.0f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 1.8f }, { kVerbDecay, 4.5f }, { kOutput, 0.5f } }), -3.1f },

    { "Soul Blues - Ember Lead", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 2 }, { kGain, 5.9f }, { kTreble, 3.5f }, { kMiddle, 6.0f }, { kBass, 7.5f }, { kBright, 0 },
        { kTsOn, 1 }, { kTsDrive, 3.0f }, { kTsTone, 7.0f }, { kTsLevel, 6.0f }, { kSpring, 3.2f }, { kMaster, 7.0f },
        { kPresence, 4.5f }, { kCabinet, 6 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 4.0f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 2.0f },
        { kDelayFeedback, 3.0f }, { kDelayTone, 4.0f }, { kVerbOn, 1 }, { kVerbType, 0 }, { kVerbMix, 2.0f },
        { kVerbDecay, 5.0f }, { kOutput, -4.2f } }) },

    { "Soul Blues - Swirl Finale", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 4.2f }, { kBass, 5.2f },
        { kBright, 0 }, { kVibeOn, 1 }, { kVibeSpeed, 4.5f }, { kVibeIntensity, 5.5f }, { kVibeMode, 0 },
        { kMaster, 8.0f }, { kPresence, 5.0f }, { kCabinet, 4 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kVerbOn, 1 }, { kVerbType, 0 },
        { kVerbMix, 1.8f }, { kVerbDecay, 4.5f }, { kSpring, 1.8f }, { kOutput, -8.6f } }) },

    { "Soul Blues - After Hours", "Classic Styles/Soul Blues", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 7.3f }, { kTreble, 2.7f }, { kMiddle, 4.2f }, { kBass, 5.4f },
        { kBright, 0 }, { kSpring, 0.8f }, { kMaster, 7.5f }, { kSag, 6.0f }, { kCabinet, 2 },
        { kSpeakerDrive, 5.0f }, { kMicType, 1 }, { kMicPosition, 2.5f }, { kMicDistance, 2.0f }, { kMic2On, 1 },
        { kMic2Type, 0 }, { kMic2Position, 4.0f }, { kRoom, 3.5f }, { kRoomSize, 0 }, { kOutput, -1.2f } }), -3.0f },

    // ---- 9.1: the Brit in front of a closed 4x12 ----
    { "Brit Half Stack", "Blues & Crunch", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.6f }, { kMiddle, 4.7f }, { kBass, 5.2f },
        { kBright, 0 }, { kMaster, 8.5f }, { kPresence, 5.5f }, { kCabinet, 7 }, { kMicPosition, 3.0f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 4.0f }, { kRoom, 3.0f }, { kSpring, 1.8f },
        { kOutput, -8.9f } }) },

    { "Half Stack Lead", "Lead", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kTreble, 3.1f }, { kMiddle, 5.3f }, { kBass, 4.8f },
        { kBright, 0 }, { kHorseOn, 1 }, { kHorseGain, 4.0f }, { kHorseTreble, 6.0f }, { kHorseOutput, 7.5f },
        { kMaster, 8.5f }, { kPresence, 5.0f }, { kCabinet, 7 }, { kMicPosition, 3.5f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 1.6f }, { kDelayFeedback, 2.5f }, { kVerbOn, 1 }, { kVerbType, 1 },
        { kVerbMix, 1.6f }, { kVerbDecay, 4.5f }, { kSpring, 1.8f }, { kOutput, -9.6f } }) },

    { "Warm Half Stack", "Warm", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 7.8f }, { kTreble, 3.1f }, { kMiddle, 4.2f }, { kBass, 5.4f },
        { kBright, 0 }, { kSpring, 1.8f }, { kMaster, 7.5f }, { kPresence, 4.5f }, { kCabinet, 7 }, { kMicType, 1 },
        { kMicPosition, 3.0f }, { kMicDistance, 2.0f }, { kRoom, 3.0f }, { kOutput, -6.0f } }), -1.4f },

    // ---- 12.0: the Texas with its 15-inch speaker, and the big British stack ----
    // As on the originals: MASTER up, the volume alone says how hard the amp works, the speakers move as far as they do
    { "Fifteen Inch Clean", "Clean", makePreset({
        { kAmpModel, 6 }, { kGain, 2.4f }, { kTreble, 5.1f }, { kBass, 5.2f }, { kMiddle, 5.5f }, { kBright, 1 },
        { kSpring, 1.8f }, { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kOutput, 3.5f } }), -5.5f },

    { "Fifteen Inch Surf", "Clean", makePreset({
        { kAmpModel, 6 }, { kGain, 2.5f }, { kTreble, 5.6f }, { kBass, 4.8f }, { kMiddle, 5.0f }, { kBright, 1 },
        { kSpringSend, 7.5f }, { kSpring, 4.1f }, { kTremSpeed, 4.1f }, { kTremDepth, 7.0f }, { kMaster, 10.0f },
        { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 2.5f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 3.0f }, { kOutput, 2.8f } }), -4.0f },

    { "Fifteen Inch Velvet", "Warm", makePreset({
        { kAmpModel, 6 }, { kGain, 2.9f }, { kTreble, 4.6f }, { kBass, 4.8f }, { kMiddle, 6.5f }, { kBright, 0 },
        { kSpring, 1.8f }, { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicType, 1 },
        { kMicPosition, 2.5f }, { kMicDistance, 2.0f }, { kRoom, 3.0f }, { kOutput, 2.7f } }), -5.5f },

    { "Fifteen Inch Breakup", "Blues & Crunch", makePreset({
        { kAmpModel, 6 }, { kGain, 4.3f }, { kTreble, 5.6f }, { kBass, 4.1f }, { kMiddle, 6.0f }, { kBright, 1 },
        { kSpring, 1.3f }, { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f }, { kRoom, 3.0f }, { kOutput, -1.5f } }), -2.5f },

    { "Fifteen Inch Wide Open", "Blues & Crunch", makePreset({
        { kAmpModel, 6 }, { kGain, 10.0f }, { kTreble, 5.6f }, { kBass, 3.0f }, { kMiddle, 6.5f }, { kBright, 0 },
        { kSpring, 0.8f }, { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kRoom, 3.5f }, { kRoomSize, 1 },
        { kOutput, -4.0f } }), -2.0f },

    { "Texas Blues - Big String Lead", "Classic Styles/Texas Blues", makePreset({
        { kAmpModel, 6 }, { kGain, 4.3f }, { kTreble, 5.6f }, { kBass, 4.1f }, { kMiddle, 6.0f }, { kBright, 1 },
        { kTsOn, 1 }, { kTsDrive, 2.5f }, { kTsTone, 6.5f }, { kTsLevel, 8.5f }, { kSpring, 1.3f },
        { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kRoom, 3.0f }, { kOutput, -5.5f } }), -0.5f },

    { "Texas Blues - Fat Shuffle", "Classic Styles/Texas Blues", makePreset({
        { kAmpModel, 6 }, { kGain, 5.0f }, { kTreble, 6.0f }, { kBass, 3.5f }, { kMiddle, 5.5f }, { kBright, 1 },
        { kSpring, 0.8f }, { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 2.5f },
        { kOutput, -3.0f } }), -2.0f },

    { "Texas Blues - Night Garden", "Classic Styles/Texas Blues", makePreset({
        { kAmpModel, 6 }, { kGain, 2.7f }, { kTreble, 4.6f }, { kBass, 5.2f }, { kMiddle, 5.0f }, { kBright, 0 },
        { kVibeOn, 1 }, { kVibeSpeed, 2.5f }, { kVibeIntensity, 4.0f }, { kVibeMode, 0 }, { kSpring, 2.5f },
        { kMaster, 10.0f }, { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicType, 1 }, { kMicPosition, 2.0f },
        { kMicDistance, 2.0f }, { kMic2On, 1 }, { kMic2Type, 0 }, { kMic2Position, 4.0f }, { kVerbOn, 1 },
        { kVerbType, 0 }, { kVerbMix, 1.5f }, { kVerbDecay, 5.0f }, { kOutput, 4.0f } }), -5.5f },

    { "Stack Clean Edge", "Clean", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 2.8f }, { kGain2, 3.6f }, { kTreble, 5.1f }, { kMiddle, 5.0f },
        { kBass, 4.4f }, { kBright, 1 }, { kSpring, 1.3f }, { kMaster, 10.0f }, { kPresence, 4.0f }, { kCabinet, 7 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f },
        { kOutput, -2.0f } }), -1.0f },

    { "Stack Neck Cream", "Warm", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 2.7f }, { kGain2, 6.2f }, { kTreble, 4.1f }, { kMiddle, 7.0f },
        { kBass, 3.1f }, { kBright, 0 }, { kSpring, 0.8f }, { kMaster, 10.0f }, { kPresence, 3.0f }, { kCabinet, 7 },
        { kSpeakerDrive, 5.0f }, { kMicType, 1 }, { kMicPosition, 3.0f }, { kMicDistance, 2.0f }, { kRoom, 3.0f },
        { kOutput, -1.5f } }), -3.5f },

    { "Stack '70 Crunch", "Blues & Crunch", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 5.0f }, { kGain2, 5.0f }, { kTreble, 5.1f }, { kMiddle, 6.0f },
        { kBass, 3.5f }, { kBright, 1 }, { kMaster, 10.0f }, { kPresence, 4.0f }, { kCabinet, 7 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f },
        { kRoom, 2.5f }, { kSpring, 1.8f }, { kOutput, -2.5f } }), -1.5f },

    { "Stack Wide Open", "Blues & Crunch", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 7.4f }, { kGain2, 6.6f }, { kTreble, 4.6f }, { kMiddle, 6.5f },
        { kBass, 2.5f }, { kBright, 0 }, { kMaster, 10.0f }, { kPresence, 4.0f }, { kCabinet, 7 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f },
        { kRoom, 4.0f }, { kRoomSize, 2 }, { kSpring, 1.8f }, { kOutput, -3.0f } }), -1.5f },

    // one amp, one cabinet, no pedal: chords that ring, a band of two guitars leaves room for each other
    { "Hard Rock - Open Chord Riff", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 4.1f }, { kGain2, 3.2f }, { kTreble, 5.6f }, { kMiddle, 6.5f },
        { kBass, 3.1f }, { kBright, 1 }, { kMaster, 10.0f }, { kPresence, 3.0f }, { kCabinet, 7 },
        { kSpeakerDrive, 5.0f }, { kMicPosition, 2.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.0f },
        { kRoom, 3.5f }, { kRoomSize, 1 }, { kSpring, 1.8f }, { kOutput, -2.5f } }), -1.0f },

    { "Hard Rock - Bridge Lead", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 5.9f }, { kGain2, 4.3f }, { kTreble, 5.1f }, { kMiddle, 7.0f },
        { kBass, 2.8f }, { kBright, 0 }, { kBoostOn, 1 }, { kBoostGain, 1.36f }, { kMaster, 10.0f },
        { kPresence, 3.5f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.0f },
        { kDelayFeedback, 2.0f }, { kRoom, 3.5f }, { kRoomSize, 1 }, { kSpring, 1.8f }, { kOutput, -3.0f } }), -1.5f },

    // less mains voltage: everything turned up, but softer and browner
    { "Hard Rock - Browned Out", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 10.0f }, { kGain2, 0.0f }, { kTreble, 5.6f },
        { kMiddle, 7.0f }, { kBass, 3.5f }, { kBright, 1 }, { kVariac, 2.0f }, { kMaster, 10.0f },
        { kPresence, 5.0f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kVerbOn, 1 },
        { kVerbType, 0 }, { kVerbMix, 2.0f }, { kVerbDecay, 4.5f }, { kSpring, 1.8f }, { kOutput, -3.0f } }), -1.0f },

    { "Psychedelic - Stack Fuzz", "Classic Styles/Psychedelic", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 5.0f }, { kGain2, 5.0f }, { kTreble, 5.1f }, { kMiddle, 5.5f },
        { kBass, 3.1f }, { kBright, 0 }, { kFuzzOn, 1 }, { kFuzzFuzz, 8.0f }, { kFuzzVolume, 5.0f },
        { kFuzzBias, 5.0f }, { kMaster, 10.0f }, { kPresence, 4.0f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f },
        { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f }, { kRoom, 3.5f },
        { kRoomSize, 1 }, { kSpring, 1.8f }, { kOutput, -6.0f } }) },

    // the two boosters. With the treble booster the amp is set rather dark: the pedal brings the treble, and only as
    // long as the guitar is turned up. A little back at the guitar, and it is a clear sound without much overdrive
    { "British Blues - Treble Booster Lead", "Classic Styles/British Blues", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 8.6f }, { kTreble, 1.9f }, { kMiddle, 4.7f }, { kBass, 6.3f },
        { kBright, 0 }, { kTrebleOn, 1 }, { kTrebleBoost, 6.5f }, { kTrebleRange, 0 }, { kMaster, 9.0f },
        { kPresence, 3.5f }, { kCabinet, 2 }, { kMicPosition, 3.5f }, { kRectifier, 1 }, { kSag, 6.5f },
        { kRoom, 3.5f }, { kSpring, 1.8f }, { kOutput, -9.1f } }), -0.3f },

    { "Blues Rock - Treble Booster Tweed", "Classic Styles/Blues Rock", makePreset({
        { kAmpModel, 1 }, { kSpringTank, 2 }, { kGain, 8.5f }, { kTreble, 1.9f }, { kMiddle, 4.2f }, { kBass, 6.3f },
        { kBright, 0 }, { kTrebleOn, 1 }, { kTrebleBoost, 6.5f }, { kTrebleRange, 0 }, { kSpring, 0.5f },
        { kMaster, 8.0f }, { kSag, 6.0f }, { kCabinet, 3 }, { kMicPosition, 3.0f }, { kRoom, 3.0f },
        { kOutput, -7.6f } }), -0.1f },

    { "Hard Rock - Dark Riff", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 3.7f }, { kGain2, 5.5f }, { kTreble, 4.6f }, { kMiddle, 7.0f },
        { kBass, 3.5f }, { kBright, 0 }, { kTrebleOn, 1 }, { kTrebleBoost, 6.5f }, { kTrebleRange, 1 },
        { kMaster, 10.0f }, { kPresence, 3.5f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f }, { kRoom, 3.0f }, { kSpring, 1.8f },
        { kOutput, -3.3f } }), -0.2f },

    { "Fifteen Inch Treble Lead", "Lead", makePreset({
        { kAmpModel, 6 }, { kGain, 3.7f }, { kTreble, 4.6f }, { kBass, 5.2f }, { kMiddle, 6.0f }, { kBright, 0 },
        { kTrebleOn, 1 }, { kTrebleBoost, 6.0f }, { kTrebleRange, 1 }, { kSpring, 1.3f }, { kMaster, 10.0f },
        { kCabinet, 8 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 3.0f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.4f }, { kDelayFeedback, 2.5f },
        { kRoom, 3.0f }, { kOutput, -5.0f } }), -0.3f },

    // the radio boost pushes the whole range and holds the peaks
    { "Hard Rock - Radio Riff", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 3.7f }, { kGain2, 2.7f }, { kTreble, 5.6f }, { kMiddle, 6.5f },
        { kBass, 3.1f }, { kBright, 1 }, { kRadioOn, 1 }, { kRadioInput, 4.0f }, { kRadioLimit, 5.0f },
        { kRadioOutput, 2.0f }, { kMaster, 10.0f }, { kPresence, 3.0f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f },
        { kMicPosition, 2.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kRoom, 3.5f },
        { kRoomSize, 1 }, { kSpring, 1.8f }, { kOutput, -3.2f } }), -1.3f },

    { "Hard Rock - Radio Lead", "Classic Styles/Hard Rock", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 5.3f }, { kGain2, 3.7f }, { kTreble, 5.1f }, { kMiddle, 7.0f },
        { kBass, 2.8f }, { kBright, 1 }, { kRadioOn, 1 }, { kRadioInput, 7.0f }, { kRadioLimit, 7.0f },
        { kRadioOutput, 3.5f }, { kMaster, 10.0f }, { kPresence, 3.5f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f },
        { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.0f }, { kDelayOn, 1 },
        { kDelaySync, 2 }, { kDelayMix, 1.0f }, { kDelayFeedback, 2.0f }, { kRoom, 3.5f }, { kRoomSize, 1 },
        { kSpring, 1.8f }, { kOutput, -4.4f } }), -0.5f },

    { "Radio Boost Edge", "Blues & Crunch", makePreset({
        { kAmpModel, 0 }, { kGain, 4.4f }, { kTreble, 5.1f }, { kMiddle, 3.5f }, { kBass, 5.2f }, { kBright, 1 },
        { kRadioOn, 1 }, { kRadioInput, 5.5f }, { kRadioLimit, 7.0f }, { kRadioOutput, 2.5f }, { kSpring, 1.3f },
        { kMaster, 8.0f }, { kCabinet, 1 }, { kMicPosition, 3.0f }, { kMic2On, 1 }, { kMic2Type, 1 },
        { kMic2Position, 3.5f }, { kRoom, 2.5f }, { kOutput, 0.2f } }), -1.4f },

    // the octave fuzz: the octave is strongest around the 12th fret with the neck pickup and TONE turned down
    { "Psychedelic - Octave Lead", "Classic Styles/Psychedelic", makePreset({
        { kAmpModel, 3 }, { kSpringTank, 2 }, { kGain, 5.5f }, { kTreble, 5.0f }, { kMiddle, 6.5f }, { kBass, 4.0f },
        { kBright, 0 }, { kOctaveOn, 1 }, { kOctaveFuzz, 7.0f }, { kOctaveVolume, 5.5f }, { kOctaveSwitch, 1 },
        { kMaster, 10.0f }, { kPresence, 4.0f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f },
        { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f }, { kRoom, 3.5f }, { kRoomSize, 1 },
        { kSpring, 1.8f }, { kOutput, -9.1f } }) },

    { "Psychedelic - Octave & Vibe", "Classic Styles/Psychedelic", makePreset({
        { kAmpModel, 7 }, { kSpringTank, 2 }, { kGain, 4.5f }, { kGain2, 4.5f }, { kTreble, 4.8f }, { kMiddle, 6.0f },
        { kBass, 3.4f }, { kBright, 0 }, { kOctaveOn, 1 }, { kOctaveFuzz, 6.0f }, { kOctaveVolume, 5.0f },
        { kOctaveSwitch, 1 }, { kVibeOn, 1 }, { kVibeSpeed, 3.5f }, { kVibeIntensity, 7.0f }, { kMaster, 10.0f },
        { kPresence, 3.5f }, { kCabinet, 7 }, { kSpeakerDrive, 5.0f }, { kMicPosition, 3.5f }, { kMic2On, 1 },
        { kMic2Type, 1 }, { kMic2Position, 3.5f }, { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.2f },
        { kDelayFeedback, 2.5f }, { kRoom, 3.5f }, { kRoomSize, 1 }, { kSpring, 1.5f }, { kOutput, -3.9f } }) },

    // two overdrives in a row: the first one pushes the second, which stays rather clean by itself
    { "Two Drives Lead", "Lead", makePreset({
        { kAmpModel, 0 }, { kGain, 5.0f }, { kTreble, 5.1f }, { kMiddle, 5.0f }, { kBass, 4.5f }, { kBright, 1 },
        { kTsOn, 1 }, { kTsDrive, 3.0f }, { kTsTone, 5.5f }, { kTsLevel, 6.5f }, { kBreakerOn, 1 },
        { kBreakerGain, 4.0f }, { kBreakerTone, 6.0f }, { kBreakerVolume, 6.0f }, { kSpring, 1.8f }, { kMaster, 7.5f },
        { kCabinet, 2 }, { kMicPosition, 3.5f }, { kMic2On, 1 }, { kMic2Type, 1 }, { kMic2Position, 3.5f },
        { kDelayOn, 1 }, { kDelaySync, 2 }, { kDelayMix, 1.4f }, { kDelayFeedback, 2.5f }, { kRoom, 2.5f },
        { kOutput, -1.6f } }) },
};

static constexpr int kNumPresets = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

// Settings that belong to the player's setup, not to a sound: presets never change them.
// The two that tell the scales of the knobs belong to the sound
inline bool isGlobalParam(int id) noexcept
{
    return id == kInput || id == kInterface || id == kGate || id == kGateRelease || id == kQuality || id == kTunerOn || id == kTunerMute
        || (isLegacyParam(id) && id != kLegacyEngine && id != kLegacyCircuit);
}

// the Output value a preset sets, depending on whether the interface level is known
inline float presetOutput(int index, double interfaceDbu) noexcept
{
    const Preset& q = kPresets[index];
    const float db = q.params[kOutput] + (interfaceDbu < kInterfaceOff ? 0.0f : q.realTrim);
    return std::min(std::max(db, kParamInfo[kOutput].min), kParamInfo[kOutput].max);
}

// apply a preset but keep the user's input level, interface, gate, quality and tuner
inline void applyPreset(AmpParams& p, int index) noexcept
{
    if (index < 0 || index >= kNumPresets)
        return;
    const AmpParams old = p;
    p = kPresets[index].params;
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
        if (isGlobalParam(i)) p[i] = old[i];
    p[kOutput] = presetOutput(index, p[kInterface]);
}

// all settings of a factory preset in a new instance of the plugin
inline AmpParams factorySettings(int index) noexcept
{
    AmpParams p;
    applyPreset(p, index);
    return p;
}

// index of a preset by name, -1 if there is none
inline int findPresetExact(const char* name) noexcept
{
    for (int i = 0; i < kNumPresets; ++i) {
        const char* a = kPresets[i].name;
        const char* b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0)
            return i;
    }
    return -1;
}

// presets renamed after 6.2.0 and, at the end, after 13.0.0: projects store the name of their preset, so the old names
// (as FNV-1a hashes) still lead to it
struct RenamedPreset { uint32_t oldName; const char* name; };
static const RenamedPreset kRenamedPresets[] = {
    { 0x4de31bcbu, "Modern Blues - Glassy Clean" },
    { 0xc2ef1e7au, "Modern Blues - Neo-Soul Clean" },
    { 0x68f660adu, "Modern Blues - Edge" },
    { 0x93c01cd8u, "Modern Blues - Gold Lead" },
    { 0x59f168b8u, "Modern Blues - Trio Crunch" },
    { 0xa783c764u, "Modern Blues - Warm Ballad" },
    { 0x91eed691u, "Modern Blues - Slapback Clean" },
    { 0x7bcae310u, "Modern Blues - Open BB Crunch" },
    { 0x8b7ba03du, "Modern Blues - Boosted Lead" },
    { 0xe9c087b1u, "Modern Blues - Steel Headroom" },
    { 0xe6d1dd6du, "Modern Blues - Half-Time Groove" },
    { 0xdc5b06f1u, "Texas Blues - Storm Lead" },
    { 0x663c881du, "Texas Blues - Ballad Clean" },
    { 0xcd673aa6u, "British Blues - Combo Crunch" },
    { 0xded4113cu, "British Blues - Woman Tone" },
    { 0xda429d54u, "Psychedelic - Fuzz & Vibe" },
    { 0xcae53f39u, "Psychedelic - Soft Ballad" },
    { 0x57ed8123u, "Memphis Blues - Sweet Sustain" },
    { 0x422717bfu, "Space Rock - Fuzz Lead" },
    { 0x51d53a20u, "Space Rock - Clean Echo" },
    { 0xb919b0a7u, "Fingerstyle Rock - Clean" },
    { 0x4d50b917u, "Blues Rock - Singing Lead" },
    { 0xbc7d39c7u, "Blues Rock - Pushed Gold Lead" },
    { 0x2bcd23b5u, "Fusion Blues - Overdrive Channel" },
    { 0xc35e2865u, "Rockabilly - Bright Twang" },
    { 0x471e7b35u, "Glassy Stage Clean" },
    { 0xbc439f27u, "Fat Single Coil Clean" },
    { 0xfbebe5edu, "Brit Blues Lead" },
    { 0x821ca727u, "Soft Brit Rhythm" },
    { 0x5cc71a9au, "Bluesglow Default" },
    { 0xeb781cacu, "Modern Blues - Half-Time Groove" },
    { 0x9a485ee7u, "Warm Brit Breakup" },
    { 0xfbcf6172u, "Golden Push" },
    { 0xf5ea45efu, "Blues Rock - Pushed Gold Lead" },
};

inline uint32_t presetNameHash(const char* name) noexcept
{
    uint32_t h = 2166136261u;
    for (; *name; ++name) h = (h ^ static_cast<unsigned char>(*name)) * 16777619u;
    return h;
}

// the same, but also finds presets by a name they had before
inline int findPreset(const char* name) noexcept
{
    const int i = findPresetExact(name);
    if (i >= 0)
        return i;
    const uint32_t h = presetNameHash(name);
    for (const RenamedPreset& r : kRenamedPresets)
        if (r.oldName == h) return findPresetExact(r.name);
    return -1;
}

} // namespace bf
