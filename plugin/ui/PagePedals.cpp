// Bluesglow – page PEDALS: the pedalboard, each pedal with its own controls
#include "Controls.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace bf::ui {

namespace {

using Lamp = Painter::Lamp;

void name(Ui& ui, float x, float y, const char* text, Colour c, float size = 19.0f, Align align = Align::Centre)
{
    ui.g.text(x, y, text, { size, c, align, Weight::Bold, 0.09f, false });
}
Knob small(KnobLook look, float size, Colour ink, const char* label = nullptr, float labelSize = 14.0f)
{
    Knob k;
    k.look = look;
    k.size = size;
    k.ink = ink;
    k.label = label;
    k.labelSize = labelSize;
    k.numbers = false;
    return k;
}

void wah(Ui& ui, float)
{
    Painter& g = ui.g;
    const Colour ink = rgb(0xeceef2);
    // the rocker: heel down = 0, toe down = 10
    const float y = 224.0f - 200.0f * ui.s.position(kWahPedal);
    // a brass bar across the rubber marks the position
    g.light(81, y + 2, 80, 12, rgb(0xffb52a, 0.30f));
    g.box(14, y + 3, 134, 6, 3, rgb(0x000000, 0.45f));
    g.gradient(14, y - 1, 134, 6, 3, rgb(0xffe3a0), rgb(0x9a6a1e));
    g.box(17, y, 128, 1.2f, 0.6f, rgb(0xfff6dc, 0.8f));
    g.text(81, 27, "TOE", style(13, rgb(0xc9ced8)));
    Zone& z = ui.zone("wah_pedal", 11, 12, 140, 226);
    z.param = kWahPedal;
    z.range = 200;
    knob(ui, kWahSens, 184, 54, small(KnobLook::PedalWhite, 0.62f, ink, nullptr, 13.5f));
    knob(ui, kWahReso, 240, 54, small(KnobLook::PedalWhite, 0.62f, ink, nullptr, 13.5f));
    choices(ui, kWahMode, 158, 112, 106, 24, { { "MAN", 0 }, { "AUTO", 1 } });
    name(ui, 212, 157, "BLUES WAH", ink, 17);
    lampFor(ui, kWahOn, 212, 180);
    footswitch(ui, kWahOn, 212, 216, 0.66f);
}

void comp(Ui& ui, float w)
{
    Painter& g = ui.g;
    const Colour ink = rgb(0x15181d);
    float x = 42;
    for (int p : { kCompSustain, kCompLevel, kCompBlend }) { knob(ui, p, x, 44, small(KnobLook::Pedal, 0.74f, rgb(0xf2f6ff))); x += 73; }
    // gain reduction, from the right as on a studio compressor
    g.text(30, 123, "GR", style(14, ink, Align::Left));
    g.box(54, 117, 146, 12, 3, rgb(0x070a10));
    const float n = ui.passive ? 0.0f : std::clamp(ui.s.value(kMeterComp) / 20.0f, 0.0f, 1.0f);
    g.push();
    g.clip(54 + 146 * (1 - n), 117, 146 * n, 12);
    g.gradient(55, 118, 144, 10, 2, rgb(0xe0503a), rgb(0xffb52a), true);
    g.pop();
    name(ui, 0.5f * w, 151, "STUDIO COMP", ink, 18);
    lampFor(ui, kCompOn, 62, 212, Lamp::Blue);
    footswitch(ui, kCompOn, 0.5f * w, 211, 0.78f);
}

void boost(Ui& ui, float w)
{
    const Colour ink = rgb(0x241d10);
    Knob k;
    k.look = KnobLook::PedalWhite;
    k.size = 1.04f;
    k.ink = ink;
    k.middle = false;
    k.labelSize = 15;
    knob(ui, kBoostGain, 0.5f * w, 58, k);
    Lever l;
    l.size = 0.5f;
    l.ink = ink;
    l.up = "FAT";
    lever(ui, kBoostFat, w - 40, 152, l);
    name(ui, 24, 141, "PURE", ink, 19, Align::Left);
    name(ui, 24, 162, "BOOST", ink, 19, Align::Left);
    lampFor(ui, kBoostOn, 44, 212);
    footswitch(ui, kBoostOn, 0.5f * w, 211, 0.78f);
}

void fuzz(Ui& ui, float w)
{
    const Colour ink = rgb(0xf4ece2);
    knob(ui, kFuzzFuzz, 72, 74, small(KnobLook::PedalCream, 0.74f, ink));
    knob(ui, kFuzzVolume, 168, 74, small(KnobLook::PedalCream, 0.74f, ink));
    knob(ui, kFuzzBias, 120, 48, small(KnobLook::PedalCream, 0.56f, ink, nullptr, 13.5f));
    footswitch(ui, kFuzzOn, 120, 158, 0.78f);
    lampFor(ui, kFuzzOn, 74, 158, Lamp::Yellow);
    name(ui, 0.5f * w, 226, "ROUND FUZZ", rgb(0xfff3ea), 20);
}

void screamer(Ui& ui, float w)
{
    const Colour ink = rgb(0xf3fbee);
    float x = 42;
    for (int p : { kTsDrive, kTsTone, kTsLevel }) { knob(ui, p, x, 44, small(KnobLook::Pedal, 0.74f, ink)); x += 73; }
    name(ui, 0.5f * w, 133, "GREEN SCREAMER", ink, 18);
    lampFor(ui, kTsOn, 62, 212);
    footswitch(ui, kTsOn, 0.5f * w, 211, 0.78f);
}

void golden(Ui& ui, float w)
{
    const Colour ink = rgb(0x2a1a08);
    float x = 48;
    for (int p : { kHorseGain, kHorseTreble, kHorseOutput }) { knob(ui, p, x, 48, small(KnobLook::Pedal, 0.84f, ink, nullptr, 14.5f)); x += 82; }
    name(ui, 0.5f * w, 135, "GOLDEN BLEND", ink, 20);
    lampFor(ui, kHorseOn, 118, 197);
    footswitch(ui, kHorseOn, 186, 197, 0.84f);
}

void vibe(Ui& ui, float w)
{
    const Colour ink = rgb(0xf6ecff);
    knob(ui, kVibeSpeed, 62, 50, small(KnobLook::Pedal, 0.88f, ink, nullptr, 14.5f));
    knob(ui, kVibeIntensity, 158, 50, small(KnobLook::Pedal, 0.88f, ink, nullptr, 14.5f));
    name(ui, 0.5f * w, 131, "LIQUID VIBE", ink, 20);
    choices(ui, kVibeMode, 0.5f * w - 76, 148, 152, 24, { { "CHORUS", 0 }, { "VIBRATO", 1 } });
    // the lamp inside the pedal swells and fades at this speed (UniVibe::set), and so does this one
    const double hz = 0.6 * std::pow(14.0, 0.1 * static_cast<double>(ui.s.value(kVibeSpeed)));
    lampFor(ui, kVibeOn, 58, 212, Lamp::Yellow, 0.7f + 0.3f * static_cast<float>(std::sin(6.283185307 * std::fmod(hz * ui.g.now(), 1.0))));
    if (ui.s.on(kVibeOn) && !ui.passive) ui.repaint();
    footswitch(ui, kVibeOn, 0.5f * w, 211, 0.78f);
}

void echo(Ui& ui, float w)
{
    float x = 44;
    for (int p : { kEchoTime, kEchoRepeats, kEchoMix }) { knob(ui, p, x, 44, small(KnobLook::PedalCream, 0.74f, rgb(0xeefcfa))); x += 76; }
    name(ui, 26, 138, "BUCKET ECHO", rgb(0xdff7f3), 17, Align::Left);
    ui.g.text(w - 26, 138, ui.s.text(kEchoTime), style(18, rgb(0xff8a5a), Align::Right));
    lampFor(ui, kEchoOn, 66, 212);
    footswitch(ui, kEchoOn, 0.5f * w, 211, 0.78f);
}

void treble(Ui& ui, float w)
{
    const Colour ink = rgb(0x231a12);
    Knob k = small(KnobLook::Pedal, 0.94f, ink, nullptr, 15);
    knob(ui, kTrebleBoost, 0.5f * w, 52, k);
    choices(ui, kTrebleRange, 25, 117, 150, 24, { { "TREBLE", 0 }, { "MID", 1 }, { "FULL", 2 } });
    name(ui, 0.5f * w, 172, "LONDON TREBLE", rgb(0xfff4e6), 18);
    lampFor(ui, kTrebleOn, 44, 212);
    footswitch(ui, kTrebleOn, 0.5f * w, 212, 0.78f);
}

void radio(Ui& ui, float w)
{
    Painter& g = ui.g;
    const Colour ink = rgb(0x15181d);
    float x = 47;
    for (int p : { kRadioInput, kRadioLimit, kRadioOutput }) { knob(ui, p, x, 46, small(KnobLook::Pedal, 0.76f, ink, nullptr, 14.5f)); x += 73; }
    // a lit dial. Its pointer shows how much the limiter takes back
    const bool on = ui.s.on(kRadioOn);
    const float x0 = 30, x1 = 210, y0 = 114, y1 = 136;
    if (on) {
        g.push();
        g.clip(x0, y0, x1 - x0, y1 - y0);
        g.gradient(x0, y0, x1 - x0, y1 - y0, 3, rgb(0xffb648, 0.95f), rgb(0xd9761c, 0.95f));
        g.light(0.5f * (x0 + x1), 0.5f * (y0 + y1), 110, 22, rgb(0xffe9b0, 0.65f));
        g.pop();
    }
    const Colour scale = on ? rgb(0x3a1c05) : rgb(0x8f7a5c);
    for (int i = 0; i <= 20; ++i) {
        const float at = x0 + 10 + 8.0f * static_cast<float>(i);
        g.line(at, y0 + 3, at, y0 + (i % 5 ? 7.5f : 11.0f), scale, i % 5 ? 1.0f : 1.5f);
    }
    const float limited = ui.passive || !on ? 0.0f : std::clamp(ui.s.value(kMeterRadio) / 20.0f, 0.0f, 1.0f);
    const float at = x0 + 10 + 160.0f * limited;
    if (on) g.light(at, 0.5f * (y0 + y1), 9, 14, rgb(0xff3a1c, 0.5f));
    g.box(at - 1.2f, y0 + 1, 2.4f, y1 - y0 - 2, 1, on ? rgb(0xc4160c) : rgb(0x6e2a20));
    name(ui, 0.5f * w, 155, "RADIO BOOST", ink, 18);
    lampFor(ui, kRadioOn, 42, 155, Lamp::Yellow);
    footswitch(ui, kRadioOn, 0.5f * w, 211, 0.78f);
}

void breaker(Ui& ui, float w)
{
    float x = 42;
    for (int p : { kBreakerGain, kBreakerTone, kBreakerVolume }) { knob(ui, p, x, 44, small(KnobLook::PedalCream, 0.74f, rgb(0xfbeee2))); x += 73; }
    name(ui, 0.5f * w, 137.5f, "VELVET BREAKER", rgb(0x2a1206), 18);
    lampFor(ui, kBreakerOn, 62, 212);
    footswitch(ui, kBreakerOn, 0.5f * w, 211, 0.78f);
}

void octave(Ui& ui, float w)
{
    const Colour ink = rgb(0x17191d);
    knob(ui, kOctaveFuzz, 62, 48, small(KnobLook::Pedal, 0.84f, ink, nullptr, 14.5f));
    knob(ui, kOctaveVolume, 158, 48, small(KnobLook::Pedal, 0.84f, ink, nullptr, 14.5f));
    name(ui, 0.5f * w, 124, "OCTAVE FUZZ", rgb(0xf0ece4), 17);
    choices(ui, kOctaveSwitch, 0.5f * w - 74, 138, 148, 24, { { "FUZZ", 0 }, { "OCTAVE", 1 } });
    lampFor(ui, kOctaveOn, 34, 195, Lamp::Yellow);
    footswitch(ui, kOctaveOn, 150, 205, 0.78f);
}

void cable(Ui& ui, const std::vector<float>& points, float width)
{
    std::vector<float> below = points, light = points;
    for (size_t i = 0; i < points.size(); ++i) {
        below[i] += i % 2 ? 6.0f : 3.0f;
        light[i] -= i % 2 ? 0.20f * width : 0.10f * width;
    }
    ui.g.curve(below, rgb(0x000000, 0.22f), width + 5.0f);
    ui.g.curve(below, rgb(0x000000, 0.30f), width);
    ui.g.curve(points, rgb(0x0a0b0d), width);
    ui.g.curve(light, rgb(0x24262c), 0.55f * width);
    ui.g.curve(light, rgb(0x6a707c, 0.55f), 0.16f * width);
}

} // namespace

