// Bluesglow – page GUITAR: everything between the instrument and the first pedal
#include "Controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bf::ui {

namespace {
Colour moodColour(Session::Mood m)
{
    switch (m) {
    case Session::Mood::Good: return theme::kGood;
    case Session::Mood::Warn: return theme::kWarn;
    case Session::Mood::Bad: return theme::kBad;
    default: return theme::kSoft;
    }
}
constexpr float kBar = 494.0f;

// next to the two knobs: how to set them, or what AUTO is doing; below it what the input is like now
void drawLevelGuide(Ui& ui, float x, bool set)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Colour ink = rgb(0xe7e9ee), soft = rgb(0xb6bece);
    const float w = 554.0f - x;
    const Session::Hint hint = s.inputHint();
    const auto line = [&](float y, const char* text, Colour c) { g.text(x + 16, y, text, prose(14.5f, c)); };
    const auto number = [&](float y, const char* n) { g.text(x, y, n, style(14.5f, theme::kGoldText, Align::Left)); };
    Button b;
    b.textSize = 15;
    if (s.autoState() != Session::Auto::Off) {
        const bool heard = s.autoState() == Session::Auto::Listening;
        groupTitle(ui, x, 42, "AUTO");
        g.text(x, 72, heard ? "Go on, as hard as you ever do" : "Now play as hard as you ever do", style(17, theme::kAmber, Align::Left));
        g.text(x, 96, "Chords and single notes, volume of the", prose(14.5f, soft));
        g.text(x, 113, "guitar all the way up, about five seconds", prose(14.5f, soft));
        g.box(x, 134, w, 8, 4, rgb(0x070a10));
        g.box(x, 134, w * s.autoProgress(), 8, 4, theme::kGold);
        b.lit = true;
        button(ui, "input.auto", x, 154, 74, 30, "STOP", [&s] { s.autoInput(); }, b);
        g.text(x + 86, 169, heard ? "listening ..." : "waiting for the first note ...", prose(14.5f, soft));
        return;
    }
    groupTitle(ui, x, 42, set ? "YOUR INTERFACE IS SET" : "SET YOUR INTERFACE");
    if (set) {
        g.text(x, 68, "The amps get the real voltage of your", prose(14.5f, soft));
        g.text(x, 85, "guitar. For that, keep the gain of the", prose(14.5f, soft));
        g.text(x, 102, "interface all the way down, INPUT at 0.", prose(14.5f, soft));
        char v[48];
        if (s.guitarVolts() > 0.0) std::snprintf(v, sizeof v, "Guitar: %.2f V peak", s.guitarVolts());
        else std::snprintf(v, sizeof v, "Guitar: \xE2\x80\x93");
        g.text(x, 134, v, prose(15.5f, ink));
        const Style st = style(16, moodColour(hint.mood), Align::Left);
        if (g.width(hint.text, st) <= w) g.text(x, 160, hint.text, st);
        else g.paragraph(x, 160, w, 19, hint.text, st);
        return;
    }
    number(66, "1");
    line(66, "Look up in its data sheet: maximum", soft);
    line(82, "input level, instrument input (Hi-Z),", soft);
    line(98, "gain at minimum, in dBu. Example: 12 dBu", soft);
    number(118, "2");
    line(118, "Set INTERFACE to this value", soft);
    number(138, "3");
    line(138, "Its gain all the way down, INPUT at 0", soft);
    button(ui, "input.auto", x, 154, 74, 30, "AUTO", [&s] { s.autoInput(); }, b);
    const Session::Hint& note = s.autoNote();
    if (note.text.empty()) {
        g.text(x + 86, 161, "Value not found? Click", prose(14.5f, soft));
        g.text(x + 86, 178, "and play, it sets INPUT", prose(14.5f, soft));
    } else {
        const Style st = style(14.0f, moodColour(note.mood), Align::Left);
        const bool line = g.width(note.text, st) <= w - 80;
        g.paragraph(x + 86, line ? 169.0f : 160.0f, w - 80, 17, note.text, st);
        if (!line) return;   // what went wrong is the hint now
    }
    g.text(x, 200, hint.text, style(15, moodColour(hint.mood), Align::Left));
}
} // namespace

