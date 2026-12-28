// Bluesglow – the page "Inside the Amp": the running circuit with its voltages and currents
//
// Along the top the way of the signal from the guitar to the speaker, below it the supply with a node under every
// stage that it feeds. Each part shows what it does now; the one that is chosen tells the rest on the right: values,
// waveform, what is happening, and which other parts it acts on. Everything that is shown is measured in the
// simulation while it plays (AmpProbe.hpp), nothing is added for the picture.
#include "Controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bf::ui {

namespace {

using ckt::AmpReading;
using ckt::PowerReading;
using ckt::Reading;
using ckt::TubeReading;

const Colour kSignal = rgb(0xffcf7a), kSupply = rgb(0xff8468), kBiasColour = rgb(0x7ec3ff), kBack = rgb(0x8ff0d2);

// ---------------------------------------------------------------- what the amps are made of
struct Stage { const char* role; const char* tube; };
struct Plan {
    std::vector<Stage> preamp;
    Stage stage, inverter, driver;
    const char* power;                          // names of the tubes in the drawing
    const char* rectifier;
    std::vector<std::vector<int>> knobs;        // behind the first, second ... tube of the preamp
    std::vector<int> stageKnobs;                // behind the stage in front of the inverter
    std::vector<int> inverterKnobs {};          // PRESENCE between its plates instead of in the feedback
};
const Plan& planOf(int model)
{
    static const std::vector<int> kTone { kTreble, kMiddle, kBass, kGain }, kToneMaster { kTreble, kMiddle, kBass, kMaster };
    static const Plan kPlans[] = {
        { { { "1st stage", "V2A  7025" }, { "2nd stage", "V2B  7025" } }, { "3rd stage", "V4B  7025" }, { "Inverter", "V6  12AT7" }, {}, "V7, V8", "GZ34",
          { kTone, { kSpring } }, { kMaster } },
        { { { "1st stage", "V1A  12AY7" }, { "2nd stage", "V2A  12AX7" }, { "Follower", "V2B  12AX7" } }, {}, { "Inverter", "V3  12AX7" }, {}, "V4, V5", "GZ34",
          { { kGain }, {}, kToneMaster }, {} },
        { { { "1st stage", "V1A  12AX7" }, { "2nd stage", "V1B  12AX7" }, { "Overdrive 1", "V2A  12AX7" }, { "Overdrive 2", "V2B  12AX7" } }, {}, { "Inverter", "V3  12AX7" }, {}, "V4 to V7", "",
          { kTone, {}, {}, { kMaster } }, {} },
        { { { "1st stage", "V1A  ECC83" }, { "2nd stage", "V2A  ECC83" }, { "Follower", "V2B  ECC83" } }, {}, { "Inverter", "V3  ECC83" }, {}, "V4, V5", "GZ34",
          { { kGain }, {}, kToneMaster }, {} },
        { { { "1st stage", "V1A  12AX7" }, { "2nd stage", "V1B  12AX7" }, { "3rd stage", "V2A  12AX7" }, { "Follower", "V2B  12AX7" } }, {}, { "Inverter", "12AX7" }, { "Drivers", "12AX7" }, "", "",
          { kTone, { kHighFilter, kLowFilter }, {}, { kSpring, kMaster } }, {} },
        { { { "1st stage", "V1A  12AX7" }, { "2nd stage", "V1B  12AX7" } }, { "Mixer", "12AX7" }, { "Inverter", "12AX7" }, {}, "", "",
          { kTone, { kSpring } }, { kMaster }, { kPresence } },
        { { { "1st stage", "V2A  7025" }, { "2nd stage", "V2B  7025" } }, { "3rd stage", "V4B  7025" }, { "Inverter", "V6  12AT7" }, {}, "V7, V8", "GZ34",
          { kTone, { kSpring } }, { kMaster } },
        { { { "Channel I", "V1A  ECC83" }, { "Channel II", "V1B  ECC83" }, { "2nd stage", "V2A  ECC83" }, { "Follower", "V2B  ECC83" } }, {}, { "Inverter", "V3  ECC83" }, {}, "V4 to V7", "",
          { {}, { kGain, kGain2 }, {}, kToneMaster }, {} },
    };
    return kPlans[model];
}
// what the plate and the screen may turn into heat, W: data sheets of General Electric (6V6-GT 1955, 6L6-GC 1959),
// Tung-Sol (5881, 1962), M-O Valve (KT66, 1977), Mullard (EL34)
struct Limit { const char* tube; float plate, screen; };
const Limit& limitOf(const char* tube)
{
    static const Limit kLimits[] = { { "6V6", 12, 2 }, { "5881", 23, 3 }, { "KT66", 25, 3.5f }, { "EL34", 25, 8 }, { "6L6", 30, 5 } };
    for (const Limit& l : kLimits)
        if (std::string(l.tube) == tube) return l;
    return kLimits[4];
}
const char* letterOf(int param)
{
    switch (param) {
    case kTreble: return "T";
    case kMiddle: return "M";
    case kBass: return "B";
    case kGain: case kAmpBGain: return "V";
    case kGain2: return "II";
    case kMaster: return "MV";
    case kSpring: return "R";
    case kHighFilter: return "HI";
    case kLowFilter: return "LO";
    default: return "P";
    }
}
bool isPreamp(int part) { return part < ckt::kPartStage; }
bool isSupply(int part) { return part >= ckt::kPartPlates && part <= ckt::kPartInputSupply; }

// ---------------------------------------------------------------- numbers as texts
const std::string kMinus = "\xE2\x88\x92", kOhm = "\xCE\xA9", kMicro = "\xC2\xB5";
std::string number(float v, int digits)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.*f", digits, static_cast<double>(std::fabs(v)));
    const bool zero = std::string(b).find_first_not_of("0.") == std::string::npos;
    return v < 0.0f && !zero ? kMinus + b : std::string(b);
}
std::string number(float v) { return number(v, std::fabs(v) >= 99.95f ? 0 : std::fabs(v) >= 9.995f ? 1 : 2); }
std::string volts(float v)
{
    const float size = std::fabs(v);
    return size >= 0.0995f || size < 5e-6f ? number(v) + " V" : number(1e3f * v, size < 9.95e-3f ? 1 : 0) + " mV";
}
std::string wholeVolts(float v) { return number(v, 0) + " V"; }
std::string milli(float ma) { return number(ma) + " mA"; }
std::string wattsOf(float w) { return w > 0.0f && w < 0.095f ? number(1e3f * w, 0) + " mW" : number(w, w < 9.95f ? 1 : 0) + " W"; }
std::string between(float low, float high, const char* unit)   // so exact that one can tell them apart
{
    const float span = high - low;
    const int digits = span >= 20.0f ? 0 : span >= 2.0f ? 1 : 2;
    return number(low, digits) + " to " + number(high, digits) + " " + unit;
}
std::string share(float s) { return number(100.0f * s, 0) + " %"; }
std::string ohms(float r)
{
    if (r >= 1e6f) return number(1e-6f * r, 1) + " M" + kOhm;
    if (r >= 1e3f) return number(1e-3f * r, r >= 99.5e3f || std::fabs(r - 1e3f * std::round(1e-3f * r)) < 50.0f ? 0 : 1) + " k" + kOhm;
    return number(r, 0) + " " + kOhm;
}
std::string farads(float c)
{
    const float u = 1e6f * c;
    return number(u, u < 1.0f ? 2 : u < 10.0f && std::fabs(u - std::round(u)) > 0.05f ? 1 : 0) + " " + kMicro + "F";
}
float gainOf(const TubeReading& t) { return t.grid.swing() > 2e-3f ? t.plate.swing() / t.grid.swing() : 0.0f; }

// ---------------------------------------------------------------- what is on the page
struct View {
    Ui& ui;
    Painter& g;
    const AmpReading& r;            // the numbers: they stand still long enough to be read
    const AmpReading& now;          // what moves: waves, light, bars
    const Plan& plan;
    int model;
    bool live;
    int chosen;
    const AmpDevice& amp;
    const Limit& limit;
};
View moving(const View& v) { return { v.ui, v.g, v.now, v.now, v.plan, v.model, v.live, v.chosen, v.amp, v.limit }; }
const TubeReading& tubeOf(const View& v, int part) { return part == ckt::kPartStage ? v.r.stage : v.r.tube[part]; }
const Stage& stageOf(const View& v, int part) { return part == ckt::kPartStage ? v.plan.stage : v.plan.preamp[static_cast<size_t>(part)]; }
bool followerAt(const View& v, int part) { return isPreamp(part) && v.r.tube[part].ra <= 0.0f; }
// the Gold ODS without its overdrive: these two get no signal
bool resting(const View& v, int part) { return v.model == 2 && (part == 2 || part == 3) && v.live && v.r.overdrive < 0.01f; }

// how hard a stage is driven: 0 clean, 1 clips for a good part of the time
float clippingOf(const View& v, int part)
{
    if (!v.live || resting(v, part)) return 0.0f;
    const auto of = [](float s) { return std::clamp((s - 0.01f) / 0.25f, 0.0f, 1.0f); };
    if (isPreamp(part) || part == ckt::kPartStage) {
        const TubeReading& t = tubeOf(v, part);
        // the grid of a follower always draws a little: there only the cut counts, and grid current of some weight
        return std::max(of(t.cut), of(followerAt(v, part) ? 0.0f : t.gridCurrent.high > 2.0f ? t.drawing : 0.0f));
    }
    if (part == ckt::kPartInverter) return std::max({ of(v.r.inverter[0].cut), of(v.r.inverter[1].cut), of(v.r.inverter[0].gridCurrent.high > 2.0f ? v.r.inverter[0].drawing : 0.0f) });
    if (part == ckt::kPartPower) {
        // the plate comes down as far as it can, or the grids draw current
        const PowerReading* const p = v.r.power;
        const float left = std::min(p[0].plate.low, p[1].plate.low) / std::max(v.r.supply[0].mean, 1.0f);
        const float grid = std::max(p[0].gridCurrent.high, p[1].gridCurrent.high);
        return std::max(std::clamp((0.20f - left) / 0.12f, 0.0f, 1.0f), std::clamp((grid - 0.03f) / 0.6f, 0.0f, 1.0f));
    }
    return 0.0f;
}
float sagOf(const AmpReading& r, int node) { return r.restKnown && r.restSupply[node] > 0.0f ? r.supply[node].mean - r.restSupply[node] : 0.0f; }

