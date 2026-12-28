// Bluesglow – what the window knows about the devices
//
// A new amp, cabinet, pedal or rack unit is one more entry here, plus its picture in plugin/ui/graphics
// (and, for pedals and rack units, a function that places its controls). Selectors, galleries, the signal
// chain and the filter of the preset browser take everything from these tables.
#pragma once

#include "Painter.hpp"
#include "Params.hpp"

#include <vector>

namespace bf::ui {

class Ui;

// ---------------------------------------------------------------- knobs, see Controls.cpp
enum class KnobLook { Skirt, Aluminium, Cap, PointerBlack, PointerCream, Studio, Pedal, PedalCream, PedalWhite };

// ---------------------------------------------------------------- amps
struct AmpDevice {
    struct Control { int param; const char* label; float x; };                  // x of its centre
    struct Group { const char* label; bool original; std::vector<Control> knobs; };
    struct Switch { int param; const char* label; float x; bool original; };

    const char* picture;                    // 1200 x 570, "<picture>-small" for the galleries
    const char* text;
    std::vector<const char*> tags;          // filter of the gallery
    int cabinet;                            // the one that belongs to it, value of the parameter
    float panelY;                           // height of the row of knobs
    bool lightPanel;                        // dark letters
    KnobLook knob;
    float knobSize, scaleRadius;
    std::vector<Switch> switches;
    std::vector<Group> groups;              // original: false = the real one does not have these, blue letters
    float lampX;
    uint32_t lampColour;
    struct { float x, y, w; bool engraved; } logo;
    Box cloth;                              // the tubes shine through it
    float clothLight;                       // how much: less through a light one
    struct { const char* picture; int number; const char* name; float size; const char* rectifier; } tubes;   // rectifier: "" = diodes
    float idleMa, topMa;                    // current of one power tube: at rest, played hard
};

inline const std::vector<AmpDevice>& amps()   // in the order of kAmpLabels
{
    static const std::vector<AmpDevice> kAmps {
        { "amp-blackface", "American combo, clean to edge of breakup", { "Clean", "American", "Combo" }, 1, 133, false, KnobLook::Skirt, 1.0f, 29,
          { { kBright, "BRIGHT", 102, false } },
          { { "PREAMP", true, { { kGain, "VOLUME", 180 }, { kTreble, "TREBLE", 262 }, { kBass, "BASS", 344 } } },
            { "SPRINGS", true, { { kSpring, "REVERB", 434 } } },
            { "VIBRATO", true, { { kTremSpeed, "SPEED", 524 }, { kTremDepth, "INTENSITY", 606 } } },
            { "NOT ON THE ORIGINAL", false, { { kMiddle, "MIDDLE", 702 }, { kMaster, "MASTER", 780 }, { kPresence, "PRESENCE", 858 }, { kSag, "SAG", 936 }, { kSpringSend, "SEND", 1014 } } } },
          1105, 0xff3b1f, { 196, 306, 232, false }, { 56, 258, 1088, 312 }, 0.36f, { "tube-power", 2, "6V6", 0.86f, "GZ34" }, 22, 36 },
        { "amp-tweed", "Tweed combo, warm and early to break up", { "Crunch", "American", "Combo" }, 3, 133, true, KnobLook::PointerBlack, 0.8f, 31,
          { { kBright, "BRIGHT", 106, false } },
          { { "PREAMP", true, { { kGain, "VOLUME", 186 }, { kTreble, "TREBLE", 266 }, { kMiddle, "MIDDLE", 346 }, { kBass, "BASS", 426 }, { kPresence, "PRESENCE", 506 } } },
            { "NOT ON THE ORIGINAL", false, { { kMaster, "MASTER", 608 }, { kSag, "SAG", 688 }, { kSpringSend, "SEND", 768 }, { kSpring, "REVERB", 848 }, { kTremSpeed, "SPEED", 928 }, { kTremDepth, "INTENSITY", 1008 } } } },
          1094, 0xff3b1f, { 600, 276, 214, false }, { 104, 328, 992, 242 }, 1.0f, { "tube-power", 2, "5881", 0.94f, "GZ34" }, 38, 75 },
        { "amp-gold", "Boutique combo with overdrive channel", { "Lead", "Boutique", "Combo" }, 4, 133, true, KnobLook::Aluminium, 0.84f, 30,
          { { kBright, "BRIGHT", 102, true } },
          { { "PREAMP", true, { { kGain, "GAIN", 182 }, { kTreble, "TREBLE", 262 }, { kMiddle, "MIDDLE", 342 }, { kBass, "BASS", 422 } } },
            { "POWER AMP", true, { { kMaster, "MASTER", 514 }, { kPresence, "PRESENCE", 594 } } },
            { "NOT ON THE ORIGINAL", false, { { kSag, "SAG", 698 }, { kSpringSend, "SEND", 778 }, { kSpring, "REVERB", 858 }, { kTremSpeed, "SPEED", 938 }, { kTremDepth, "INTENSITY", 1018 } } } },
          1105, 0xffb01f, { 996, 312, 190, false }, { 56, 256, 1088, 314 }, 1.0f, { "tube-power", 4, "6L6", 1.0f, "" }, 38, 62 },
        { "amp-brit", "British head, open and singing when turned up", { "Crunch", "British", "Head" }, 7, 257, true, KnobLook::Cap, 0.84f, 29,
          { { kBright, "BRIGHT", 114, false } },
          { { "PREAMP", true, { { kGain, "VOLUME", 194 }, { kTreble, "TREBLE", 273 }, { kMiddle, "MIDDLE", 352 }, { kBass, "BASS", 431 }, { kPresence, "PRESENCE", 510 } } },
            { "NOT ON THE ORIGINAL", false, { { kMaster, "MASTER", 608 }, { kSag, "SAG", 687 }, { kSpringSend, "SEND", 766 }, { kSpring, "REVERB", 845 }, { kTremSpeed, "SPEED", 924 }, { kTremDepth, "INTENSITY", 1003 } } } },
          1086, 0xff3b1f, { 600, 82, 218, true }, { 62, 428, 1076, 142 }, 1.0f, { "tube-kt66", 2, "KT66", 1.0f, "GZ34" }, 38, 52 },
        { "amp-steel", "Boutique head, big and very clean", { "Clean", "Boutique", "Head" }, 2, 133, true, KnobLook::Aluminium, 0.72f, 27,
          { { kBright, "BRIGHT", 98, true } },
          { { "PREAMP", true, { { kGain, "VOLUME", 168 }, { kTreble, "TREBLE", 238 }, { kMiddle, "MIDDLE", 308 }, { kBass, "BASS", 378 } } },
            { "FILTER", true, { { kHighFilter, "HIGH", 456 }, { kLowFilter, "LOW", 526 } } },
            { "REVERB", true, { { kSpringSend, "SEND", 604 }, { kSpring, "RETURN", 674 } } },
            { "POWER", true, { { kMaster, "MASTER", 752 } } },
            { "NOT ON THE ORIGINAL", false, { { kPresence, "PRESENCE", 832 }, { kSag, "SAG", 902 }, { kTremSpeed, "SPEED", 972 }, { kTremDepth, "INTENSITY", 1042 } } } },
          1112, 0x3fa2ff, { 600, 434, 210, false }, { 56, 268, 1088, 220 }, 0.55f, { "tube-power", 4, "6L6", 1.0f, "" }, 35, 70 },
        { "amp-carbon", "Modern head, 100 W, one channel", { "Clean", "Crunch", "Boutique", "Head" }, 6, 133, false, KnobLook::PointerCream, 0.74f, 31,
          { { kBright, "BRIGHT", 100, true }, { kMidSwitch, "MID", 156, true }, { kDeepSwitch, "DEEP", 210, true } },
          { { "PREAMP", true, { { kGain, "GAIN", 280 }, { kTreble, "TREBLE", 356 }, { kMiddle, "MIDDLE", 432 }, { kBass, "BASS", 508 } } },
            { "REVERB", true, { { kSpringSend, "SEND", 594 }, { kSpring, "RETURN", 670 } } },
            { "POWER AMP", true, { { kPresence, "CONTOUR", 756 }, { kMaster, "MASTER", 832 } } },
            { "NOT ON THE ORIGINAL", false, { { kSag, "SAG", 910 }, { kTremSpeed, "SPEED", 980 }, { kTremDepth, "INTENSITY", 1050 } } } },
          1110, 0xffb01f, { 600, 426, 210, false }, { 66, 280, 1068, 196 }, 0.8f, { "tube-power", 4, "6L6", 1.0f, "" }, 29, 48 },
        { "amp-texas", "Combo with one 15-inch speaker, big lows", { "Clean", "Crunch", "American", "Combo" }, 8, 133, false, KnobLook::Skirt, 1.0f, 29,
          { { kBright, "BRIGHT", 102, true } },
          { { "PREAMP", true, { { kGain, "VOLUME", 180 }, { kTreble, "TREBLE", 262 }, { kBass, "BASS", 344 } } },
            { "SPRINGS", true, { { kSpring, "REVERB", 434 } } },
            { "VIBRATO", true, { { kTremSpeed, "SPEED", 524 }, { kTremDepth, "INTENSITY", 606 } } },
            { "NOT ON THE ORIGINAL", false, { { kMiddle, "MIDDLE", 702 }, { kMaster, "MASTER", 780 }, { kPresence, "PRESENCE", 858 }, { kSag, "SAG", 936 }, { kSpringSend, "SEND", 1014 } } } },
          1105, 0xff3b1f, { 214, 306, 232, false }, { 56, 258, 1088, 312 }, 0.40f, { "tube-power", 2, "6L6", 1.0f, "GZ34" }, 38, 66 },
        { "amp-stack", "British 100 W head, two channels in one", { "Crunch", "Lead", "British", "Head" }, 7, 257, true, KnobLook::Cap, 0.80f, 28,
          { { kBright, "BRIGHT", 114, false } },
          { { "PREAMP", true, { { kGain, "VOLUME I", 190 }, { kGain2, "VOLUME II", 265 }, { kTreble, "TREBLE", 340 }, { kMiddle, "MIDDLE", 415 }, { kBass, "BASS", 490 }, { kPresence, "PRESENCE", 565 } } },
            { "NOT ON THE ORIGINAL", false, { { kMaster, "MASTER", 652 }, { kSag, "SAG", 725 }, { kSpringSend, "SEND", 798 }, { kSpring, "REVERB", 871 }, { kTremSpeed, "SPEED", 944 }, { kTremDepth, "INTENSITY", 1017 } } } },
          1092, 0xff3b1f, { 600, 84, 250, false }, { 58, 428, 1084, 142 }, 0.7f, { "tube-el34", 4, "EL34", 1.0f, "" }, 36, 95 },
    };
    return kAmps;
}
inline const std::vector<const char*>& ampTags()   // the filters of the gallery
{
    static const std::vector<const char*> kTags { "Clean", "Crunch", "Lead", "American", "British", "Boutique", "Combo", "Head" };
    return kTags;
}

// ---------------------------------------------------------------- cabinets
struct CabinetDevice {
    int value;                              // of the parameter
    const char* picture;                    // 500 x 450, "<picture>-speakers" without the cloth; nullptr: none
    const char* shortName;                  // in the signal chain, always with the kind of its back
    const char* text;
    std::vector<Box> speakers;              // middle and radius (w), the microphones stand in front of the first one
};
inline const std::vector<CabinetDevice>& cabinets()   // in the order in which they are shown
{
    static const std::vector<CabinetDevice> kCabinets {
        { 1, "cab-112-open", "1x12 Open", "Black combo, American speaker", { { 250, 225, 107.5f } } },
        { 2, "cab-212-open", "2x12 Open", "Black combo, two speakers", { { 140, 225, 86 }, { 360, 225, 86 } } },
        { 6, "cab-212-oval", "2x12 Oval", "Closed back with an oval opening", { { 140, 225, 86 }, { 360, 225, 86 } } },
        { 8, "cab-115-open", "1x15 Open", "Black combo, one big speaker", { { 250, 225, 134.2f } } },
        { 3, "cab-410-tweed", "4x10 Open", "Tweed combo, open back, 10-inch speakers", { { 157, 134, 68.8f }, { 343, 134, 68.8f }, { 157, 320, 68.8f }, { 343, 320, 68.8f } } },
        { 4, "cab-112-closed", "1x12 Closed", "Closed boutique cabinet", { { 250, 225, 105 } } },
        { 7, "cab-412-closed", "4x12 Closed", "British stack, 25 W speakers", { { 152, 129, 72 }, { 348, 129, 72 }, { 152, 321, 72 }, { 348, 321, 72 } } },
        { kCabUserIr, "cab-user-ir", "User IR", "Your own impulse response", {} },
        { 0, nullptr, "Off", "For a separate IR loader", {} },
    };
    return kCabinets;
}

// ---------------------------------------------------------------- pedals
struct PedalDevice {
    const char* picture;                    // (w + 50) x 290, 25 and 20 around the pedal itself
    const char* chainName;
    float w;                                // all are 250 high
    void (*controls)(Ui&, float w);         // from its upper left corner
};
const std::vector<PedalDevice>& pedals();   // in the order of Pedal (PedalOrder.hpp), PagePedals.cpp

// ---------------------------------------------------------------- rack
struct RackUnit {
    const char* picture;                    // 1140 x (h + 6), 8 and 3 around the unit
    const char* name;
    const char* chainName;
    int onParam;
    float y, h;
    uint32_t ink;
    void (*controls)(Ui&);
};
const std::vector<RackUnit>& rack();        // in the order of the signal, PageStudio.cpp

} // namespace bf::ui