void drawGuitarPage(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Colour ink = rgb(0xe7e9ee), soft = rgb(0xb6bece);
    g.picture("room-bench", 0, 0, 1200, 570);
    Knob k;
    k.ink = ink;
    k.value = true;

    // ---- level
    groupTitle(ui, 60, 42, "INPUT");
    knob(ui, kInput, 118, 104, k);
    const bool set = s.value(kInterface) >= static_cast<float>(kInterfaceOff);
    if (ui.pointAtInterface && !set) {
        g.light(242, 110, 92, 92, rgb(0xffb52a, 0.35f));
        g.frame(180, 47, 124, 149, 8, theme::kGold, 2);
    }
    knob(ui, kInterface, 242, 104, k);
    drawLevelGuide(ui, 322, set);
    const Session::Hint hint = s.inputHint();
    const float level = std::clamp((s.value(kMeterIn) + 40.0f) / 40.0f, 0.0f, 1.0f);
    g.box(60, 214, kBar, 16, 3, rgb(0x070a10));
    const auto part = [&](float from, float to, uint32_t colour) {
        const float end = std::min(to, level);
        if (end > from) g.box(60 + kBar * from, 215, kBar * (end - from), 14, 0, rgb(colour));
    };
    if (set) {   // the voltage counts, not how far the interface is turned up
        part(0.0f, 0.97f, 0x4b8fa8);
        part(0.97f, 1.0f, 0xd8402c);
        g.text(60, 246, "\xE2\x88\x92" "40 dB", style(13, soft, Align::Left));
        g.text(60 + kBar, 246, "0 dB", style(13, soft, Align::Right));
    } else {
        part(0.0f, 0.5f, 0x2f7f8f);
        part(0.5f, 0.8f, 0x3fae62);
        part(0.8f, 0.97f, 0xe0a43f);
        part(0.97f, 1.0f, 0xd8402c);
        for (float n : { 0.5f, 0.8f }) g.line(60 + kBar * n, 210, 60 + kBar * n, 234, rgb(0xffffff, 0.35f));
        g.text(60 + kBar * 0.25f, 246, "TOO QUIET", style(13, soft));
        g.text(60 + kBar * 0.65f, 246, "GOOD", style(13, theme::kGood));
        g.text(60 + kBar * 0.90f, 246, "TOO LOUD", style(13, soft));
    }
    const float loudest = std::clamp((s.loudest() + 40.0f) / 40.0f, 0.0f, 1.0f);   // what the hint above goes by
    if (loudest > 0.0f) g.box(60 + (kBar - 3) * loudest, 215, 3, 14, 0, moodColour(hint.mood));
    g.frame(60, 214, kBar, 16, 3, rgb(0x000000));

    // ---- gate
    groupTitle(ui, 646, 42, "NOISE GATE");
    if (s.gateOn()) {
        const bool open = s.value(kMeterGate) > 0.5f;
        g.lamp(1130, 42, open, Painter::Lamp::Green);
        g.text(1112, 42, open ? "OPEN" : "CLOSED", style(14, open ? theme::kGood : soft, Align::Right));
    }
    k.label = "THRESHOLD";
    knob(ui, kGate, 720, 112, k);
    k.label = nullptr;
    g.push();
    if (!s.gateOn()) g.opacity(0.45f);
    knob(ui, kGateRelease, 860, 112, k);
    g.pop();
    Button learn;
    learn.lit = s.learning();
    learn.textSize = 15;
    button(ui, "gate.learn", 958, 76, 170, 40, s.learning() ? "MUTE THE STRINGS" : "LEARN", [&s] { s.learn(); }, learn);
    if (s.learning()) {
        g.box(958, 130, 170, 8, 4, rgb(0x070a10));
        g.box(958, 130, 170 * s.learnProgress(), 8, 4, theme::kGold);
        g.text(1043, 158, "listening ...", prose(14.5f, soft, Align::Centre));
    } else if (!s.gateNote().empty()) {
        g.text(1043, 138, s.gateNote(), style(15, theme::kAmber));
    } else {
        g.text(1043, 136, "measures the noise and sets", prose(14.5f, soft, Align::Centre));
        g.text(1043, 154, "the threshold just above it", prose(14.5f, soft, Align::Centre));
    }
    // noise and playing against the threshold
    const auto place = [](float db) { return std::clamp((db + 100.0f) / 90.0f, 0.0f, 1.0f); };
    g.box(646, 214, kBar, 16, 3, rgb(0x070a10));
    g.box(647, 215, (kBar - 2) * place(s.value(kMeterNoise)), 14, 0, rgb(0x33576a));
    const bool clean = s.gateOn() && s.noise() < s.value(kGate) - 6.0f;   // below the point where the gate closes
    g.box(647, 215, (kBar - 2) * place(s.noise()), 14, 0, clean ? rgb(0x3fae62) : rgb(0x6fa9c0));
    g.frame(646, 214, kBar, 16, 3, rgb(0x000000));
    char b[48];
    if (s.noise() < -110.0f) std::snprintf(b, sizeof b, "NOISE  \xE2\x80\x93");
    else std::snprintf(b, sizeof b, "NOISE  \xE2\x88\x92%.0f dB", static_cast<double>(std::fabs(s.noise())));
    g.text(646, 246, b, style(13, clean ? theme::kGood : soft, Align::Left));
    g.text(646 + kBar, 246, "PLAYING", style(13, soft, Align::Right));
    if (s.gateOn()) {
        const float x = 646 + kBar * place(s.value(kGate));
        g.box(x - 1.5f, 208, 3, 28, 1, theme::kAmber);
        g.text(std::clamp(x, 790.0f, 1040.0f), 246, "THRESHOLD", style(13, theme::kAmber));
    }

    // ---- guitar and cable
    Style title { 19, rgb(0xfff3d8), Align::Left, Weight::SemiBold, 0.06f, true };
    g.text(56, 326, "GUITAR & CABLE", title);
    onOff(ui, kGuitarOn, 650, 315);
    const bool guitar = s.on(kGuitarOn);
    g.push();
    if (!guitar) g.opacity(0.55f);
    static const struct { const char* picture; const char* name; } kPickups[] = { { "pickup-single-coil", "SINGLE COIL" }, { "pickup-humbucker", "HUMBUCKER" } };
    for (int i = 0; i < 2; ++i) {
        const float x = 50.0f + 244.0f * static_cast<float>(i);
        const std::string name = "guitar_pickup=" + std::to_string(i);
        const bool on = s.choice(kGuitarPickup) == i;
        if (on) g.box(x, 352, 228, 152, 8, rgb(0x04102a, 0.4f));
        g.picture(kPickups[i].picture, x + 8, 366, 212, 87.7f, 1.0f, on ? 1.0f : 0.62f);
        Style st = style(15.5f, rgb(0xffffff, on ? 1.0f : 0.78f));
        st.shadow = true;
        g.text(x + 114, 479, kPickups[i].name, st);
        if (on || ui.hot(name)) g.frame(x, 352, 228, 152, 8, on ? theme::kAmber : rgb(0xffffff, 0.35f), on ? 2.0f : 1.0f);
        ui.zone(name, x, 352, 228, 152).click = [&s, i] { s.set(kGuitarPickup, static_cast<float>(i)); };
    }
    k.size = 0.92f;
    k.ink = rgb(0xffffff);
    k.valueInk = rgb(0xffe3ab);
    knob(ui, kGuitarCable, 582, 412, k);
    knob(ui, kGuitarVolume, 676, 412, k);
    g.pop();
    Style text = prose(15, rgb(0xe4edff));
    text.shadow = true;
    g.text(56, 530, "How pickup and cable load the amp or the first pedal: highs, roundness, volume pot", text);

    // ---- transpose
    groupTitle(ui, 786, 326, "TRANSPOSE");
    onOff(ui, kPitchOn, 1096, 315);
    g.push();
    if (!s.on(kPitchOn)) g.opacity(0.55f);
    k.size = 1.12f;
    k.ink = ink;
    k.value = false;
    knob(ui, kPitchShift, 870, 414, k);
    knob(ui, kPitchMix, 1056, 414, k);
    display(ui, 914, 502, 98, 34, s.text(kPitchShift), 20);
    g.pop();
}

} // namespace bf::ui