// the parts that act on each other, for the lines and for the list on the right
struct Link { int part; std::string text; bool here; };   // here: the other one acts on this one
std::vector<Link> linksOf(const View& v, int part)
{
    using namespace ckt;
    const AmpReading& r = v.r;
    std::vector<Link> l;
    const auto from = [&](int p, const std::string& t) { l.push_back({ p, t, true }); };
    const auto to = [&](int p, const std::string& t) { l.push_back({ p, t, false }); };
    const float draws = r.load[0], power0 = r.power[0].grid.mean - r.bias, power1 = r.power[1].grid.mean - r.bias;
    const float slip = r.hasDriver ? 0.0f : std::min(power0, power1);
    const int first = r.supply[4].mean > 1.0f ? kPartInputSupply : kPartPreampSupply;
    const auto next = [&](int p) { return p + 1 < r.preamp ? p + 1 : p < kPartStage && r.hasStage ? static_cast<int>(kPartStage) : static_cast<int>(kPartInverter); };
    if (isPreamp(part) || part == kPartStage) {
        const TubeReading& t = tubeOf(v, part);
        const int node = part == 0 || (part == 1 && v.r.supply[4].mean > 1.0f) ? first : static_cast<int>(kPartPreampSupply);
        from(node, wholeVolts(r.supply[node - kPartPlates].mean) + " feed it");
        if (part > 0 && part != kPartStage && !(v.model == 7 && part == 1)) from(part - 1, "sends it " + volts(t.grid.swing()) + " peak to peak");
        if (part == kPartStage) from(r.preamp - 1, "sends it " + volts(t.grid.swing()) + " peak to peak");
        const int n = v.model == 7 && part == 0 ? 2 : next(part);
        to(n, followerAt(v, part) ? "drives it from a low resistance" : volts(t.plate.swing()) + " leave the plate");
        if (part + 1 < r.preamp && isPreamp(part) && followerAt(v, part + 1)) l.back().text = "its grid takes up to " + number(r.tube[part + 1].gridCurrent.high, 0) + " " + kMicro + "A";
    } else if (part == kPartInverter) {
        from(kPartInverterSupply, wholeVolts(r.supply[2].mean) + " feed it");
        from(kPartFeedback, volts(r.feedback.swing()) + " of the speaker\'s voltage arrive");
        to(r.hasDriver ? kPartDriver : kPartPower, wholeVolts(r.power[0].grid.swing()) + " peak to peak for the grids");
        if (!r.hasDriver) from(kPartPower, slip < -0.5f ? "grid current shifts the bias " + volts(slip) : "the grids draw no current");
    } else if (part == kPartDriver) {
        from(kPartInverter, wholeVolts(r.driver[0].grid.swing()) + " peak to peak");
        from(kPartInverterSupply, wholeVolts(r.supply[2].mean) + " feed it");
        to(kPartPower, "up to " + milli(std::max(r.power[0].gridCurrent.high, r.power[1].gridCurrent.high)) + " into a grid");
        from(kPartBias, wholeVolts(r.bias) + " set its rest");
    } else if (part == kPartPower) {
        to(kPartPlates, "draw " + milli(draws) + (r.restKnown ? ", at rest " + number(r.restLoad[0], 0) : std::string()));
        from(kPartPlates, wholeVolts(r.supply[0].mean) + (sagOf(r, 0) < -1.5f ? ", " + wholeVolts(sagOf(r, 0)) + " sag" : std::string(" at the plates")));
        from(kPartScreens, wholeVolts(r.supply[1].mean) + ": sets the most they can give");
        from(kPartBias, slip < -0.5f ? volts(r.bias) + ", slipped by " + volts(slip) : volts(r.bias) + " hold them back");
        to(kPartTransformer, "drive it in turns");
    } else if (part == kPartTransformer) {
        from(kPartPower, "up to " + milli(std::max(r.power[0].current.high, r.power[1].current.high)) + " per tube");
        from(kPartPlates, wholeVolts(r.supply[0].mean) + " at its centre tap");
        to(kPartSpeaker, wattsOf(std::max(r.watts, 0.0f)) + " arrive there");
    } else if (part == kPartSpeaker) {
        from(kPartTransformer, volts(r.speakerRms) + " effective");
        to(kPartPower, "its impedance is their load");
        to(kPartFeedback, "its voltage goes back to the inverter");
    } else if (part == kPartFeedback) {
        from(kPartSpeaker, volts(r.speaker.swing()) + " peak to peak");
        to(kPartInverter, volts(r.feedback.swing()) + " peak to peak arrive there");
    } else if (part == kPartPlates) {
        from(kPartRectifier, r.rectifier == 0 ? "a tube: gives way under load" : "silicon: hardly gives way");
        from(kPartPower, "draw " + milli(draws));
        to(kPartScreens, "through the choke, " + number(r.choke, 0) + " H");
        to(kPartTransformer, wholeVolts(r.supply[0].mean) + " for the plates");
    } else if (part == kPartScreens) {
        from(kPartPlates, "through the choke, " + number(r.choke, 0) + " H");
        from(kPartPower, "screens and more draw " + milli(r.load[1]));
        to(kPartPower, sagOf(r, 1) < -1.5f ? wholeVolts(sagOf(r, 1)) + ": they give less now" : std::string("set the most they can give"));
        to(kPartInverterSupply, "through " + ohms(r.feed[2]));
    } else if (part == kPartInverterSupply) {
        from(kPartScreens, "through " + ohms(r.feed[2]));
        to(kPartInverter, milli(r.load[2]));
        to(kPartPreampSupply, "through " + ohms(r.feed[3]));
    } else if (part == kPartPreampSupply) {
        from(kPartInverterSupply, "through " + ohms(r.feed[3]));
        to(r.hasStage ? static_cast<int>(kPartStage) : r.preamp - 1, milli(r.load[3]) + " for the preamp");
        if (first == kPartInputSupply) to(kPartInputSupply, "through " + ohms(r.feed[4]));
    } else if (part == kPartInputSupply) {
        from(kPartPreampSupply, "through " + ohms(r.feed[4]));
        to(0, "the quietest place in the amp");
    } else if (part == kPartBias) {
        to(r.hasDriver ? kPartDriver : kPartPower, "hold " + milli(r.restCurrent) + " per tube at rest");
        if (!r.hasDriver) from(kPartPower, slip < -0.5f ? "grid current shifts it by " + volts(slip) : "no grid current: it stands still");
    } else if (part == kPartRectifier) {
        to(kPartPlates, wholeVolts(r.supply[0].mean));
        from(kPartPlates, "asks for " + milli(r.load[0] + r.load[1] + r.load[2] + r.load[3]));
    }
    return l;
}
std::string nameOf(const View& v, int part)
{
    using namespace ckt;
    if (isPreamp(part) || part == kPartStage) return stageOf(v, part).role;
    switch (part) {
    case kPartInverter: return "Phase inverter";
    case kPartDriver: return "Drivers";
    case kPartPower: return "Power tubes";
    case kPartTransformer: return "Output transformer";
    case kPartSpeaker: return "Speaker";
    case kPartFeedback: return "Feedback";
    case kPartPlates: return "Plate supply";
    case kPartScreens: return "Screen supply";
    case kPartInverterSupply: return "Inverter supply";
    case kPartPreampSupply: return "Preamp supply";
    case kPartInputSupply: return "First-tube supply";
    case kPartBias: return "Bias";
    default: return "Rectifier";
    }
}

// ---------------------------------------------------------------- the drawing on the left
constexpr float kLeft = 14, kTop = 46, kWide = 856, kHigh = 512;
// from the top to the bottom: feedback, the columns of the parts with their waves, tubes and values, bias, supply, powers.
// Every line has a way of its own between them, and ends at the edge of a part (tests/gui_test.py looks after that)
constexpr float kBackY = 69, kCardTop = 96, kCardEnd = 334, kWaveTop = 102, kTubeTop = 144, kWireY = 200, kLabels = 267;
constexpr float kBiasY = 384, kBiasW = 68, kBiasH = 40;                            // its lower edge
constexpr float kBusY = 354, kNodeY = 398, kNodeW = 76, kNodeH = 68, kNodeStep = 120;   // step: room for a resistor and its value

struct Column { int part; float x, w; };        // x: its middle
struct Line { float from, to; };

// where the parts of the supply stand
struct Supply {
    bool own;                                   // the first tubes have a filter of their own
    float first, preamp, inverter, screens, plates, mains;
    float gate, bias;                           // the way from the bias supply up to the grids, and the middle of its box
};
Supply supplyOf(const View& v, const std::vector<Column>& at)
{
    using namespace ckt;
    Supply s {};
    s.own = v.r.supply[4].mean > 1.0f || (!v.live && (v.model == 2 || v.model == 5));
    const auto column = [&](int part) -> const Column& {
        for (const Column& c : at) if (c.part == part) return c;
        return at.back();
    };
    float from = 1e9f, to = 0;
    for (const Column& c : at)
        if (c.part >= (s.own ? 2 : 0) && c.part < kPartInverter) { from = std::min(from, c.x); to = std::max(to, c.x); }
    const Column& power = column(kPartPower);
    const Column& before = at[static_cast<size_t>(&power - at.data()) - 1];   // inverter or drivers
    s.mains = column(kPartSpeaker).x;
    s.plates = column(kPartTransformer).x;
    s.screens = power.x;
    s.inverter = std::min(0.5f * (column(kPartInverter).x + before.x), s.screens - kNodeStep);
    s.preamp = std::min(0.5f * (from + to), s.inverter - kNodeStep);
    s.first = std::min(0.5f * (column(0).x + column(1).x), s.preamp - kNodeStep);
    s.gate = 0.5f * (before.x + 0.5f * before.w + power.x - 0.5f * power.w);
    s.bias = 0.5f * (before.x + power.x);
    return s;
}

