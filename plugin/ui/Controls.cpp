// Bluesglow – knobs, levers, footswitches, switches, buttons
#include "Controls.hpp"

#include <algorithm>
#include <cmath>

namespace bf::ui {

namespace {
constexpr float kPi = 3.14159265f, kSweep = 150.0f;   // degrees to either side

struct Look {
    const char* picture;
    int teeth;                                        // of the grip: a sheet of 8 steps from one to the next (0: one picture)
    float radius;                                     // of what one grabs
    float from, to, width; uint32_t colour;           // the line that points
    float from2, to2; uint32_t colour2;               // and its second part on the rim (to2 = 0: none)
};
const Look& lookOf(KnobLook k)
{
    static const Look kLooks[] = {
        { "knob-skirt", 20, 36, 6, 19, 2.4f, 0xf4f1e8, 0, 0, 0 },
        { "knob-aluminium", 18, 32, 5, 17, 2.4f, 0xf4f1e8, 19, 30, 0x20242b },
        { "knob-cap", 36, 31, 12, 21, 2.2f, 0x3a2a10, 23, 28, 0xf4f1e8 },
        { "knob-pointer-black", 0, 32, 0, 0, 0, 0, 0, 0, 0 },
        { "knob-pointer-cream", 0, 32, 0, 0, 0, 0, 0, 0, 0 },
        { "knob-studio", 28, 34, 10, 22, 2.4f, 0x22252c, 24, 28, 0xf4f1e8 },
        { "knob-pedal", 14, 31, 7, 24, 3, 0xf4f1e8, 0, 0, 0 },
        { "knob-pedal-cream", 14, 31, 7, 24, 3, 0x221c10, 0, 0, 0 },
        { "knob-pedal-white", 0, 30, 8, 23, 3, 0x16181c, 0, 0, 0 },
    };
    return kLooks[static_cast<int>(k)];
}
const std::string kMinus = "\xE2\x88\x92";
std::string whole(float v) { return v < 0.0f ? kMinus + std::to_string(static_cast<int>(-v + 0.5f)) : std::to_string(static_cast<int>(v + 0.5f)); }
} // namespace

void knob(Ui& ui, int param, float x, float y, const Knob& k)
{
    Painter& g = ui.g;
    const Look& look = lookOf(k.look);
    const ParamInfo& p = kParamInfo[param];
    const bool list = p.type == PType::Enum;
    const float z = k.size, R = k.scaleRadius > 0.0f ? k.scaleRadius : look.radius * z + 4.0f;
    const auto at = [](float n) { return (-kSweep + 2.0f * kSweep * n) * kPi / 180.0f; };   // 0: up

    if (!ui.passive && k.ticks && k.look != KnobLook::Skirt) {   // the skirt has its numbers on the knob
        const int n = list ? p.numLabels - 1 : 10;
        for (int i = 0; i <= n; ++i) {
            const float a = at(static_cast<float>(i) / static_cast<float>(n)), sn = std::sin(a), cs = std::cos(a);
            const bool big = list || i % 5 == 0;
            const float l = big ? 6.0f : 4.0f;
            g.line(x + R * sn, y - R * cs, x + (R + l) * sn, y - (R + l) * cs, fade(k.ink, big ? 0.95f : 0.7f), big ? 1.8f : 1.2f);
        }
        if (k.numbers) {
            Style st = style(12.5f, fade(k.ink, 0.92f));
            st.spacing = 0.0f;
            const auto number = [&](float n, const std::string& t) {
                const float a = at(n), r = R + (list ? 14.0f : 13.5f);
                g.text(x + r * std::sin(a), y - r * std::cos(a), t, st);
            };
            if (list) {
                for (int i = 0; i <= n; ++i)
                    if (i != 1 && i != n - 1) number(static_cast<float>(i) / static_cast<float>(n), p.labels[i]);
            } else {
                number(0.0f, whole(p.min));
                if (k.middle && p.min == -p.max) number(0.5f, "0");
                else if (k.middle && p.min == 0.0f && p.type == PType::Knob) number(0.5f, "5");
                number(1.0f, whole(p.max));
            }
        }
    }

    const float n = ui.passive && !ui.thumb ? 0.5f : ui.s.position(param), angle = at(n), C = 100.0f * z;
    if (k.look == KnobLook::PointerBlack || k.look == KnobLook::PointerCream) {
        // the light comes from above and a little from the left: the shadow turns with the knob, but always falls to the
        // same side. The further it is from the knob, the softer
        constexpr int kSteps = 6;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSteps);
            for (int soft = 0; soft < 2; ++soft)
                g.sprite("knob-pointer-shadow", 2, 1, soft, x + 5.0f * z * t, y + 16.0f * z * t, C, angle, 0.17f * (soft ? t : 1.0f - t));
        }
        // the knob: a picture for every 10 degrees, turned the rest of the way. The next one is faded in, so that the light
        // on it does not jump either
        const float step = std::clamp(30.0f * n, 0.0f, 30.0f);
        const int i = std::min(static_cast<int>(step), 29);
        const float t = step - static_cast<float>(i);
        g.sprite(look.picture, 8, 4, i, x, y, C, t * 10.0f * kPi / 180.0f);
        if (t > 0.0f) g.sprite(look.picture, 8, 4, i + 1, x, y, C, (t - 1.0f) * 10.0f * kPi / 180.0f, t);
    } else {
        if (look.teeth > 0) {
            // the grip turns under a light that stands still
            const float turn = (angle + kPi) / (2.0f * kPi) * static_cast<float>(look.teeth);
            g.sprite(look.picture, 8, 1, static_cast<int>(8.0f * (turn - std::floor(turn))) % 8, x, y, C, 0.0f);
        } else {
            g.picture(look.picture, x - 0.5f * C, y - 0.5f * C, C, C);
        }
        const float sn = std::sin(angle), cs = std::cos(angle);
        const auto pointer = [&](float from, float to, uint32_t colour, float width) {
            g.line(x + from * z * sn, y - from * z * cs, x + to * z * sn, y - to * z * cs, rgb(colour), width * z);
        };
        pointer(look.from, look.to, look.colour, look.width);
        if (look.to2 > 0.0f) pointer(look.from2, look.to2, look.colour2, 2.4f);
        if (k.look == KnobLook::Skirt && !ui.passive) {
            // the numbers turn with the knob, the mark on the panel stands still
            for (int i = 0; i <= 10; ++i) {
                const float a = angle + (150.0f - 30.0f * static_cast<float>(i)) * kPi / 180.0f;
                Style st = style(12.5f * z, rgb(0xe6e8ec));
                st.spacing = 0.0f;
                g.turnedText(x + 30.0f * z * std::sin(a), y - 30.0f * z * std::cos(a), a, std::to_string(i), st);
            }
            g.line(x, y - 46.0f * z, x, y - 39.0f * z, k.ink, 2.2f);
        }
    }
    if (ui.passive) return;

    const float r = look.radius * z + 3.0f;
    Zone& zone = ui.zone(p.symbol, x - r, y - r, 2.0f * r, 2.0f * r);
    zone.round = true;
    zone.param = param;

    const std::string label = k.label ? k.label : p.shortName;
    const float below = k.labelY > 0.0f ? k.labelY : (k.look == KnobLook::Skirt ? 60.0f : R + (!k.ticks ? 12.0f : k.numbers ? 24.0f : 20.0f));
    if (!label.empty()) g.text(x, y + below, label, style(k.labelSize, k.ink));
    if (k.value) g.text(x, y + below + 16.5f, ui.s.text(param), style(13.5f, k.valueInk));
}

