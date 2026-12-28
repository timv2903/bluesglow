// Bluesglow – page STUDIO: the rack behind the microphones
#include "Controls.hpp"

#include "Effects.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace bf::ui {

namespace {

void equalizer(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Colour ink = rgb(0xeaf0ff), soft = rgb(0xb9c9ec);
    static const struct { int param; const char* name; } kBands[] = { { kEq80, "80" }, { kEq250, "250" }, { kEq800, "800" }, { kEq2k5, "2.5K" }, { kEq6k, "6K" } };
    static_assert(std::size(kBands) == PostEq::kBands, "a fader for every band");
    g.text(240, 28, "+12", style(13, soft));
    g.text(240, 76, "0", style(13, soft));
    g.text(240, 124, "\xE2\x88\x92" "12", style(13, soft));
    float x = 290;
    for (const auto& band : kBands) {
        for (int db = -12; db <= 12; db += 4) {
            const float y = 76.0f - 4.0f * static_cast<float>(db);
            const Colour c = rgb(0xcfe0ff, db ? 0.4f : 0.9f);
            g.line(x - 22, y, x - 10, y, c, db ? 1.0f : 2.0f);
            g.line(x + 10, y, x + 22, y, c, db ? 1.0f : 2.0f);
        }
        g.box(x - 3, 20, 6, 112, 3, rgb(0x04060a));
        fader(ui, band.param, x, 76, 96);
        g.text(x, 151, band.name, style(15, ink));
        x += 82;
    }
    // what it does, calculated with the filters of the sound
    const float sx = 694, sy = 18, w = 366, h = 130;
    g.screen(sx, sy, w, h);
    const Colour grid = fade(theme::kScreen, 0.18f);
    const auto height = [&](float db) { return sy + 0.5f * h - 0.43f * h * db / 12.0f; };
    for (float db : { -12.0f, 0.0f, 12.0f }) g.line(sx + 3, height(db), sx + w - 3, height(db), grid);
    const double fs = 48000.0;
    Biquad b[PostEq::kBands];
    for (int i = 0; i < PostEq::kBands; ++i) PostEq::design(b[i], fs, i, s.value(kBands[i].param));
    std::vector<float> line;
    for (int i = 0; i <= 120; ++i) {
        const double f = 40.0 * std::pow(300.0, i / 120.0), wn = 2.0 * 3.14159265358979 * f / fs;   // 40 Hz .. 12 kHz
        double db = 0.0;
        for (const Biquad& q : b) {
            const auto size = [&](double c0, double c1, double c2) {
                const double re = c0 + c1 * std::cos(wn) + c2 * std::cos(2.0 * wn), im = c1 * std::sin(wn) + c2 * std::sin(2.0 * wn);
                return re * re + im * im;
            };
            db += 10.0 * std::log10(size(q.b0, q.b1, q.b2) / size(1.0, q.a1, q.a2));
        }
        line.push_back(sx + 3 + (w - 6) * static_cast<float>(i) / 120.0f);
        line.push_back(std::clamp(height(static_cast<float>(db)), sy + 3, sy + h - 3));
    }
    g.polyline(line, s.on(kEqOn) ? theme::kScreen : rgb(0x4b6f66), 2.5f);
}

void doubler(Ui& ui)
{
    Painter& g = ui.g;
    const Colour ink = rgb(0xe7e9ee);
    Knob k;
    k.size = 0.74f;
    k.ink = ink;
    k.label = "";
    k.numbers = false;
    knob(ui, kDoublerTime, 320, 47, k);
    g.text(366, 37, "TIME", style(15, ink, Align::Left));
    g.text(366, 57, ui.s.text(kDoublerTime), style(17, theme::kScreen, Align::Left));
    g.text(694, 37, "A second take, left and right of the first:", prose(15, rgb(0xaab2c2)));
    g.text(694, 57, "more time = looser and wider", prose(15, rgb(0xaab2c2)));
}

void delay(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Colour ink = theme::kDark;
    static_assert(std::size(kSyncLabels) == 7, "a name for every note");
    static const char* const kNotes[] = { "FREE", "1/2", "1/4", "1/8 DOTTED", "1/8", "1/4 TRIPLET", "1/16" };
    const int sync = s.choice(kDelaySync), n = static_cast<int>(std::size(kNotes));
    g.text(313, 20, "SYNC", style(14.5f, ink));
    stepper(ui, "delay_sync", 236, 31, 154, 30, kNotes[sync], [&s, sync, n](int d) { s.set(kDelaySync, static_cast<float>((sync + d + n) % n)); });
    display(ui, 250, 74, 126, 40, sync ? "TEMPO" : s.text(kDelayTime), 22);
    static const std::pair<int, const char*> kKnobs[] = { { kDelayTime, "TIME" }, { kDelayFeedback, "FEEDBACK" }, { kDelayMix, "MIX" }, { kDelayMod, "MOD" }, { kDelayTone, "TONE" } };
    float x = 452;
    for (const auto& [param, label] : kKnobs) {
        Knob k;
        k.size = 0.92f;
        k.label = label;
        k.ink = ink;
        k.numbers = param != kDelayTime;
        k.labelY = 60;
        g.push();
        if (param == kDelayTime && sync) g.opacity(0.45f);   // the tempo of the host counts
        knob(ui, param, x, 60, k);
        g.pop();
        x += 112;
    }
    Lever l;
    l.size = 0.7f;
    l.label = "PING-PONG";
    l.labelY = 60;
    l.ink = ink;
    lever(ui, kDelayPingPong, 1012, 60, l);
}

void reverb(Ui& ui)
{
    const Colour ink = theme::kGoldText;
    choices(ui, kVerbType, 250, 53, 230, 34, { { "PLATE", 0 }, { "HALL", 1 }, { "ROOM", 2 } }, 14);
    static const std::pair<int, const char*> kKnobs[] = { { kVerbMix, "MIX" }, { kVerbDecay, "DECAY" }, { kVerbPredelay, "PRE-DELAY" }, { kVerbTone, "TONE" } };
    float x = 576;
    for (const auto& [param, label] : kKnobs) {
        Knob k;
        k.size = 0.75f;
        k.label = label;
        k.ink = ink;
        k.numbers = false;
        k.value = true;
        knob(ui, param, x, 51, k);
        x += 136;
    }
}

} // namespace