void wire(View& v, float x0, float y0, float x1, float y1, Colour c, float w)
{
    v.g.line(x0, y0, x1, y1, c, w);
    v.ui.noteWire(x0, y0, x1, y1);
}

void smallWave(const View& page, const Column& c, int wave, int second, float least)
{
    const View v = moving(page);
    Painter& g = v.g;
    const float w = std::min(c.w - 10, 86.0f), h = 38, x = c.x - 0.5f * w, y = kWaveTop;
    const float bad = c.part >= 0 ? clippingOf(v, c.part) : 0.0f;
    g.box(x, y, w, h, 4, rgb(0x070b12, 0.92f));
    g.frame(x, y, w, h, 4, bad > 0.0f ? nvgLerpRGBA(theme::kEdge, rgb(0xff5a3c), bad) : theme::kEdge);
    g.line(x + 3, y + 0.5f * h, x + w - 3, y + 0.5f * h, rgb(0x2c3444));
    if (!v.live || !v.r.waves || (c.part >= 0 && resting(v, c.part))) return;
    const float* const a = v.r.wave[wave];
    const float* const b = second >= 0 ? v.r.wave[second] : a;
    float low = 1e9f, high = -1e9f;
    for (int i = 0; i < AmpReading::kWaves; ++i) {
        low = std::min({ low, a[i], b[i] });
        high = std::max({ high, a[i], b[i] });
    }
    const float middle = 0.5f * (low + high), half = std::max(0.5f * (high - low), 0.5f * least);
    const Colour line = nvgLerpRGBA(kSignal, rgb(0xff6a48), bad);
    const auto draw = [&](const float* q, Colour col) {
        std::vector<float> p;
        p.reserve(2 * AmpReading::kWaves);
        for (int i = 0; i < AmpReading::kWaves; ++i) {
            p.push_back(x + 3 + (w - 6) * static_cast<float>(i) / (AmpReading::kWaves - 1));
            p.push_back(y + 0.5f * h - (0.5f * h - 4) * (q[i] - middle) / half);
        }
        g.polyline(p, col, 1.5f);
    };
    if (second >= 0) draw(b, rgb(0x7ec3ff, 0.9f));
    draw(a, line);
}

// a knob where it acts in the circuit
void circuitKnob(View& v, int param, float x, float y)
{
    Painter& g = v.g;
    const std::string name = std::string("inside.") + kParamInfo[param].symbol;
    const bool hot = v.ui.hot(name) || v.ui.pressed(name);
    constexpr float R = 11.0f, kPi = 3.14159265f;
    g.circle(x, y, R, rgb(0x141b28));
    g.ring(x, y, R, hot ? theme::kGold : theme::kLine, 1.2f);
    const float n = v.ui.s.position(param);
    std::vector<float> arc;
    for (int i = 0; i <= 16; ++i) {
        const float a = (-150.0f + 300.0f * n * static_cast<float>(i) / 16.0f) * kPi / 180.0f;
        arc.push_back(x + R * std::sin(a));
        arc.push_back(y - R * std::cos(a));
    }
    g.polyline(arc, theme::kGold, 2.4f);
    Style st = style(13, theme::kInk);
    st.spacing = -0.02f;
    g.text(x, y + 0.5f, letterOf(param), st);
    Zone& z = v.ui.zone(name, x - R - 1, y - R - 1, 2 * R + 2, 2 * R + 2);
    z.param = param;
    z.round = true;
}