const std::vector<PedalDevice>& pedals()
{
    static const std::vector<PedalDevice> kPedals {
        { "pedal-wah", "WAH", 275, wah },
        { "pedal-comp", "COMP", 230, comp },
        { "pedal-fuzz", "FUZZ", 240, fuzz },
        { "pedal-ts", "DRIVE", 230, screamer },
        { "pedal-golden", "GOLDEN", 260, golden },
        { "pedal-boost", "BOOST", 200, boost },
        { "pedal-vibe", "VIBE", 220, vibe },
        { "pedal-echo", "ECHO", 240, echo },
        { "pedal-treble", "TREBLE", 200, treble },
        { "pedal-radio", "RADIO", 240, radio },
        { "pedal-breaker", "BREAKER", 230, breaker },
        { "pedal-octave", "OCTAVE", 220, octave },
    };
    return kPedals;
}

namespace {

const PedalDevice& device(int pedal) { return pedals()[static_cast<size_t>(pedal)]; }

// Two rows, the signal goes through the upper one first; up to four pedals stand in one
size_t upperRow(size_t n) { return n <= 4 ? n : (n + 1) / 2; }
std::array<Box, kNumPedals> boardPlaces(const PedalOrder& o)
{
    std::array<Box, kNumPedals> at;
    const size_t upper = upperRow(o.size());
    for (int row = 0; row < 2; ++row) {
        const size_t from = row ? upper : 0, to = row ? o.size() : upper;
        float sum = 0;
        for (size_t i = from; i < to; ++i) sum += device(o[i]).w;
        const float n = static_cast<float>(to - from);
        const float gap = std::clamp((1100.0f - sum) / (n + 1.0f), 31.0f, 90.0f);   // room for the plugs
        float x = 0.5f * (kWidth - sum - (n - 1.0f) * gap);
        const float y = upper == o.size() ? 151.0f : row ? 291.0f : 20.0f;
        for (size_t i = from; i < to; ++i) { at[i] = { x, y, device(o[i]).w, kPedalH }; x += device(o[i]).w + gap; }
    }
    return at;
}

void body(Ui& ui, int pedal)   // from its upper left corner
{
    const PedalDevice& d = device(pedal);
    ui.g.picture(d.picture, -25, -20, d.w + 50, 290, 1.0f, ui.s.on(kPedalPlaces[pedal].onParam) ? 1.0f : 0.78f);
    d.controls(ui, d.w);
}

// the pin of a pedal that stays on the board with every preset, and the way to the shelf. One sees them while the mouse
// is there, the pin of those that stay always
void corners(Ui& ui, int pedal, float w)
{
    Painter& g = ui.g;
    constexpr float kRound = 11.0f, kIn = 5.0f;
    const bool here = ui.over(-kRound, -kRound, w + 2 * kRound, kPedalH + kRound), stays = ui.s.stays(pedal);
    const std::string symbol = kParamInfo[kPedalPlaces[pedal].onParam].symbol;
    const auto disc = [&](const std::string& name, float x, bool lit) -> Zone& {
        g.shadow(x - kRound, kIn - kRound + 2, 2 * kRound, 2 * kRound, kRound, 6, rgb(0x000000, 0.7f));
        g.circle(x, kIn, kRound, lit ? theme::kGold : rgb(0x10151f, 0.96f));
        g.ring(x, kIn, kRound - 0.5f, ui.hot(name) ? theme::kAmber : lit ? rgb(0x6b4d1c) : theme::kLine, 1.2f);
        Zone& z = ui.zone(name, x - kRound, kIn - kRound, 2 * kRound, 2 * kRound);
        z.round = true;
        return z;
    };
    if (here || stays) {
        Zone& z = disc("pin." + symbol, kIn, stays);
        z.click = [&ui, pedal] { ui.s.setStays(pedal, !ui.s.stays(pedal)); };
        z.tip = stays ? "Stays on the board with every preset.   Click: only where a preset uses it" : "Click: stays on the board with every preset";
        g.icon(Icon::Pin, kIn, kIn, 14, stays ? theme::kOnGold : theme::kInk, 1.5f);
    }
    if (here) {
        Zone& z = disc("away." + symbol, w - kIn, false);
        z.click = [&ui, pedal] { ui.s.placePedal(pedal, -1); };
        z.tip = "Put away, onto the shelf";
        g.icon(Icon::Close, w - kIn, kIn, 11, theme::kInk, 1.8f);
    }
}

} // namespace