const std::vector<RackUnit>& rack()
{
    static const std::vector<RackUnit> kRack {
        { "rack-eq", "EQUALIZER", "EQ", kEqOn, 8, 166, 0xeaf0ff, equalizer },
        { "rack-doubler", "DOUBLER", "DOUBLER", kDoublerOn, 179, 94, 0xe7e9ee, doubler },
        { "rack-delay", "DELAY", "DELAY", kDelayOn, 278, 140, 0x17181b, delay },
        { "rack-reverb", "STUDIO REVERB", "REVERB", kVerbOn, 423, 140, 0xf1dcb4, reverb },
    };
    return kRack;
}

void drawStudioPage(Ui& ui)
{
    Painter& g = ui.g;
    g.picture("room-studio", 0, 0, 1200, 570);
    for (const RackUnit& u : rack()) {
        g.push();
        g.move(38, u.y);
        g.picture(u.picture, -8, -3, 1140, u.h + 6);
        const float middle = 0.5f * u.h;
        Style name = style(19, rgb(u.ink), Align::Left);
        name.spacing = 0.06f;
        g.text(72, middle - 20, u.name, name);
        onOff(ui, u.onParam, 72, middle);
        g.text(124, middle + 11, ui.s.on(u.onParam) ? "ON" : "OFF", style(14, rgb(u.ink), Align::Left));
        u.controls(ui);
        g.pop();
    }
}

} // namespace bf::ui