void drawColumns(View& v, std::vector<Column>& at)
{
    using namespace ckt;
    Painter& g = v.g;
    const AmpReading& r = v.r;
    const std::vector<Link> links = linksOf(v, v.chosen);
    const auto lit = [&](int part) {
        if (part == v.chosen) return 1.0f;
        for (const Link& l : links) if (l.part == part) return 0.85f;
        return 0.0f;
    };
    const auto find = [&](int part) -> const Column& {
        for (const Column& c : at) if (c.part == part) return c;
        return at.back();
    };
    const float power = find(kPartPower).x, inverter = find(kPartInverter).x, transformer = find(kPartTransformer).x, speaker = find(kPartSpeaker).x;
    const Supply supply = supplyOf(v, at);

    // ---- wires below everything: supply, bias, feedback, signal
    const auto feed = [&](int part, float node, const std::vector<float>& to) {   // from a node of the supply to the parts on it
        const float bright = std::max(lit(part), 0.35f), w = lit(part) > 0.5f ? 2.4f : 1.6f;
        const Colour c = fade(kSupply, bright);
        const float left = std::min(node, to.front()), right = std::max(node, to.back());
        if (right - left < 0.5f) wire(v, node, kNodeY, node, kCardEnd, c, w);
        else {
            wire(v, node, kNodeY, node, kBusY, c, w);
            wire(v, left, kBusY, right, kBusY, c, w);
            for (float x : to) wire(v, x, kBusY, x, kCardEnd, c, w);
        }
        for (float x : to) g.circle(x, kCardEnd, 2.6f, c);
    };
    {   // the tubes of the preamp hang on one wire, or the first two on one of their own
        std::vector<float> x;
        for (const Column& c : at)
            if (c.part >= (supply.own ? 2 : 0) && c.part < kPartInverter) x.push_back(c.x);
        if (!x.empty()) feed(kPartPreampSupply, supply.preamp, x);
        if (supply.own) feed(kPartInputSupply, supply.first, { find(0).x, find(1).x });
    }
    feed(kPartInverterSupply, supply.inverter, r.hasDriver ? std::vector<float> { inverter, find(kPartDriver).x } : std::vector<float> { inverter });
    feed(kPartScreens, supply.screens, { power });
    feed(kPartPlates, supply.plates, { transformer });
    {   // bias: up to the grids, between the parts
        const Colour c = fade(kBiasColour, std::max(lit(kPartBias), 0.45f));
        const float w = lit(kPartBias) > 0.5f ? 2.2f : 1.5f, y = kWireY + 26;
        const float grid = r.hasDriver ? find(kPartDriver).x + 16 : power - 36;   // that of the drivers, where there are any
        wire(v, supply.gate, kBiasY, supply.gate, y, c, w);
        wire(v, supply.gate, y, grid, y, c, w);
        g.circle(grid, y, 2.4f, c);
    }
    // the feedback has a name and a knob of its own, in the middle of its way
    const bool turns = v.plan.inverterKnobs.empty();
    const std::string name = v.live ? "Feedback  " + volts(r.feedback.swing()) : std::string("Feedback");
    const Style nameStyle = style(14, v.chosen == kPartFeedback ? theme::kGoldText : kBack);
    const float signX = 0.5f * (inverter + speaker), signW = std::max(g.width(name, nameStyle), 96.0f) + (turns ? 48.0f : 28.0f), signH = 30;
    {   // feedback: out of the loudspeaker, above everything, and from above into the inverter
        const Colour c = fade(kBack, std::max(lit(kPartFeedback), 0.45f));
        const float w = lit(kPartFeedback) > 0.5f ? 2.2f : 1.5f, end = kCardTop - 1;
        wire(v, speaker, end, speaker, kBackY, c, w);
        wire(v, speaker, kBackY, signX + 0.5f * signW, kBackY, c, w);
        wire(v, signX - 0.5f * signW, kBackY, inverter, kBackY, c, w);
        wire(v, inverter, kBackY, inverter, end, c, w);
        g.circle(speaker, end, 2.6f, c);
        g.line(inverter - 5, end - 6, inverter, end, c, w);
        g.line(inverter + 5, end - 6, inverter, end, c, w);
    }
    // the signal: the two windings of the transformer do not touch each other
    for (const Line& q : { Line { at.front().x, transformer - 21 }, Line { transformer + 21, speaker } }) {
        g.line(q.from, kWireY, q.to, kWireY, rgb(0x000000, 0.6f), 6);
        g.line(q.from, kWireY, q.to, kWireY, fade(kSignal, 0.55f), 2);
    }

    // ---- the parts
    for (const Column& c : at) {
        if (c.part < 0) {   // the guitar
            g.picture("plug-in", c.x - 27, kWireY - 12, 54, 24);
            smallWave(v, c, AmpReading::kWaveGrid, -1, 0.02f);
            g.text(c.x, kLabels, "Guitar", style(14, theme::kSoft));
            if (v.live) {
                g.text(c.x, kLabels + 36, volts(r.tube[0].grid.swing()), style(14, kSignal));
                g.text(c.x, kLabels + 54, "p-p", style(14, theme::kSoft));
            }
            continue;
        }
        const std::string zone = "part." + std::to_string(c.part);
        const bool here = c.part == v.chosen, hot = v.ui.hot(zone);
        const float x = c.x - 0.5f * c.w + 2, w = c.w - 4;
        if (here || hot || lit(c.part) > 0) {
            g.gradient(x, kCardTop, w, kCardEnd - kCardTop, 7, rgb(0xd9a85a, here ? 0.17f : 0.07f), rgb(0xd9a85a, here ? 0.06f : 0.02f));
            g.frame(x, kCardTop, w, kCardEnd - kCardTop, 7, here ? theme::kGold : rgb(0xd9a85a, hot ? 0.55f : 0.28f));
        }
        const float bad = clippingOf(v, c.part);
        std::string role, below, one, two;
        if (isPreamp(c.part) || c.part == kPartStage) {
            const TubeReading& t = tubeOf(v, c.part);
            const Stage& s = stageOf(v, c.part);
            role = s.role;
            below = s.tube;
            const bool off = resting(v, c.part);
            smallWave(v, c, c.part == kPartStage ? AmpReading::kWaveStage : AmpReading::kWaveTube + c.part, -1, 4.0f);
            tube(v.ui, "tube-preamp", c.x - 27.5f, kTubeTop, 0.5f, -1);
            if (!off) g.light(c.x, kWireY - 2, 20, 34, rgb(0xff8a3c, 0.16f + 0.10f * std::min(tubeOf(moving(v), c.part).current.mean, 2.5f)));
            else g.box(c.x - 24, kTubeTop + 6, 48, 100, 14, rgb(0x0b0f17, 0.5f));
            one = off ? "off" : volts(followerAt(v, c.part) ? t.cathode.mean : t.plate.mean);
            two = off ? "" : milli(t.current.mean);
        } else if (c.part == kPartInverter || c.part == kPartDriver) {
            const TubeReading* const t = c.part == kPartInverter ? r.inverter : r.driver;
            const TubeReading* const now = c.part == kPartInverter ? v.now.inverter : v.now.driver;
            const Stage& s = c.part == kPartInverter ? v.plan.inverter : v.plan.driver;
            role = s.role;
            below = s.tube;
            smallWave(v, c, c.part == kPartInverter ? AmpReading::kWaveInverter : AmpReading::kWaveDriver, -1, 6.0f);
            tube(v.ui, "tube-preamp", c.x - 27.5f, kTubeTop, 0.5f, -1);
            g.light(c.x, kWireY - 2, 20, 34, rgb(0xff8a3c, 0.16f + 0.10f * std::min(now[0].current.mean + now[1].current.mean, 4.0f)));
            one = volts(c.part == kPartInverter ? t[0].plate.mean : t[0].cathode.mean);
            two = milli(t[0].current.mean + t[1].current.mean);
        } else if (c.part == kPartPower) {
            role = "Power tubes";
            below = std::to_string(v.amp.tubes.number) + " x " + v.amp.tubes.name;
            smallWave(v, c, AmpReading::kWavePower, AmpReading::kWaveOther, 60.0f);
            for (int k = 0; k < 2; ++k) {
                const PowerReading& p = v.now.power[k];
                const float blue = std::clamp((p.current.mean - 0.8f * v.amp.idleMa) / (v.amp.topMa - 0.8f * v.amp.idleMa), 0.0f, 1.0f);
                const float px = c.x - 47 + 46.0f * static_cast<float>(k);
                tube(v.ui, v.amp.tubes.picture, px, kTubeTop + 4, 0.44f, v.live ? blue : -1);
                const float hot2 = std::clamp((p.heat / v.limit.plate - 0.95f) / 0.4f, 0.0f, 1.0f);   // the plate begins to glow
                if (v.live && hot2 > 0) g.light(px + 24, kTubeTop + 48, 15, 28, rgb(0xff3a18, 0.7f * hot2));
            }
            one = milli(0.5f * (r.power[0].current.mean + r.power[1].current.mean));
            two = wattsOf(0.5f * (r.power[0].heat + r.power[1].heat)) + " heat";
        } else if (c.part == kPartTransformer) {
            role = "Transformer";
            below = ohms(r.zpp > 0 ? r.zpp : 4000.0f);
            const float cy = kWireY;
            for (int k = 0; k < 3; ++k) g.line(c.x - 4 + 4.0f * static_cast<float>(k), cy - 42, c.x - 4 + 4.0f * static_cast<float>(k), cy + 42, rgb(0x8c93a3), 2);
            for (int side = -1; side <= 1; side += 2) {   // windings
                const int turns = side < 0 ? 6 : 4;
                const float h2 = 72.0f / static_cast<float>(turns);
                for (int k = 0; k < turns; ++k) {
                    std::vector<float> p;
                    for (int i = 0; i <= 10; ++i) {
                        const float a = 3.14159265f * static_cast<float>(i) / 10.0f;
                        p.push_back(c.x + static_cast<float>(side) * (10 + 11 * std::sin(a)));
                        p.push_back(cy - 36 + h2 * (static_cast<float>(k) + 0.5f - 0.5f * std::cos(a)));
                    }
                    g.polyline(p, rgb(0xd88a4e), 2.6f);
                }
            }
            one = wholeVolts(r.power[0].plate.swing()) + " p-p";
            two = number(100 * r.flux, 0) + " % core";
        } else {
            role = "Speaker";
            below = "8 " + kOhm;
            smallWave(v, c, AmpReading::kWaveSpeaker, -1, 0.5f);
            std::string cabinet = "cab-112-open";
            for (const CabinetDevice& q : cabinets()) if (q.value == v.ui.s.choice(kCabinet) && !q.speakers.empty()) cabinet = q.picture;
            g.picture((cabinet + "-speakers").c_str(), c.x - 41, kWireY - 37, 82, 73.8f);
            one = volts(r.speakerRms);
            two = wattsOf(std::max(r.watts, 0.0f));
        }
        g.text(c.x, kLabels, role, style(14, here ? theme::kGoldText : theme::kInk));
        Style small = prose(13, theme::kSoft, Align::Centre);
        if (!below.empty()) g.text(c.x, kLabels + 17, g.fit(below, small, c.w - 6), small);
        if (v.live) {
            g.text(c.x, kLabels + 36, one, style(14, bad > 0.3f ? rgb(0xff9a78) : kSignal));
            if (!two.empty()) g.text(c.x, kLabels + 54, two, style(14, theme::kSoft));
        }
        Zone& z = v.ui.zone(zone, x, kCardTop, w, kCardEnd - kCardTop);
        const int part = c.part;
        z.click = [&ui = v.ui, part] { ui.inside.part = part; ui.repaint(); };
    }

    // ---- the knobs, where they are in the circuit
    const auto knobs = [&](const std::vector<int>& list, size_t column) {
        if (column + 1 >= at.size() || list.empty()) return;
        const float x = 0.5f * (at[column].x + 0.5f * at[column].w + at[column + 1].x - 0.5f * at[column + 1].w);
        const float step = 26, y = kWireY - 0.5f * step * static_cast<float>(list.size() - 1);
        for (size_t k = 0; k < list.size(); ++k) {
            const int param = list[k] == kGain && v.ui.inside.amp == 1 ? static_cast<int>(kAmpBGain) : list[k];
            circuitKnob(v, param, x, y + step * static_cast<float>(k));
        }
    };
    for (size_t c = 0; c < at.size(); ++c) {
        if (at[c].part >= 0 && at[c].part < static_cast<int>(v.plan.knobs.size())) knobs(v.plan.knobs[static_cast<size_t>(at[c].part)], c);
        if (at[c].part == kPartStage) knobs(v.plan.stageKnobs, c);
        if (at[c].part == kPartInverter) knobs(v.plan.inverterKnobs, c);
    }
    {   // the sign of the feedback
        const float left = signX - 0.5f * signW, top = kBackY - 0.5f * signH;
        const bool hot = v.ui.hot("part.feedback");
        g.box(left, top, signW, signH, 6, rgb(0x0d131d));
        g.frame(left, top, signW, signH, 6, v.chosen == kPartFeedback ? theme::kGold : hot ? theme::kLine : theme::kEdge);
        g.text(turns ? signX - 13 : signX, kBackY + 0.5f, name, nameStyle);
        v.ui.zone("part.feedback", left, top, signW, signH).click = [&ui = v.ui] { ui.inside.part = ckt::kPartFeedback; ui.repaint(); };
        if (turns) circuitKnob(v, kPresence, left + signW - 18, kBackY);
    }
}

void node(View& v, int part, float x, const char* name)
{
    using namespace ckt;
    Painter& g = v.g;
    const AmpReading& r = v.r;
    const int n = part - kPartPlates;
    const std::string zone = "part." + std::to_string(part);
    const bool here = v.chosen == part, hot = v.ui.hot(zone);
    constexpr float w = kNodeW;
    g.box(x - 0.5f * w, kNodeY, w, kNodeH, 6, here ? rgb(0x2a2420) : rgb(0x141a26));
    g.frame(x - 0.5f * w, kNodeY, w, kNodeH, 6, here ? theme::kGold : hot ? theme::kLine : rgb(0x40322f));
    g.text(x, kNodeY + 13, name, style(14, here ? theme::kGoldText : theme::kInk));
    v.ui.zone(zone, x - 0.5f * w, kNodeY, w, kNodeH).click = [&ui = v.ui, part] { ui.inside.part = part; ui.repaint(); };
    if (!v.live) return;
    g.text(x, kNodeY + 31, wholeVolts(r.supply[n].mean), style(17, kSupply));
    const float sag = sagOf(r, n);
    g.text(x, kNodeY + 48, !r.restKnown || std::fabs(sag) < 0.5f ? std::string("at rest") : (sag > 0 ? "+" : "") + wholeVolts(sag), style(13.5f, sag < -0.5f ? theme::kWarn : theme::kSoft));
    // how much of the voltage at rest is left; the last quarter is shown
    const float full = r.restKnown ? r.restSupply[n] : r.supply[n].mean, left = std::clamp(4.0f * v.now.supply[n].mean / std::max(full, 1.0f) - 3.0f, 0.0f, 1.0f);
    g.box(x - 30, kNodeY + 58, 60, 4, 2, rgb(0x070a10));
    g.box(x - 30, kNodeY + 58, 60 * left, 4, 2, kSupply);
}