void drawPedalThumb(Ui& ui, int pedal, float x, float y, float h)
{
    Painter& g = ui.g;
    ui.passive = ui.thumb = true;
    g.lettering(false);
    g.push();
    g.move(x, y);
    g.zoom(h / kPedalH);
    body(ui, pedal);
    g.pop();
    g.lettering(true);
    ui.passive = ui.thumb = false;
}

void drawPedalPage(Ui& ui)
{
    Painter& g = ui.g;
    g.picture("room-pedalboard", 0, 0, 1200, 570);
    const PedalOrder order = ui.board();
    const size_t n = order.size(), upper = upperRow(n);
    std::array<Box, kNumPedals> at = boardPlaces(order);
    int carried = -1;   // place of the one that the mouse has
    for (size_t i = 0; i < n; ++i) {
        if (ui.carries(order[i], boardPlaces)) { carried = static_cast<int>(i); continue; }
        Ui::Glide& way = ui.onBoard[order[i]];
        ui.glide(way, at[i].x, at[i].y);
        at[i].x = way.x;
        at[i].y = way.y;
    }
    // the sockets sit where tools/graphics/pedals.py has them: out at the right, in a little lower at the left
    const float kOut = 70, kIn = 128;
    const auto outX = [&](size_t i) { return at[i].x + at[i].w + 16.0f; };    // middle of the flat plugs
    const auto inX = [&](size_t i) { return at[i].x - 16.0f; };
    const auto outY = [&](size_t i) { return at[i].y + kOut; };
    const auto inY = [&](size_t i) { return at[i].y + kIn; };
    if (n == 0) {   // straight from the guitar into the amp
        cable(ui, { -20, 296, 200, 270, 420, 330, 640, 300, 860, 270, 1010, 262, 1220, 286 }, 7.5f);
        const Style st = prose(17, theme::kSoft);
        const char* const text = "The board is empty. Drag pedals here from the shelf below.";
        const float w = g.width(text, st) + 44;
        g.box(0.5f * (kWidth - w), 196, w, 40, 8, rgb(0x0b0f17, 0.85f));
        g.text(0.5f * kWidth, 216, text, prose(17, theme::kSoft, Align::Centre));
        return;
    }
    const size_t last = n - 1;
    for (size_t i = 1; i < n; ++i) {
        const float x0 = outX(i - 1), y0 = outY(i - 1) + 18, x1 = inX(i), y1 = inY(i) - 18;
        if (i != upper) cable(ui, { x0, y0, x0, y0 + 14, x1, y1 - 14, x1, y1 }, 6);
        else cable(ui, { x0, y0, x0, y0 + 70, x0 + 14, 278, x0 - 70, 279, 900, 283, 300, 276, x1 + 70, 279, x1 - 14, 280, x1, y1 - 60, x1, y1 }, 7);
    }
    cable(ui, { -20, inY(0) + 6, -5, inY(0) + 3, at[0].x - 90, inY(0), at[0].x - 70, inY(0) }, 7.5f);
    cable(ui, { at[last].x + at[last].w + 70, outY(last), at[last].x + at[last].w + 90, outY(last), 1205, outY(last) + 3, 1220, outY(last) + 6 }, 7.5f);
    for (size_t i = 0; i < n; ++i) {
        if (i == 0) g.picture("plug-right", at[i].x - 81, inY(i) - 22, 90, 44);
        else g.picture("plug-in", inX(i) - 22, inY(i) - 30, 44, 60);
        if (i == last) g.picture("plug-left", at[i].x + at[i].w - 9, outY(i) - 22, 90, 44);
        else g.picture("plug-out", outX(i) - 22, outY(i) - 30, 44, 60);
    }
    for (size_t i = 0; i < n; ++i) {
        if (static_cast<int>(i) == carried) continue;
        const Box& b = at[i];
        const std::string zone = std::string("pedal.") + kParamInfo[kPedalPlaces[order[i]].onParam].symbol;
        // its controls come on top of this
        ui.pedalZone(zone, b, order[i], boardPlaces, b, true, nullptr).tip = "Drag to move, or to the shelf";
        g.push();
        g.move(b.x, b.y);
        body(ui, order[i]);
        if (ui.hot(zone) && !ui.carried.lifted) g.frame(-3, -3, b.w + 6, b.h + 6, 17, fade(theme::kGold, 0.75f), 1.6f);
        if (!ui.carried.lifted) corners(ui, order[i], b.w);
        g.pop();
    }
    if (carried < 0) return;
    const Box& to = at[static_cast<size_t>(carried)];
    g.box(to.x, to.y, to.w, to.h, 14, rgb(0xd9a85a, 0.12f));
    g.dashedFrame(to.x, to.y, to.w, to.h, 14, theme::kGold);
}

