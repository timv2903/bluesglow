// Bluesglow – page AMP: the front of the amp with its own controls, and the drawers below it
#include "Controls.hpp"

#include <algorithm>
#include <cmath>

namespace bf::ui {

void drawAmpFront(Ui& ui, int model, bool live)
{
    Painter& g = ui.g;
    const AmpDevice& a = amps()[static_cast<size_t>(model)];
    const Colour ink = a.lightPanel ? rgb(0x1b1a17) : theme::kPaper, added = a.lightPanel ? rgb(0x123f8f) : rgb(0xa9c6ff);
    const bool passive = ui.passive;
    ui.passive = passive || !live;

    if (live) g.picture(a.picture, 0, 0, 1200, 570);
    else g.picture((std::string(a.picture) + "-small").c_str(), 0, 0, 1200, 570);

    for (const AmpDevice::Switch& w : a.switches) {
        Lever l;
        l.ink = w.original ? ink : added;
        l.label = w.label;
        lever(ui, w.param, w.x, a.panelY, l);
    }
    for (const AmpDevice::Group& group : a.groups) {
        const Colour c = group.original ? ink : added;
        if (live) {   // its name with a line to either side, if there is room for that
            const float x0 = group.knobs.front().x - 32, x1 = group.knobs.back().x + 32, mid = 0.5f * (x0 + x1), y = a.panelY - 67;
            Style st = style(13, c);
            st.spacing = 0.07f;
            const float half = 0.5f * g.width(group.label, st) + 7;
            if (x1 - x0 > 2 * half + 12) {
                g.line(x0, y, mid - half, y, fade(c, 0.55f));
                g.line(mid + half, y, x1, y, fade(c, 0.55f));
            }
            g.text(mid, y, group.label, st);
        }
        for (const AmpDevice::Control& q : group.knobs) {
            Knob k;
            k.look = a.knob;
            k.size = a.knobSize;
            k.scaleRadius = a.scaleRadius;
            k.ink = c;
            k.label = q.label;
            k.labelY = 60;
            knob(ui, q.param, q.x, a.panelY, k);
        }
    }

    // pilot lamp
    const Colour jewel = rgb(a.lampColour);
    g.light(a.lampX, a.panelY, 34, 34, fade(jewel, 0.55f));
    g.circle(a.lampX, a.panelY, 13, rgb(0x15161a));
    g.circle(a.lampX, a.panelY, 11.5f, nvgLerpRGBA(jewel, rgb(0x000000), 0.25f));
    g.light(a.lampX - 2, a.panelY - 3, 11, 11, jewel, false);
    g.light(a.lampX - 2.5f, a.panelY - 3.5f, 6, 6, rgb(0xffffff, 0.95f), false);
    if (live) g.text(a.lampX, a.panelY + 60, "ON", style(14.5f, ink));

    const float h = a.logo.w * 1.2f / 4.4f;
    g.picture(a.logo.engraved ? "logo-engraved" : "logo", a.logo.x - 0.5f * a.logo.w, a.logo.y - 0.5f * h, a.logo.w, h);

    // light of the tubes through the cloth
    if (live && ui.glow() > 0.0f) {
        const float current = ui.tubeLight(), glow = ui.glow() * a.clothLight;
        const Box& c = a.cloth;
        g.push();
        g.clip(c.x, c.y, c.w, c.h);
        for (int i = 0; i < a.tubes.number; ++i) {
            const float x = c.x + c.w * (0.5f + 0.13f * (static_cast<float>(i) - 0.5f * static_cast<float>(a.tubes.number - 1)));
            const float y = c.y + 0.45f * c.h;
            g.light(x, y, 0.075f * c.w, 0.50f * c.h, rgb(0xff6a10, 0.26f * glow));
            g.light(x, y - 0.02f * c.h, 0.12f * c.w, 0.70f * c.h, rgb(0x2050ff, 0.42f * glow * current));
        }
        g.pop();
    }
    ui.passive = passive;
}

void drawAmpThumb(Ui& ui, int model, float x, float y, float w, float h)
{
    Painter& g = ui.g;
    const float z = std::max(w / 1200.0f, h / 570.0f);
    g.push();
    g.clip(x, y, w, h);
    g.move(x + 0.5f * (w - 1200.0f * z), y + 0.5f * (h - 570.0f * z));
    g.zoom(z);
    drawAmpFront(ui, model, false);
    g.pop();
}

void drawAmpPage(Ui& ui) { drawAmpFront(ui, ui.s.choice(kAmpModel), true); }

// ---------------------------------------------------------------- drawers
namespace {

void springs(Ui& ui)
{
    Painter& g = ui.g;
    groupTitle(ui, 28, 26, "SPRINGS");
    g.text(114, 27, "the spring tank of the reverb", prose(15.5f, theme::kSoft));
    static const struct { const char* name; const char* text; const char* picture; float w; } kTanks[] = {
        { "2 LONG", "As in the American combos: long, open", "tank-2-long", 324 },
        { "3 LONG", "Denser, even tail", "tank-3-long", 324 },
        { "3 SHORT", "Short tank: quicker, tighter", "tank-3-short", 224 },
    };
    static_assert(sizeof(kTanks) / sizeof(kTanks[0]) == sizeof(kSpringTankLabels) / sizeof(kSpringTankLabels[0]), "a picture for every tank");
    for (int i = 0; i < 3; ++i) {
        const auto& t = kTanks[i];
        const float x = 28.0f + 376.0f * static_cast<float>(i);
        const std::string name = "spring_tank=" + std::to_string(i);
        const bool on = ui.s.choice(kSpringTank) == i;
        g.box(x, 50, 360, 168, 8, rgb(0x0c111a));
        g.picture(t.picture, x + 180 - 0.5f * t.w, 64, t.w, 88);
        g.text(x + 180, 172, t.name, style(17, theme::kGoldText));
        g.text(x + 180, 196, t.text, prose(15, theme::kSoft, Align::Centre));
        g.frame(x, 50, 360, 168, 8, on ? theme::kGold : ui.hot(name) ? rgb(0x8a94aa) : theme::kEdge, on ? 2.0f : 1.0f);
        ui.zone(name, x, 50, 360, 168).click = [&ui, i] { ui.s.set(kSpringTank, static_cast<float>(i)); };
    }
}

void powerAndTubes(Ui& ui)
{
    Painter& g = ui.g;
    const AmpDevice& a = amps()[static_cast<size_t>(ui.s.choice(kAmpModel))];
    groupTitle(ui, 28, 26, "POWER & TUBES");
    // rectifier
    const int r = ui.s.choice(kRectifier);
    const bool tubeRectifier = r == 1 || (r == 0 && *a.tubes.rectifier);
    if (tubeRectifier) {
        tube(ui, "tube-rectifier", 73, 38, 0.76f, -1.0f);
    } else {
        for (int i = 0; i < 2; ++i) {
            const float x = 90.0f + 50.0f * static_cast<float>(i);
            g.line(x, 54, x, 178, rgb(0xb9bec8), 3);
            g.box(x - 10, 92, 20, 48, 4, rgb(0x23262d));
            g.box(x - 10, 98, 20, 7, 0, rgb(0xd8dbe2));
            g.box(x - 9, 93, 5, 46, 3, rgb(0xffffff, 0.13f));
        }
    }
    g.text(115, 222, tubeRectifier ? (*a.tubes.rectifier ? a.tubes.rectifier : "GZ34") : "SILICON DIODES", style(15.5f, theme::kInk));
    // power tubes
    const float z = 0.76f * a.tubes.size, first = 360.0f - 46.0f * static_cast<float>(a.tubes.number);
    for (int i = 0; i < a.tubes.number; ++i)
        tube(ui, a.tubes.picture, first + 92.0f * static_cast<float>(i) + 0.5f * (92.0f - 110.0f * z), 38.0f + (1.0f - a.tubes.size) * 0.76f * 224.0f, z,    // all of them stand on one line
              ui.tubeLight());
    g.text(360, 222, std::to_string(a.tubes.number) + " \xC3\x97 " + a.tubes.name, style(15.5f, theme::kInk));

    g.text(690, 54, "RECTIFIER", style(14.5f, theme::kInk));
    choices(ui, kRectifier, 588, 70, 204, 34, { { "STOCK", 0 }, { "TUBE", 1 }, { "SILICON", 2 } }, 14);
    g.text(690, 124, "STOCK = as in the original", prose(14.5f, theme::kSoft, Align::Centre));
    Knob k;
    k.size = 1.05f;
    k.ink = theme::kInk;
    knob(ui, kVariac, 872, 88, k);
    knob(ui, kBias, 990, 88, k);
    k.label = "TUBE AGE";
    knob(ui, kTubeAge, 1108, 88, k);
    g.text(588, 188, "The blue glow follows the current that the simulation calculates.", prose(15.5f, theme::kSoft));
    g.text(588, 208, "Settings: subtle, strong or off.", prose(15.5f, theme::kSoft));
}

void dualAmp(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const bool on = s.on(kAmpBOn);
    groupTitle(ui, 28, 26, "DUAL AMP");
    onOff(ui, kAmpBOn, 124, 15);
    const int b = s.choice(kAmpBModel);
    for (int k = 0; k < 2; ++k) {
        const float x = k ? 268 : 28;
        const int m = k ? b : s.choice(kAmpModel);
        g.push();
        if (k && !on) g.opacity(0.5f);
        g.box(x, 50, 228, 168, 8, rgb(0x0c111a));
        drawAmpThumb(ui, m, x + 1, 51, 226, 107);
        g.frame(x, 50, 228, 168, 8, theme::kEdge);
        numberedDot(ui, x + 21, 71, 13, k ? "B" : "A", k ? theme::kMic2 : theme::kMic1);
        g.text(x + 114, 188, kAmpLabels[m], style(17, theme::kGoldText));
        if (k) {
            Button arrow;
            arrow.plain = true;
            arrow.textSize = 24;
            arrow.ink = theme::kGold;
            const auto step = [&s, b](int d) { s.set(kAmpBModel, static_cast<float>((b + d + kNumAmps) % kNumAmps)); };
            ui.zone("ampb_model", x, 50, 228, 168).steps = step;
            arrow.icon = static_cast<int>(Icon::Left);
            button(ui, "ampb_model.previous", x + 4, 170, 36, 36, "", [step] { step(-1); }, arrow);
            arrow.icon = static_cast<int>(Icon::Right);
            button(ui, "ampb_model.next", x + 188, 170, 36, 36, "", [step] { step(1); }, arrow);
        }
        g.pop();
    }
    g.push();
    if (!on) g.opacity(0.5f);
    static const std::pair<int, const char*> kKnobs[] = { { kAmpBGain, "GAIN B" }, { kAmpALevel, "LEVEL A" }, { kAmpBLevel, "LEVEL B" }, { kAmpBBlend, "A / B" }, { kAmpBSpread, "SPREAD" } };
    float x = 560;
    for (const auto& [param, label] : kKnobs) {
        Knob k;
        k.size = 0.92f;
        k.label = label;
        k.ink = theme::kInk;
        knob(ui, param, x, 86, k);
        x += 104;
    }
    // what amp B has and amp A does not
    const Style name = style(14.5f, theme::kInk, Align::Left), title = style(15, theme::kSoft, Align::Left);
    if (b == 4) {
        const std::vector<Choice> steps { { "1", 0 }, { "2", 1 }, { "3", 2 }, { "4", 3 }, { "5", 4 }, { "6", 5 } };
        g.text(528, 192, "STEEL \'79:", title);
        g.text(608, 192, "LOW FILTER", name);
        choices(ui, kLowFilter, 688, 178, 168, 28, steps);
        g.text(880, 192, "HIGH FILTER", name);
        choices(ui, kHighFilter, 964, 178, 168, 28, steps);
    } else if (b == 5) {
        g.text(528, 192, "CARBON \'06:", title);
        g.text(620, 192, "MID", name);
        onOff(ui, kMidSwitch, 654, 181);
        g.text(730, 192, "DEEP", name);
        onOff(ui, kDeepSwitch, 772, 181);
    } else if (b == 7) {
        g.text(528, 192, "STACK \'70:", title);
        g.text(614, 192, "VOLUME II", name);
        Knob k;
        k.size = 0.58f;
        k.label = "";
        k.ink = theme::kInk;
        k.ticks = k.numbers = false;
        knob(ui, kGain2, 712, 192, k);
        g.text(744, 192, "The darker channel. GAIN B is VOLUME I.", prose(15.5f, theme::kSoft));
    } else {
        g.text(528, 192, "SPREAD places the two amps left and right. The tone controls work on both amps.", prose(15.5f, theme::kSoft));
    }
    g.pop();
}

} // namespace

void drawDrawer(Ui& ui)
{
    Painter& g = ui.g;
    g.push();
    g.move(0, kBottomY - 236);
    ui.wall("drawer", 0, 0, kWidth, 236);
    g.gradient(0, -26, kWidth, 26, 0, rgb(0x000000, 0.0f), rgb(0x000000, 0.55f));
    g.box(0, 0, kWidth, 236, 0, rgb(0x0f141e, 0.97f));
    g.line(0, 0.5f, kWidth, 0.5f, theme::kGold);
    if (ui.drawer == Drawer::Springs) springs(ui);
    if (ui.drawer == Drawer::Tubes) powerAndTubes(ui);
    if (ui.drawer == Drawer::DualAmp) dualAmp(ui);
    Button x;
    x.icon = static_cast<int>(Icon::Close);
    x.textSize = 18;
    button(ui, "drawer.close", 1152, 10, 30, 30, "", [&ui] { ui.drawer = Drawer::None; ui.repaint(); }, x);
    g.pop();
}

} // namespace bf::ui