void drawSupply(View& v, const std::vector<Column>& at)
{
    using namespace ckt;
    Painter& g = v.g;
    const AmpReading& r = v.r;
    const Supply s = supplyOf(v, at);
    const float y = kNodeY + 0.5f * kNodeH;
    // the current flows from the right to the left
    const Colour line = fade(kSupply, 0.6f);
    const float nodes[] = { s.first, s.preamp, s.inverter, s.screens, s.plates, s.mains };
    for (size_t k = s.own ? 0 : 1; k + 1 < 6; ++k) wire(v, nodes[k] + 0.5f * kNodeW, y, nodes[k + 1] - 0.5f * kNodeW, y, line, 2);
    const auto resistor = [&](float x0, float x1, bool coil, float value) {
        const float m = 0.5f * (x0 + x1), half = std::min(0.5f * (x1 - x0 - kNodeW) - 4.0f, 24.0f);
        if (half < 5.0f || value <= 0.0f) return;
        const Style st = prose(13, theme::kSoft, Align::Centre);
        const std::string t = coil ? number(value, 0) + " H" : ohms(value);
        if (coil) {
            g.box(m - half, y - 6, 2 * half, 12, 0, rgb(0x0e141f));
            for (int k = 0; k < 3; ++k) {
                std::vector<float> p;
                const float s = 2 * half / 3;
                for (int i = 0; i <= 8; ++i) {
                    const float a = 3.14159265f * static_cast<float>(i) / 8.0f;
                    p.push_back(m - half + s * (static_cast<float>(k) + 0.5f - 0.5f * std::cos(a)));
                    p.push_back(y - 6 * std::sin(a));
                }
                g.polyline(p, line, 2);
            }
        } else {
            g.box(m - half, y - 5, 2 * half, 10, 2, rgb(0x141a26));
            g.frame(m - half, y - 5, 2 * half, 10, 2, line, 1.6f);
        }
        if (x1 - x0 - kNodeW > g.width(t, st) + 6) g.text(m, y + 18, t, st);
    };
    if (v.live) {
        if (s.own) resistor(s.first, s.preamp, false, r.feed[4]);
        resistor(s.preamp, s.inverter, false, r.feed[3]);
        resistor(s.inverter, s.screens, false, r.feed[2]);
        resistor(s.screens, s.plates, true, r.choke);
    }
    if (s.own) node(v, kPartInputSupply, s.first, "First tube");
    node(v, kPartPreampSupply, s.preamp, "Preamp");
    node(v, kPartInverterSupply, s.inverter, "Inverter");
    node(v, kPartScreens, s.screens, "Screens");
    node(v, kPartPlates, s.plates, "Plates");

    {   // rectifier
        const bool here = v.chosen == kPartRectifier, hot = v.ui.hot("part.rectifier");
        constexpr float w = kNodeW;
        const float x0 = s.mains - 0.5f * w;
        g.box(x0, kNodeY, w, kNodeH, 6, here ? rgb(0x2a2420) : rgb(0x141a26));
        g.frame(x0, kNodeY, w, kNodeH, 6, here ? theme::kGold : hot ? theme::kLine : rgb(0x40322f));
        g.text(x0 + 0.5f * w, kNodeY + 13, "Rectifier", style(14, here ? theme::kGoldText : theme::kInk));
        const bool glass = v.live && r.rectifier == 0;
        if (glass) tube(v.ui, "tube-rectifier", x0 + 6, kNodeY + 21, 0.2f, -1);
        else {
            const float cx = x0 + 17, cy = kNodeY + 42;
            for (int i = 0; i < 9; ++i) g.line(cx - 7 + static_cast<float>(i) * 1.6f, cy - 8 + static_cast<float>(i), cx - 7 + static_cast<float>(i) * 1.6f, cy + 8 - static_cast<float>(i), kSupply, 2.6f);
            g.line(cx + 7, cy - 8, cx + 7, cy + 8, kSupply, 2.4f);
        }
        g.text(x0 + 51, kNodeY + 33, glass ? (*v.plan.rectifier ? v.plan.rectifier : "tube") : v.live ? "silicon" : "", style(14, theme::kInk));
        if (v.live) g.text(x0 + 51, kNodeY + 51, share(r.mains), style(14, theme::kSoft));
        v.ui.zone("part.rectifier", x0, kNodeY, w, kNodeH).click = [&ui = v.ui] { ui.inside.part = ckt::kPartRectifier; ui.repaint(); };
    }
    {   // bias, below the grids it belongs to
        const float x = s.bias - 0.5f * kBiasW, top = kBiasY - kBiasH;
        const bool here = v.chosen == kPartBias, hot = v.ui.hot("part.bias");
        g.box(x, top, kBiasW, kBiasH, 6, here ? rgb(0x1a2433) : rgb(0x121a27));
        g.frame(x, top, kBiasW, kBiasH, 6, here ? theme::kGold : hot ? theme::kLine : rgb(0x2c4058));
        g.text(s.bias, top + 12, "Bias", style(14, here ? theme::kGoldText : theme::kInk));
        if (v.live) g.text(s.bias, top + 28, volts(r.bias), style(15, kBiasColour));
        v.ui.zone("part.bias", x, top, kBiasW, kBiasH).click = [&ui = v.ui] { ui.inside.part = ckt::kPartBias; ui.repaint(); };
    }
}

// what becomes of the power that the supply gives, in watts
struct Powers {
    float all, speaker, plates, screens, rest;
    explicit Powers(const AmpReading& r)
    {
        const float tubes = 0.5f * static_cast<float>(r.tubes);
        all = 1e-3f * r.supply[0].mean * (r.load[0] + r.load[1] + r.load[2] + r.load[3]);
        speaker = std::max(r.watts, 0.0f);
        plates = tubes * (r.power[0].heat + r.power[1].heat);
        screens = tubes * (r.power[0].screenHeat + r.power[1].screenHeat);
        rest = std::max(all - plates - screens - speaker, 0.0f);
    }
    float sum() const { return std::max(speaker + plates + screens + rest, 1.0f); }
};
void drawPowers(View& v)
{
    Painter& g = v.g;
    const float x = kLeft + 16, w = kWide - 32, y = 496;
    const Powers shown(v.r), now(v.now);
    g.text(x, y, "Where the power goes", style(14, theme::kGoldText, Align::Left));
    if (!v.live || shown.all < 1.0f) return;
    g.text(x + w, y, wattsOf(shown.all) + " from the supply", prose(14, theme::kSoft, Align::Right));
    const struct { const char* name; float Powers::*watts; Colour colour; } parts[] = {
        { "speaker", &Powers::speaker, rgb(0xd9a85a) }, { "heat of the plates", &Powers::plates, rgb(0xb4523a) }, { "heat of the screens", &Powers::screens, rgb(0x7d3f5c) },
        { "transformer, preamp, resistors", &Powers::rest, rgb(0x3a465c) },
    };
    float at = x, word = x;
    for (const auto& p : parts) {
        const float wide = w * now.*p.watts / now.sum();
        if (wide > 0.5f) g.box(at, y + 12, std::max(wide - 1.5f, 0.5f), 14, 2, p.colour);
        at += wide;
        g.circle(word + 5, y + 42, 4.5f, p.colour);
        const std::string t = std::string(p.name) + "  " + wattsOf(shown.*p.watts);
        g.text(word + 15, y + 42, t, prose(14, theme::kInk));
        word += 34 + g.width(std::string(p.name) + "  88 W", prose(14, theme::kInk));
    }
}

// ---------------------------------------------------------------- the part that is chosen, on the right
struct Row { std::string name, now, more; bool bad = false; };

std::string swing(const Reading& a) { return a.swing() < 0.005f ? std::string("still") : volts(a.swing()) + " p-p"; }