// ---------------------------------------------------------------- the shelf
// Sorted by type, in the order in which one usually needs them. With more pedals than the names have room for, the
// pedals stand closer together, and the tip has the name
void drawShelf(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    static const char* const kTypeNames[kNumPedalTypes] = { "WAH / COMP", "BOOST", "DRIVE", "FUZZ", "MOD / ECHO" };
    constexpr float kBoard = 64.0f, kTitleY = 10.0f, kNameY = 73.5f;   // where they stand, the types above, the names on the edge
    constexpr float kLeft = 24.0f, kTypeGap = 24.0f, kHintW = 330.0f;
    g.push();
    g.move(0, kShelfY - kPageH);
    ui.wall("shelf", 0, 0, kWidth, kShelfBarH);
    g.picture("room-shelf", 0, 0, kWidth, kShelfBarH);
    g.line(0, 0.5f, kWidth, 0.5f, rgb(0x000000, 0.7f));
    const PedalOrder order = ui.board();
    const bool over = ui.carried.lifted && ui.carried.places == boardPlaces && ui.carried.to < 0;
    Style title = style(12.5f, over ? theme::kGoldText : theme::kSoft, Align::Left), st = style(13, rgb(0xf3e4c8));
    title.weight = Weight::Bold;
    title.spacing = 0.06f;
    st.spacing = 0.01f;
    st.shadow = true;

    const auto thumbW = [](int pedal) { return device(pedal).w * kShelfH / kPedalH; };
    float right = 1176;
    const bool usual = s.order() == s.order().usual();
    if (!usual) {
        button(ui, "order.usual", 1048, 16, 128, 36, "USUAL ORDER", [&s] { s.setOrder(s.order().usual()); }, { 14 });
        right = 1030;
    }
    // room for a pedal, and how much all of them need
    const auto lay = [&](bool names, float gap, const std::function<void(int type, float x0, float x1)>& type, const std::function<void(int pedal, float x, float w)>& put) {
        float x = kLeft;
        for (int t = 0; t < kNumPedalTypes; ++t) {
            const float x0 = x;
            for (const int* p = order.shelf(); p != order.shelfEnd(); ++p) {
                if (kPedalPlaces[*p].type != t) continue;
                const float w = names ? std::max(thumbW(*p), g.width(device(*p).chainName, st)) : thumbW(*p);
                if (put) put(*p, x, w);
                x += w + gap;
            }
            if (x == x0) continue;
            const float x1 = std::max(x - gap, x0 + g.width(kTypeNames[t], title));
            if (type) type(t, x0, x1);
            x = x1 + kTypeGap;
        }
        return x - kTypeGap;
    };
    const bool names = lay(true, 12, nullptr, nullptr) <= right - 10;
    const float gap = names ? 12.0f : 7.0f;
    ui.shelfEnd = lay(names, gap, [&](int t, float x0, float x1) {
        g.text(x0, kTitleY, kTypeNames[t], title);
        const float from = x0 + g.width(kTypeNames[t], title) + 6;
        if (x1 - from > 6) g.line(from, kTitleY, x1, kTitleY, rgb(0x4a5468, 0.7f));
    }, [&](int pedal, float x, float w) {
        const float tw = thumbW(pedal), tx = x + 0.5f * (w - tw), y = kBoard - kShelfH;
        const std::string zone = std::string("shelf.") + kParamInfo[kPedalPlaces[pedal].onParam].symbol;
        if (ui.carries(pedal, boardPlaces)) {
            g.box(tx - 2, y - 1, tw + 4, kShelfH + 2, 4, rgb(0xd9a85a, 0.14f));
            g.dashedFrame(tx - 2, y - 1, tw + 4, kShelfH + 2, 4, theme::kGold);
            return;
        }
        const bool hot = ui.hot(zone) && !ui.carried.lifted;
        if (hot) g.light(x + 0.5f * w, y + 0.5f * kShelfH, 0.9f * w, 34, rgb(0xffd58a, 0.35f));
        drawPedalThumb(ui, pedal, tx, y, kShelfH);
        if (names) {
            Style n = st;
            if (hot) n.colour = theme::kAmber;
            g.text(x + 0.5f * w, kNameY, device(pedal).chainName, n);
        }
        Zone& z = ui.pedalZone(zone, { x - 0.5f * gap, kBoard - kShelfH - 1, w + gap, kShelfBarH - (kBoard - kShelfH) }, pedal, boardPlaces, { tx, y, tw, kShelfH }, true,
                               [&s, pedal] { s.usePedal(pedal); }, kShelfY);
        z.tip = std::string(names ? "" : device(pedal).chainName) + (names ? "" : "   ") + "Click: use it, at its usual place.   Drag: to a place of your choice";
    });
    ui.barEnd = right;
    if (s.message().empty() && right - ui.shelfEnd > kHintW + 16) {   // otherwise the message stands here
        const Style hint = prose(14.5f, rgb(0x98a2b4), Align::Right);
        g.text(right, 24, "Click a pedal to use it. Drag: any place, here or in the chain.", hint);
        g.text(right, 44, "Double-click a control: default value.   Shift: fine.", hint);
    }
    g.pop();
}