void lever(Ui& ui, int param, float x, float y, const Lever& l)
{
    Painter& g = ui.g;
    const float C = 100.0f * l.size;
    g.picture(!ui.passive && ui.s.on(param) ? "lever-up" : "lever-down", x - 0.5f * C, y - 0.5f * C, C, C);
    if (ui.passive) return;
    Zone& z = ui.zone(kParamInfo[param].symbol, x - 22.0f * l.size - 4.0f, y - 34.0f * l.size - 4.0f, 44.0f * l.size + 8.0f, 68.0f * l.size + 8.0f);
    z.click = [&ui, param] { ui.s.toggle(param); };
    z.tip = ui.s.name(param) + "   " + ui.s.text(param);
    if (*l.label) g.text(x, y + l.labelY, l.label, style(14.5f, l.ink));
    if (*l.up) g.text(x, y - 38.0f * l.size - 8.0f, l.up, style(13, l.ink));
    if (*l.down) g.text(x, y + 38.0f * l.size + 9.0f, l.down, style(13, l.ink));
}

void footswitch(Ui& ui, int param, float x, float y, float size)
{
    const float C = 100.0f * size, r = 30.0f * size;
    ui.g.picture("footswitch", x - 0.5f * C, y - 0.5f * C, C, C, 1.0f, ui.pressed(kParamInfo[param].symbol) ? 0.8f : 1.0f);
    Zone& z = ui.zone(kParamInfo[param].symbol, x - r, y - r, 2.0f * r, 2.0f * r);
    z.round = true;
    z.click = [&ui, param] { ui.s.toggle(param); };
}