std::vector<Row> rowsOf(const View& v)
{
    using namespace ckt;
    const AmpReading& r = v.r;
    const int part = v.chosen;
    std::vector<Row> rows;
    if (isPreamp(part) || part == kPartStage) {
        const TubeReading& t = tubeOf(v, part);
        const bool follower = followerAt(v, part);
        rows.push_back({ "Grid", volts(t.grid.mean), swing(t.grid) });
        rows.push_back({ "Plate", volts(t.plate.mean), follower ? "from the supply" : swing(t.plate) });
        rows.push_back({ "Cathode", volts(t.cathode.mean), swing(t.cathode) });
        rows.push_back({ "Current", milli(t.current.mean), number(t.current.low) + " to " + number(t.current.high) });
        rows.push_back({ "Grid current", number(t.gridCurrent.mean, t.gridCurrent.mean < 10 ? 1 : 0) + " " + kMicro + "A", t.gridCurrent.high < 0.5f ? "none" : share(t.drawing) + " of the time" });
        const float gain = follower ? (t.grid.swing() > 2e-3f ? t.cathode.swing() / t.grid.swing() : 0.0f) : gainOf(t);
        rows.push_back({ "Gain now", gain > 0 ? "x " + number(gain, gain < 9.95f ? 2 : 0) : std::string("no signal"), follower ? "a follower" : "" });
        if (follower) rows.push_back({ "At the cathode", ohms(t.rk), "" });
        else rows.push_back({ "Plate / cathode", ohms(t.ra), ohms(t.rk) + (t.ck > 0 ? ", " + farads(t.ck) : std::string()) });
    } else if (part == kPartInverter || part == kPartDriver) {
        const TubeReading* const t = part == kPartInverter ? r.inverter : r.driver;
        const bool inv = part == kPartInverter;
        rows.push_back({ inv ? "Plate A" : "Cathode A", volts((inv ? t[0].plate : t[0].cathode).mean), swing(inv ? t[0].plate : t[0].cathode) });
        rows.push_back({ inv ? "Plate B" : "Cathode B", volts((inv ? t[1].plate : t[1].cathode).mean), swing(inv ? t[1].plate : t[1].cathode) });
        rows.push_back({ inv ? "Cathodes" : "Grid A", volts((inv ? t[0].cathode : t[0].grid).mean), swing(inv ? t[0].cathode : t[0].grid) });
        rows.push_back({ "Current A", milli(t[0].current.mean), number(t[0].current.low) + " to " + number(t[0].current.high) });
        rows.push_back({ "Current B", milli(t[1].current.mean), number(t[1].current.low) + " to " + number(t[1].current.high) });
        if (inv) rows.push_back({ "Without current", share(t[0].cut), share(t[1].cut) + " side B" });
        else rows.push_back({ "Lower supply", wholeVolts(r.followers), ohms(t[0].rk) + " each" });
    } else if (part == kPartPower) {
        const PowerReading& a = r.power[0];
        const PowerReading& b = r.power[1];
        rows.push_back({ "Grid", volts(0.5f * (a.grid.mean + b.grid.mean)), wholeVolts(a.grid.swing()) + " p-p" });
        rows.push_back({ "Plate", wholeVolts(0.5f * (a.plate.mean + b.plate.mean)), number(a.plate.low, 0) + " to " + wholeVolts(a.plate.high) });
        rows.push_back({ "Screen", wholeVolts(0.5f * (a.screen.mean + b.screen.mean)), milli(0.5f * (a.screenCurrent.mean + b.screenCurrent.mean)) });
        rows.push_back({ "Current per tube", milli(0.5f * (a.current.mean + b.current.mean)), "up to " + number(std::max(a.current.high, b.current.high), 0) });
        rows.push_back({ "Heat, plate", wattsOf(0.5f * (a.heat + b.heat)), "data sheet " + number(v.limit.plate, 0) + " W", 0.5f * (a.heat + b.heat) > v.limit.plate });
        rows.push_back({ "Heat, screen", wattsOf(0.5f * (a.screenHeat + b.screenHeat)), "data sheet " + number(v.limit.screen, v.limit.screen == 3.5f ? 1 : 0) + " W", 0.5f * (a.screenHeat + b.screenHeat) > v.limit.screen });
    } else if (part == kPartTransformer) {
        rows.push_back({ "Plate to plate", ohms(r.zpp), "at 8 " + kOhm });
        rows.push_back({ "Plate A", wholeVolts(r.power[0].plate.mean), number(r.power[0].plate.low, 0) + " to " + wholeVolts(r.power[0].plate.high) });
        rows.push_back({ "Plate B", wholeVolts(r.power[1].plate.mean), number(r.power[1].plate.low, 0) + " to " + wholeVolts(r.power[1].plate.high) });
        rows.push_back({ "Core", share(r.flux), "of its limit" });
        rows.push_back({ "Out", volts(r.speakerRms), wattsOf(std::max(r.watts, 0.0f)) });
    } else if (part == kPartSpeaker) {
        rows.push_back({ "Voltage", volts(r.speakerRms), swing(r.speaker) });
        rows.push_back({ "Power", wattsOf(std::max(r.watts, 0.0f)), "takes up" });
        rows.push_back({ "Travel of the cone", number(r.travel, 1) + " mm", v.ui.s.value(kSpeakerDrive) > 0.05f ? "drive " + v.ui.s.text(kSpeakerDrive) : std::string("drive off") });
        rows.push_back({ "Voice coil", "+" + number(r.coilHeat, 0) + " K", "above the room" });
    } else if (part == kPartFeedback) {
        rows.push_back({ "At the speaker", volts(r.speakerRms), swing(r.speaker) });
        rows.push_back({ "At the inverter", volts(r.feedback.swing()), "peak to peak" });
        rows.push_back({ "Through", ohms(r.feedbackOhms), r.speaker.swing() > 0.05f ? share(r.feedback.swing() / r.speaker.swing()) + " arrive" : std::string() });
    } else if (isSupply(part)) {
        const int n = part - kPartPlates;
        rows.push_back({ "Voltage", volts(r.supply[n].mean), r.restKnown ? "at rest " + wholeVolts(r.restSupply[n]) : std::string() });
        rows.push_back({ "Ripple", volts(r.supply[n].swing()), "peak to peak" });
        if (n < 4) rows.push_back({ "Current drawn", milli(r.load[n]), r.restKnown ? "at rest " + number(r.restLoad[n]) : std::string() });
        rows.push_back({ "Filter capacitor", farads(r.filter[n]), number(0.5f * r.filter[n] * r.supply[n].mean * r.supply[n].mean, 1) + " J inside" });
        rows.push_back({ n == 0 ? "Behind" : n == 1 ? "Behind the choke" : "Behind", n == 0 ? "the rectifier" : n == 1 ? number(r.choke, 0) + " H" : ohms(r.feed[n]), n == 1 ? ohms(r.feed[1]) : std::string() });
    } else if (part == kPartBias) {
        rows.push_back({ "Bias", volts(r.bias), "BIAS " + v.ui.s.text(kBias) });
        rows.push_back({ "Grid A", volts(r.power[0].grid.mean), wholeVolts(r.power[0].grid.high) + " at the top" });
        rows.push_back({ "Grid B", volts(r.power[1].grid.mean), wholeVolts(r.power[1].grid.high) + " at the top" });
        rows.push_back({ "At rest", milli(r.restCurrent), wattsOf(r.restHeat) + ", " + share(r.restHeat / v.limit.plate) });
    } else {
        rows.push_back({ "Kind", r.rectifier == 0 ? "tube" : "silicon", r.rectifier == 0 ? v.plan.rectifier : "" });
        rows.push_back({ "Mains", share(r.mains), "VARIAC " + v.ui.s.text(kVariac) });
        rows.push_back({ "Gives", milli(r.load[0] + r.load[1] + r.load[2] + r.load[3]), wattsOf(1e-3f * r.supply[0].mean * (r.load[0] + r.load[1] + r.load[2] + r.load[3])) });
        rows.push_back({ "Voltage behind", wholeVolts(r.supply[0].mean), r.restKnown ? "at rest " + wholeVolts(r.restSupply[0]) : std::string() });
    }
    return rows;
}

// one or two sentences about this moment
std::string storyOf(const View& v)
{
    using namespace ckt;
    const AmpReading& r = v.r;
    const int part = v.chosen;
    const bool signal = r.speaker.swing() > 0.05f;
    if (isPreamp(part) || part == kPartStage) {
        const TubeReading& t = tubeOf(v, part);
        if (resting(v, part)) return "The overdrive channel is off: the signal goes from the 2nd stage straight to the master.";
        const bool cut = t.cut > 0.01f, draws = t.gridCurrent.high > 2.0f && t.drawing > 0.01f;
        if (followerAt(v, part)) {
            if (cut) return "Cut off for " + share(t.cut) + " of the time: the tone stack asks for more current than it can take back on the way down.";
            if (t.gridCurrent.high > 20.0f) return "Its grid draws up to " + number(t.gridCurrent.high, 0) + " " + kMicro + "A from the stage in front of it on the peaks. That rounds them off: the soft start of the overdrive in this kind of amp.";
            return "Gives the voltage of the stage in front of it on unchanged, but from a low resistance, so that the tone stack does not load that stage.";
        }
        const std::string cold = t.grid.mean < -0.25f && part != 0 ? " Grid current has charged the capacitor in front of it: it works " + volts(-t.grid.mean) + " colder." : std::string();
        if (cut && draws) return "Overdriven on both sides: grid current rounds one half of the wave, and the tube runs out of current for " + share(t.cut) + " of the time in the other." + cold;
        if (draws) return std::string(t.grid.high > t.cathode.mean ? "Driven so hard that the grid goes above the cathode and draws current, "
                                                                   : "On the peaks the grid comes so close to the cathode that it draws current, ") + share(t.drawing) + " of the time. That rounds one half of the wave." + cold;
        if (cut) return "Runs out of current for " + share(t.cut) + " of the time: one half of the wave is cut flat." + cold;
        if (t.grid.swing() > 0.002f) return "Clean: the grid stays " + volts(t.cathode.mean) + " below the cathode, moves by " + volts(t.grid.swing()) + ", and the current never stops.";
        return "At rest. The current through " + ohms(t.rk) + " lifts the cathode by " + volts(t.cathode.mean) + ": seen from there the grid is negative. That is its bias.";
    }
    switch (part) {
    case kPartInverter:
        if (r.inverter[0].cut > 0.01f || r.inverter[1].cut > 0.01f) return "Clips: one half takes the whole current of the common tail while the other has none, in turns.";
        if (r.inverter[0].grid.swing() > 0.05f) return "Makes two signals out of one, each the mirror of the other, one for either side of the power amp. What comes back from the speaker is subtracted here.";
        return "At rest. Two halves share one tail of " + ohms(r.inverter[0].rk) + ": what one takes more, the other gets less.";
    case kPartDriver: return "Cathode followers right at the grids of the power tubes. They can deliver the grid current, so no capacitor charges up and the bias stands still, however hard one plays.";
    case kPartPower: {
        const float heat = 0.5f * (r.power[0].heat + r.power[1].heat), cut = 0.5f * (r.power[0].cut + r.power[1].cut);
        const float slip = r.hasDriver ? 0.0f : std::min(r.power[0].grid.mean, r.power[1].grid.mean) - r.bias;
        if (heat > 1.05f * v.limit.plate) return "The plates get " + wattsOf(heat) + ", more than the " + number(v.limit.plate, 0) + " W of the data sheet. A real tube would glow red now and not live long; here it only plays.";
        if (clippingOf(v, part) > 0.3f && slip < -2.0f) return "At their limit: the grids draw current, which charges the coupling capacitors. The tubes slip " + volts(-slip) + " colder and recover when you play softer.";
        if (clippingOf(v, part) > 0.3f) return "At their limit: the plates come down to " + wholeVolts(std::min(r.power[0].plate.low, r.power[1].plate.low)) + ", further they cannot go.";
        if (cut > 0.03f) return "Class AB: the two sides take turns. Each is without current for " + share(cut) + " of the time while the other one works.";
        if (signal) return "Both sides conduct all the time: they still work in class A.";
        return "At rest. Each tube idles at " + milli(r.restCurrent) + ", " + share(r.restHeat / v.limit.plate) + " of the heat its data sheet allows.";
    }
    case kPartTransformer:
        if (r.flux > 0.6f) return "Low notes bring the core close to its magnetic limit: it needs more current, and the lows get rounder.";
        return "Turns the high voltage of the plates into the current a speaker needs. The deeper a note and the louder, the more its core is magnetised.";
    case kPartSpeaker:
        if (r.coilHeat > 15.0f) return "The voice coil is " + number(r.coilHeat, 0) + " K warmer: its resistance rises by " + share(0.0039f * r.coilHeat) + ", and the speaker takes up less power.";
        return "Its impedance is not 8 " + kOhm + " all the way: at its resonance and in the treble it is several times that. The power amp feels it, and so does the feedback.";
    case kPartFeedback: return "A part of the voltage at the speaker is subtracted at the inverter. That tightens the sound. " + std::string(v.plan.inverterKnobs.empty() ? "PRESENCE takes the highs out of it, so they come through louder."
                                                                                                                     : "PRESENCE of this amp sits elsewhere, between the plates of the inverter.");
    case kPartPlates:
        if (sagOf(r, 0) < -3.0f) return "Sagging by " + wholeVolts(-sagOf(r, 0)) + ": hard notes draw more than the rectifier refills at once. The amp gives way under the attack and blooms after it.";
        return "The reservoir of the amp. It is refilled 100 times a second and emptied in between: that is the ripple.";
    case kPartScreens: return "The screens decide how much current the power tubes can give. When this voltage drops, the amp gets softer, even if the plates have enough.";
    case kPartInverterSupply: return "Every resistor and capacitor further on makes the voltage lower and quieter, and slower to follow.";
    case kPartPreampSupply: return "Follows the sag of the power amp late and only a little. The preamp gets slightly less when you play hard.";
    case kPartInputSupply: return "One more filter for the most sensitive place: what hums here is amplified by all stages behind it.";
    case kPartBias: {
        const float slip = r.hasDriver ? 0.0f : std::min(r.power[0].grid.mean, r.power[1].grid.mean) - r.bias;
        if (slip < -2.0f) return "The grids average " + volts(slip) + " more than the bias supply gives: grid current has charged the coupling capacitors. That is the squash of a cranked amp.";
        return "A fixed negative voltage at the grids of the power tubes. Less of it lets more current flow at rest: warmer, but hotter.";
    }
    default:
        return r.rectifier == 0 ? "A tube has resistance of its own: the more current the amp draws, the more voltage stays behind in it. That is where much of the sag comes from."
                                : "Silicon diodes lose hardly any voltage, whatever the amp draws. It stays tight and loud.";
    }
}