void drawCarriedPedal(Ui& ui)
{
    Ui::Carried& c = ui.carried;
    if (!c.lifted || c.places != boardPlaces) return;
    Painter& g = ui.g;
    // full size above the board, small above the shelf, quickly from one to the other
    const float wanted = c.to < 0 ? kShelfH : kPedalH;
    c.height += 0.35f * (wanted - c.height);
    if (std::fabs(wanted - c.height) > 0.5f) ui.repaint();
    else c.height = wanted;
    const float scale = c.height / kPedalH;
    Box b = ui.carriedBox(c.height);
    b.x = std::clamp(b.x, -0.5f * b.w, kWidth - 0.5f * b.w);
    b.y = std::clamp(b.y, -40.0f, kPageH + kBottomH - 0.6f * b.h);
    Ui::Glide& way = ui.onBoard[c.pedal];
    ui.glide(way, b.x, b.y);
    way.x = b.x;
    way.y = b.y;
    constexpr float kNear = 1.04f;   // closer to the eye
    g.push();
    g.clip(0, kPageY, kWidth, kPageH + kBottomH);
    g.move(b.x - 0.5f * (kNear - 1.0f) * b.w, kPageY + b.y - 0.5f * (kNear - 1.0f) * b.h);
    g.zoom(kNear * scale);
    const float w = device(c.pedal).w;
    g.shadow(4, 16, w - 8, kPedalH - 4, 16, 44, rgb(0x000000, 0.85f));
    body(ui, c.pedal);
    g.pop();
}

} // namespace bf::ui