void fader(Ui& ui, int param, float x, float y, float length)
{
    const float C = 52.0f, at = y + length * (0.5f - ui.s.position(param));
    ui.g.picture("fader", x - 0.5f * C, at - 0.5f * C, C, C);
    Zone& z = ui.zone(kParamInfo[param].symbol, x - 20.0f, y - 0.5f * length - 14.0f, 40.0f, length + 28.0f);
    z.param = param;
    z.range = length;
}

void lampFor(Ui& ui, int param, float x, float y, Painter::Lamp kind, float brightness) { ui.g.lamp(x, y, ui.s.on(param), kind, brightness); }

void onOff(Ui& ui, int param, float x, float y)
{
    onOff(ui, kParamInfo[param].symbol, x, y, ui.s.on(param), [&ui, param] { ui.s.toggle(param); });
}
void onOff(Ui& ui, const std::string& name, float x, float y, bool on, const std::function<void()>& click)
{
    ui.g.box(x, y, 44, 22, 11, on ? rgb(0x4a3513) : rgb(0x0c1018));
    ui.g.frame(x, y, 44, 22, 11, on || ui.hot(name) ? theme::kGold : theme::kLine);
    ui.g.circle(on ? x + 33.0f : x + 11.0f, y + 11.0f, 7.0f, on ? theme::kAmber : rgb(0x6d7689));
    ui.zone(name, x - 3, y - 4, 50, 30).click = click;
}

void choices(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::vector<Choice>& all, int now,
             const std::function<void(int)>& choose, float textSize)
{
    Painter& g = ui.g;
    g.box(x, y, w, h, 5, rgb(0x0c1018));
    const float each = w / static_cast<float>(all.size());
    for (size_t i = 0; i < all.size(); ++i) {
        const float at = x + each * static_cast<float>(i);
        const std::string part = name + "=" + std::to_string(all[i].value);
        const bool on = all[i].value == now;
        g.push();
        g.clip(at, y, each, h);   // the outer corners stay round
        if (on) g.box(x, y, w, h, 5, theme::kGold);
        else if (ui.hot(part)) g.box(x, y, w, h, 5, rgb(0x1f2737));
        g.pop();
        if (i > 0 && !on && all[i - 1].value != now) g.line(at, y + 1, at, y + h - 1, rgb(0xffffff, 0.09f));
        g.text(at + 0.5f * each, y + 0.5f * h, all[i].text, style(textSize, on ? theme::kOnGold : rgb(0xb4bccb)));
        const int value = all[i].value;
        ui.zone(part, at, y, each, h).click = [choose, value] { choose(value); };
    }
    g.frame(x, y, w, h, 5, rgb(0x000000, 0.55f));
}
void choices(Ui& ui, int param, float x, float y, float w, float h, const std::vector<Choice>& all, float textSize)
{
    choices(ui, kParamInfo[param].symbol, x, y, w, h, all, ui.s.choice(param), [&ui, param](int v) { ui.s.set(param, static_cast<float>(v)); }, textSize);
}

void stepper(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::string& text, const std::function<void(int)>& step)
{
    Painter& g = ui.g;
    g.box(x, y, w, h, 6, rgb(0x1a2130));
    g.frame(x, y, w, h, 6, ui.hot(name) ? rgb(0x5d6a83) : theme::kEdge);
    g.text(x + 0.5f * w, y + 0.5f * h, text, style(14, theme::kInk));
    ui.zone(name, x, y, w, h).steps = step;
    for (int side = 0; side < 2; ++side) {
        const std::string part = name + (side ? ".next" : ".previous");
        const float at = side ? x + w - 24.0f : x;
        g.icon(side ? Icon::Right : Icon::Left, at + 12.0f, y + 0.5f * h, 18, ui.hot(part) ? theme::kAmber : theme::kGold, 2.4f);
        Zone& z = ui.zone(part, at, y, 24, h);
        z.click = [step, side] { step(side ? 1 : -1); };
        z.steps = step;
    }
}