struct Traces { const char* first; const char* second; const char* unit1; const char* unit2; bool same; };   // same: one scale for both
Traces tracesOf(const View& v, int part)
{
    using namespace ckt;
    if (isPreamp(part) || part == kPartStage) return { followerAt(v, part) ? "cathode" : "plate", "grid", "V", "V", false };
    switch (part) {
    case kPartInverter: return { "plate A", "plate B", "V", "V", true };
    case kPartDriver: return { "cathode A", "cathode B", "V", "V", true };
    case kPartPower: return { "side A", "side B", "mA", "mA", true };
    case kPartTransformer: return { "plate A", "plate B", "V", "V", true };
    case kPartSpeaker: return { "voltage", "cone", "V", "mm", false };
    case kPartFeedback: return { "speaker", "inverter", "V", "V", false };
    case kPartInputSupply: return { "voltage", "in front", "V", "V", false };
    case kPartBias: return { "grid A", "grid B", "V", "V", true };
    default: return { "voltage", "current", "V", "mA", false };
    }
}

void drawScope(View& v, float x, float y, float w, float h)
{
    Painter& g = v.g;
    const AmpReading& r = v.r;
    g.screen(x, y, w, h);
    for (int i = 1; i < 6; ++i) g.line(x + w * static_cast<float>(i) / 6, y + 2, x + w * static_cast<float>(i) / 6, y + h - 2, rgb(0x8ff0d2, 0.10f));
    for (int i = 1; i < 4; ++i) g.line(x + 2, y + h * static_cast<float>(i) / 4, x + w - 2, y + h * static_cast<float>(i) / 4, rgb(0x8ff0d2, i == 2 ? 0.22f : 0.10f));
    const Traces t = tracesOf(v, v.chosen);
    // the grid stands first in the values of a tube
    const bool turned = isPreamp(v.chosen) || v.chosen == ckt::kPartStage;
    const Colour one = kSignal, two = turned ? rgb(0x8ff0d2) : rgb(0x7ec3ff);
    if (v.live && r.part == v.chosen && v.now.part == v.chosen) {
        struct Ends { float low[2] = { 1e9f, 1e9f }, high[2] = { -1e9f, -1e9f }; };
        const auto endsOf = [&](const AmpReading& q) {
            Ends e;
            for (int k = 0; k < 2; ++k) {
                const auto [least, most] = std::minmax_element(q.scope[turned ? 1 - k : k], q.scope[turned ? 1 - k : k] + AmpReading::kPoints);
                e.low[k] = *least; e.high[k] = *most;
            }
            if (t.same) e.low[0] = e.low[1] = std::min(e.low[0], e.low[1]), e.high[0] = e.high[1] = std::max(e.high[0], e.high[1]);
            return e;
        };
        const Ends e = endsOf(v.now), shown = endsOf(r);
        const auto draw = [&](const float* q, int k, Colour c, float least) {
            const float middle = 0.5f * (e.low[k] + e.high[k]), half = std::max(0.5f * (e.high[k] - e.low[k]), least);
            std::vector<float> p;
            const int n = static_cast<int>(w);
            for (int i = 0; i <= n; ++i) {
                p.push_back(x + static_cast<float>(i));
                p.push_back(y + 0.5f * h - (0.5f * h - 23) * (q[i * (AmpReading::kPoints - 1) / n] - middle) / half);
            }
            g.push();
            g.clip(x + 1, y + 1, w - 2, h - 2);
            g.polyline(p, c, 1.8f);
            g.pop();
        };
        draw(v.now.scope[turned ? 0 : 1], 1, fade(two, 0.85f), turned ? 0.01f : 0.2f);
        draw(v.now.scope[turned ? 1 : 0], 0, one, 0.2f);
        Style st = style(13, one, Align::Left);
        g.text(x + 7, y + 10, std::string(t.first) + "  " + between(shown.low[0], shown.high[0], t.unit1), st);
        st.colour = two;
        g.text(x + 7, y + h - 10, std::string(t.second) + "  " + between(shown.low[1], shown.high[1], t.unit2), st);
        g.text(x + w - 7, y + h - 10, number(1e3f * r.scopeTime, 0) + " ms", style(13, theme::kSoft, Align::Right));
    }
}

void drawPart(View& v)
{
    Painter& g = v.g;
    Ui& ui = v.ui;
    constexpr float x = 884, y = 10, w = 302, h = 548, in = 16;
    panel(ui, x, y, w, h, rgb(0x0e141f));
    const std::string tubeName = isPreamp(v.chosen) || v.chosen == ckt::kPartStage ? stageOf(v, v.chosen).tube
                               : v.chosen == ckt::kPartInverter ? v.plan.inverter.tube : v.chosen == ckt::kPartDriver ? v.plan.driver.tube
                               : v.chosen == ckt::kPartPower ? std::string(v.plan.power) + (*v.plan.power ? "  " : "") + v.amp.tubes.name : std::string();
    g.text(x + in, y + 21, nameOf(v, v.chosen), style(19, theme::kGoldText, Align::Left));
    if (!tubeName.empty()) g.text(x + w - in, y + 22, tubeName, style(14, theme::kSoft, Align::Right));
    if (!v.live) {
        if (ui.inside.missed) g.paragraph(x + in, y + 60, w - 2 * in, 20, ui.inside.linked
            ? "The amp stands still: your host is not running the plugin right now. Start playback or arm the track, and the values appear."
            : "This host runs the plugin and its window apart from each other, so the window cannot look into the amp. The sound is not affected.",
            prose(15, theme::kInk));
        return;
    }
    float at = y + 48;
    for (const Row& r : rowsOf(v)) {
        g.text(x + in, at, r.name, prose(14, theme::kSoft));
        g.text(x + 192, at, r.now, style(14.5f, r.bad ? rgb(0xff9a78) : theme::kInk, Align::Right));
        const Style st = prose(13, theme::kSoft, Align::Right);
        g.text(x + w - in, at, g.fit(r.more, st, 90), st);
        at += 21;
    }
    at = std::max(at, y + 48 + 6 * 21.0f) + 2;
    drawScope(v, x + in, at - 8, w - 2 * in, 122);
    at += 128;
    const int lines = g.paragraph(x + in, at, w - 2 * in, 18, storyOf(v), prose(14, theme::kInk));
    at += 18.0f * static_cast<float>(std::max(lines, 4)) + 2;
    g.line(x + in, at - 8, x + w - in, at - 8, theme::kEdge);
    const std::vector<Link> links = linksOf(v, v.chosen);
    int row = 0;
    for (const Link& l : links) {
        if (at + 30 > y + h) break;
        const std::string zone = "link." + std::to_string(row++);
        const bool hot = ui.hot(zone);
        if (hot) g.box(x + 6, at - 4, w - 12, 37, 5, rgb(0xffffff, 0.06f));
        const Colour c = l.here ? kBack : kSignal;
        g.icon(l.here ? Icon::Left : Icon::Right, x + in + 5, at + 14, 15, c);
        g.text(x + in + 18, at + 6, (l.here ? "from  " : "to  ") + nameOf(v, l.part), style(14, hot ? theme::kGoldText : theme::kInk, Align::Left));
        const Style st = prose(14, theme::kSoft);
        g.text(x + in + 18, at + 23, g.fit(l.text, st, w - 2 * in - 18), st);
        const int part = l.part;
        ui.zone(zone, x + 6, at - 4, w - 12, 37).click = [&ui, part] { ui.inside.part = part; ui.repaint(); };
        at += 38;
    }
}

// in a few words: which parts are at their limit
std::string headline(const View& v)
{
    using namespace ckt;
    if (!v.live) return "";
    std::vector<std::string> all;
    for (int p = 0; p < v.r.preamp; ++p)
        if (clippingOf(v, p) > 0.2f) all.push_back(v.plan.preamp[static_cast<size_t>(p)].role);
    if (v.r.hasStage && clippingOf(v, kPartStage) > 0.2f) all.push_back(v.plan.stage.role);
    if (clippingOf(v, kPartInverter) > 0.2f) all.push_back("inverter");
    if (clippingOf(v, kPartPower) > 0.2f) all.push_back("power tubes");
    if (all.empty()) return v.r.speaker.swing() > 0.05f ? "All stages are clean" : "The amp is at rest";
    std::string t = "Overdriven now:  ";
    for (size_t i = 0; i < all.size(); ++i) t += (i ? ", " : "") + all[i];
    return t;
}