void button(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::string& text, const std::function<void()>& click, const Button& b)
{
    Painter& g = ui.g;
    const bool hot = ui.hot(name) && !b.disabled;
    if (!b.plain) {
        g.box(x, y, w, h, b.round, b.lit ? theme::kGold : rgb(0x1a2130));
        g.frame(x, y, w, h, b.round, b.lit || b.gold ? theme::kGold : hot ? rgb(0x5d6a83) : theme::kEdge);
    }
    const Colour ink = b.disabled ? rgb(0x4d5667) : b.lit ? theme::kOnGold : b.gold ? theme::kGoldText : b.plain && hot ? theme::kAmber : b.ink;
    if (b.icon >= 0) g.icon(static_cast<Icon>(b.icon), x + 0.5f * w, y + 0.5f * h, b.textSize, ink);
    else g.text(x + 0.5f * w, y + 0.5f * h, text, style(b.textSize, ink));
    Zone& z = ui.zone(name, x, y, w, h);
    z.click = click;   // also when disabled: something may have happened since this picture. What cannot be done does nothing
}

void panel(Ui& ui, float x, float y, float w, float h, Colour c)
{
    ui.g.box(x, y, w, h, 8, c);
    ui.g.frame(x, y, w, h, 8, theme::kEdge);
}
void display(Ui& ui, float x, float y, float w, float h, const std::string& text, float size, Colour c)
{
    ui.g.screen(x, y, w, h);
    ui.g.text(x + 0.5f * w, y + 0.5f * h, text, style(size, c));
}
void numberedDot(Ui& ui, float x, float y, float r, const char* text, Colour c)
{
    ui.g.light(x, y + 2, 1.5f * r, 1.5f * r, rgb(0x000000, 0.6f), false);
    ui.g.circle(x, y, r, c);
    Style st = style(1.35f * r, rgb(0x141414));
    st.weight = Weight::Bold;
    st.spacing = 0.0f;
    ui.g.text(x, y + 0.5f, text, st);
}
void groupTitle(Ui& ui, float x, float y, const char* text, Colour c)
{
    Style st = style(19, c, Align::Left);
    st.spacing = 0.06f;
    ui.g.text(x, y, text, st);
}

void scrollBar(Ui& ui, float x, float y, float h, float shown, float all, float at)
{
    if (all <= shown) return;
    ui.g.box(x, y, 10, h, 5, rgb(0x0c111a));
    const float len = std::max(24.0f, h * shown / all);
    ui.g.box(x + 1, y + (h - len) * at / (all - shown), 8, len, 4, rgb(0x46536e));
}
void scrollArea(Ui& ui, const std::string& name, float x, float y, float w, float h, float all, float step, float& at)
{
    const float most = std::max(0.0f, all - h);
    at = std::clamp(at, 0.0f, most);
    const auto wheel = [&at, most, step](float dy) { at = std::clamp(at - dy * step, 0.0f, most); };
    Zone& z = ui.zone(name, x, y, w, h);
    z.wall = true;
    z.wheel = wheel;
    if (most <= 0.0f) return;
    scrollBar(ui, x + w + 4, y, h, h, all, at);
    Zone& b = ui.zone(name + ".bar", x + w + 2, y, 14, h);
    b.wheel = wheel;
    const float len = std::max(24.0f, h * h / all);
    // a click next to the handle brings it there
    b.press = [&ui, &at, most, h, len](float, float py) {
        const float top = (h - len) * at / most;
        if (py < top || py > top + len) at = std::clamp((py - 0.5f * len) / (h - len), 0.0f, 1.0f) * most;
        ui.scrollStart = at;
        ui.repaint();
    };
    b.drag = [&ui, &at, most, h, len](float, float dy) { at = std::clamp(ui.scrollStart + dy * most / (h - len), 0.0f, most); };
}

void tube(Ui& ui, const char* picture, float x, float y, float size, float current)
{
    Painter& g = ui.g;
    const float w = 110.0f * size, h = 230.0f * size, glow = ui.glow();
    g.picture(picture, x, y, w, h);
    if (glow <= 0.0f) return;
    // the heater, always the same
    g.light(x + 0.5f * w, y + 0.46f * h, 0.70f * w, 0.36f * h, rgb(0xff7a1a, 0.31f * glow));
    if (current < 0.0f) return;
    // the current from the cathode to the plate
    const bool strong = glow > 0.9f;
    const float b = std::min(1.0f, 0.08f + 0.92f * current) * (strong ? 1.25f : 0.6f);
    g.pictureAdded((std::string(picture) + "-glow").c_str(), x, y, w, h, strong ? 1.9f * b : 1.1f * b);
    g.light(x + 0.5f * w, y + 0.45f * h, 0.75f * w, 0.37f * h, rgb(0x2f66ff, 0.28f * b * (strong ? 1.0f : 0.35f)));
}

} // namespace bf::ui