// what is measured, value by value, in the pictures a and b. The rest is taken as it is
template <class F> void each(TubeReading& a, const TubeReading& b, const F& f)
{
    f(a.grid, b.grid); f(a.plate, b.plate); f(a.cathode, b.cathode); f(a.current, b.current); f(a.gridCurrent, b.gridCurrent);
    f(a.cut, b.cut); f(a.drawing, b.drawing);
}
template <class F> void each(PowerReading& a, const PowerReading& b, const F& f)
{
    f(a.grid, b.grid); f(a.plate, b.plate); f(a.screen, b.screen); f(a.current, b.current); f(a.screenCurrent, b.screenCurrent); f(a.gridCurrent, b.gridCurrent);
    f(a.cut, b.cut); f(a.heat, b.heat); f(a.screenHeat, b.screenHeat);
}
template <class F> void each(AmpReading& a, const AmpReading& b, const F& f)
{
    for (int q = 0; q < AmpReading::kPreamp; ++q) each(a.tube[q], b.tube[q], f);
    each(a.stage, b.stage, f);
    for (int q = 0; q < 2; ++q) { each(a.inverter[q], b.inverter[q], f); each(a.driver[q], b.driver[q], f); each(a.power[q], b.power[q], f); }
    for (int q = 0; q < 5; ++q) f(a.supply[q], b.supply[q]);
    for (int q = 0; q < 4; ++q) f(a.load[q], b.load[q]);
    f(a.feedback, b.feedback); f(a.speaker, b.speaker); f(a.speakerRms, b.speakerRms); f(a.watts, b.watts);
}
// From the picture before: the mean values follow slowly, the ends quickly outwards and slowly back. That moves smoothly
struct Follow {
    static constexpr float k = 0.22f;
    void operator()(Reading& n, const Reading& before) const
    {
        n.mean = before.mean + k * (n.mean - before.mean);
        n.low = n.low < before.low ? n.low : before.low + 0.5f * k * (n.low - before.low);
        n.high = n.high > before.high ? n.high : before.high + 0.5f * k * (n.high - before.high);
    }
    void operator()(float& n, float before) const { n = before + k * (n - before); }
};
// All pictures since the last numbers: their mean, the lowest and the highest value
struct Gather {
    float old;   // the share of those before
    void operator()(Reading& n, const Reading& before) const
    {
        n = { n.mean + old * (before.mean - n.mean), std::min(n.low, before.low), std::max(n.high, before.high) };
    }
    void operator()(float& n, float before) const { n += old * (before - n); }
};

} // namespace

// a new picture from the amp, about 30 times a second. What moves goes along with each of them, the numbers wait
void Ui::lookInside()
{
    Inside& i = inside;
    if (i.amp == 1 && !s.on(kAmpBOn)) i.amp = 0;
    const int number = host.lookInside(i.amp, i.part, i.fresh);
    const double t = host.now();
    i.linked = number >= 0;
    if (number > 0 && number != i.number) {
        const bool other = !i.live || i.now.model != i.fresh.model || i.shownAmp != i.amp;
        const float travel = other ? 0.0f : i.now.travel, flux = other ? 0.0f : i.now.flux;
        AmpReading next = i.fresh;
        if (!other) each(next, i.now, Follow {});
        i.now = next;
        i.now.travel = std::max(i.fresh.travel, travel + Follow::k * (i.fresh.travel - travel));
        i.now.flux = std::max(i.fresh.flux, flux + Follow::k * (i.fresh.flux - flux));

        if (other) i.pictures = 0;
        next = i.fresh;
        if (i.pictures > 0) {
            each(next, i.gathered, Gather { static_cast<float>(i.pictures) / static_cast<float>(i.pictures + 1) });
            next.travel = std::max(next.travel, i.gathered.travel);
            next.flux = std::max(next.flux, i.gathered.flux);
        }
        i.gathered = next;
        ++i.pictures;
        const int rate = s.insideRate();
        if (rate >= UserSettings::kInsideFastest) {
            i.shown = i.now;
            i.pictures = 0;
        } else if (other || i.shown.part != i.fresh.part || t - i.numbersAt >= 1.0 / rate - 0.01) {   // another part: its wave has numbers, too
            i.shown = i.gathered;
            i.numbersAt = t;
            i.pictures = 0;
        }
        i.shownAmp = i.amp;
        i.number = number;
        i.at = t;
        i.live = true;
        i.missed = false;
        wanted_ = true;
    } else if (!i.missed && t - i.at > 1.0) {   // nothing comes any more
        i.live = false;
        i.missed = true;
        wanted_ = true;
    }
}

void drawInsidePage(Ui& ui)
{
    if (ui.inside.live && std::exchange(ui.inside.drawnNumber, ui.inside.number) != ui.inside.number) ++ui.inside.drawn;
    using namespace ckt;
    Painter& g = ui.g;
    Session& s = ui.s;
    Ui::Inside& in = ui.inside;
    const int wanted = s.choice(in.amp == 1 && s.on(kAmpBOn) ? kAmpBModel : kAmpModel);
    const int model = in.live && in.shown.model >= 0 ? in.shown.model : wanted;
    const Plan& plan = planOf(model);
    // an amp has not all the parts of the one before
    if (isPreamp(in.part) && in.part >= static_cast<int>(plan.preamp.size())) in.part = static_cast<int>(plan.preamp.size()) - 1;
    if (in.part == kPartStage && plan.stage.role == nullptr) in.part = kPartInverter;
    if (in.part == kPartDriver && plan.driver.role == nullptr) in.part = kPartInverter;
    if (in.part == kPartInputSupply && model != 2 && model != 5) in.part = kPartPreampSupply;
    const AmpDevice& amp = amps()[static_cast<size_t>(model)];
    AmpReading empty;
    if (!in.live) {   // the drawing without values
        empty.preamp = static_cast<int>(plan.preamp.size());
        empty.hasStage = plan.stage.role != nullptr;
        empty.hasDriver = plan.driver.role != nullptr;
        empty.model = model;
    }
    View v { ui, g, in.live ? in.shown : empty, in.live ? in.now : empty, plan, model, in.live, in.part, amp, limitOf(amp.tubes.name) };

    g.gradient(0, 0, kWidth, kPageH, 0, rgb(0x0f1622), rgb(0x0a0e16));
    // title
    g.text(24, 24, "INSIDE THE AMP", style(15, theme::kGoldText, Align::Left));
    const bool dual = s.on(kAmpBOn);
    if (dual) {
        choices(ui, "inside.amp", 170, 8, 296, 32, { { kAmpLabels[s.choice(kAmpModel)], 0 }, { kAmpLabels[s.choice(kAmpBModel)], 1 } }, in.amp,
                [&ui](int k) { ui.inside.amp = k; ui.repaint(); }, 14);
    } else {
        g.text(170, 24, kAmpLabels[model], style(18, theme::kInk, Align::Left));
    }
    {   // how often the numbers change
        constexpr float w = 176;
        g.text(kLeft + kWide - w - 12, 24, "New values per second", prose(14, theme::kSoft, Align::Right));
        choices(ui, "inside.rate", kLeft + kWide - w, 8, w, 32, { { "1", 1 }, { "2", 2 }, { "5", 5 }, { "30", UserSettings::kInsideFastest } }, s.insideRate(),
                [&s](int perSecond) { s.setInsideRate(perSecond); }, 14);
    }

    g.box(kLeft, kTop, kWide, kHigh, 8, rgb(0x0c121c));
    g.frame(kLeft, kTop, kWide, kHigh, 8, rgb(0x232b3a));
    for (float x = kLeft + 28; x < kLeft + kWide; x += 28) g.line(x, kTop + 1, x, kTop + kHigh - 1, rgb(0x7ec3ff, 0.035f));
    for (float y = kTop + 28; y < kTop + kHigh; y += 28) g.line(kLeft + 1, y, kLeft + kWide - 1, y, rgb(0x7ec3ff, 0.035f));

    // a column for every part on the way of the signal
    std::vector<Column> at;
    at.push_back({ -1, 0, 66 });
    for (int p = 0; p < static_cast<int>(plan.preamp.size()); ++p) at.push_back({ p, 0, 1 });
    if (plan.stage.role) at.push_back({ kPartStage, 0, 1 });
    at.push_back({ kPartInverter, 0, 1 });
    if (plan.driver.role) at.push_back({ kPartDriver, 0, 1 });
    at.push_back({ kPartPower, 0, 100 });
    at.push_back({ kPartTransformer, 0, 90 });
    at.push_back({ kPartSpeaker, 0, 88 });
    // between them there is room for the knobs
    const auto gap = [&](const Column& c) {
        const std::vector<int>* k = nullptr;
        if (c.part >= 0 && c.part < static_cast<int>(plan.knobs.size())) k = &plan.knobs[static_cast<size_t>(c.part)];
        if (c.part == kPartStage) k = &plan.stageKnobs;
        if (c.part == kPartInverter) k = &plan.inverterKnobs;
        return k != nullptr && !k->empty() ? 30.0f : 4.0f;
    };
    float room = kWide - 16, tubes = 0;
    for (const Column& c : at) { room -= gap(c); if (c.w > 1) room -= c.w; else ++tubes; }
    // in front of the power tubes there is room for the way of the bias, and the supplies of the two parts stand a step apart
    const size_t last = at.size() - 4;          // inverter or drivers
    const float least = plan.driver.role ? 12.0f : 0.0f, step = plan.driver.role ? 0.0f : kNodeStep - 50 - gap(at[last]);
    float wide = std::min((room - std::max(step, 0.0f)) / (tubes - (step > 0.0f ? 0.5f : 0.0f)), 112.0f);
    const float more = std::max(step - 0.5f * wide, least);
    wide = std::min((room - more) / tubes, wide);
    float x = kLeft + 8 + 0.5f * std::max(room - more - wide * tubes, 0.0f);
    for (size_t k = 0; k < at.size(); ++k) {
        Column& c = at[k];
        if (c.w <= 1) c.w = wide;
        c.x = x + 0.5f * c.w;
        x += c.w + gap(c) + (k == last ? more : 0.0f);
    }
    // which parts are at their limit: beside the feedback, which ends at the inverter
    const float inverter = std::find_if(at.begin(), at.end(), [](const Column& c) { return c.part == kPartInverter; })->x;
    const std::string line = headline(v);
    const Style small = prose(15, line.compare(0, 4, "Over") == 0 ? rgb(0xff9a78) : theme::kSoft);
    g.text(kLeft + 16, kBackY, g.fit(line, small, inverter - kLeft - 40), small);
    drawColumns(v, at);
    drawSupply(v, at);
    drawPowers(v);
    drawPart(v);
}

} // namespace bf::ui
