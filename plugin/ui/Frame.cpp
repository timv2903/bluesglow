// Bluesglow – what is around the pages: header, signal chain, bottom bar
#include "Controls.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace bf::ui {

namespace {

// level meter; red at the top: clipping
void meter(Ui& ui, float x, float y, float w, float h, float db, bool clips)
{
    Painter& g = ui.g;
    g.box(x, y, w, h, 3, rgb(0x070a10));
    const float n = std::clamp((db + 60.0f) / 66.0f, 0.0f, 1.0f), top = h * (1.0f - n);
    if (n > 0.0f) {
        g.push();
        g.clip(x, y + top, w, h - top);
        g.gradient(x + 1, y + 1, w - 2, 0.35f * h, 0, rgb(0xe0b24f), rgb(0x5fc46d));
        g.gradient(x + 1, y + 0.35f * h, w - 2, 0.65f * h - 1, 0, rgb(0x5fc46d), rgb(0x2f8f52));
        g.pop();
    }
    if (clips) g.box(x + 1, y + 1, w - 2, 5, 1, rgb(0xff4a2a));
    g.frame(x, y, w, h, 3, rgb(0x000000));
}

} // namespace

// ---------------------------------------------------------------- header
void drawHeader(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    g.gradient(0, 0, kWidth, kChainY, 0, rgb(0x1a2130), rgb(0x0e131c));
    g.picture("logo", 9, 5.6f, 186, 50.7f);

    // preset
    const bool hot = ui.hot("preset");
    g.box(206, 13, 352, 34, 6, theme::kField);
    g.frame(206, 13, 352, 34, 6, hot ? rgb(0x5d6a83) : theme::kEdge);
    Style st = style(18, theme::kGoldText);
    st.spacing = 0.02f;
    const float room = 238.0f;
    const std::string name = s.preset() < 0 ? std::string("Custom") : s.presetName(s.preset()) + std::string(s.modified() ? " *" : "");
    g.text(368, 30, g.fit(name, st, room), st);
    ui.zone("preset", 206, 13, 352, 34).click = [&ui] { ui.open(Dialog::Presets); };
    Button arrow;
    arrow.plain = true;
    arrow.textSize = 22;
    arrow.ink = theme::kGold;
    arrow.icon = static_cast<int>(Icon::Left);
    button(ui, "preset.previous", 208, 14, 32, 32, "", [&s] { s.stepPreset(-1); }, arrow);
    arrow.icon = static_cast<int>(Icon::Right);
    button(ui, "preset.next", 524, 14, 32, 32, "", [&s] { s.stepPreset(1); }, arrow);
    if (s.preset() >= 0) {
        g.star(506, 30, 8.5f, s.isFavourite(s.preset()), s.isFavourite(s.preset()) ? theme::kGold : ui.hot("preset.star") ? theme::kAmber : theme::kFaint);
        ui.zone("preset.star", 493, 14, 27, 32).click = [&s] { s.toggleFavourite(s.preset()); };
    }

    Button icon;
    icon.textSize = 20;
    icon.icon = static_cast<int>(Icon::Undo);
    icon.disabled = !s.canUndo();
    button(ui, "undo", 568, 13, 34, 34, "", [&s] { s.undo(); }, icon);
    icon.icon = static_cast<int>(Icon::Redo);
    icon.disabled = !s.canRedo();
    button(ui, "redo", 606, 13, 34, 34, "", [&s] { s.redo(); }, icon);

    // two sounds to compare
    choices(ui, "slot", 652, 13, 60, 34, { { "A", 0 }, { "B", 1 } }, s.slot(), [&s](int k) { s.switchSlot(k); }, 16);
    button(ui, "slot.copy", 716, 13, 44, 34, "COPY", [&s] { s.copySlot(); }, { 13 });
    button(ui, "save", 772, 13, 50, 34, "SAVE", [&ui] { ui.open(Dialog::Save); });
    Button tuner;
    tuner.lit = s.on(kTunerOn);
    button(ui, "tuner_on", 828, 13, 62, 34, "TUNER", [&s] { s.toggle(kTunerOn); }, tuner);

    Knob k;
    k.size = 0.44f;
    k.ticks = false;
    k.labelY = 27;
    k.labelSize = 13;
    k.ink = rgb(0xb6bece);
    knob(ui, kInput, 928, 24, k);
    knob(ui, kOutput, 1040, 24, k);
    const float in = s.value(kMeterIn), out = s.value(kMeterOut);
    meter(ui, 960, 11, 12, 38, in, in - s.value(kInput) > -0.1f);
    meter(ui, 1074, 11, 12, 38, out, out > -0.1f);
    Zone& zi = ui.zone("meter_in", 956, 8, 20, 44);
    zi.tip = "Input   " + s.text(kMeterIn);
    Zone& zo = ui.zone("meter_out", 1070, 8, 20, 44);
    zo.tip = "Output   " + s.text(kMeterOut);
    icon.icon = static_cast<int>(Icon::Gear);
    icon.disabled = false;
    icon.textSize = 21;
    button(ui, "settings", 1142, 13, 36, 34, "", [&ui] { ui.open(Dialog::Settings); }, icon);
}

// ---------------------------------------------------------------- signal chain
namespace {

constexpr float kGroupY = 4.0f, kGroupH = 89.0f;
constexpr float kPedalsX = 156.0f, kPedalsW = 594.0f;                 // the pedals have the most room: one moves them here
constexpr float kThumb = 50.0f, kThumbY = kGroupY + 4.0f;

std::array<Box, kNumPedals> chainPlaces(const PedalOrder& o)
{
    std::array<Box, kNumPedals> at;
    const auto wide = [](int pedal) { return pedals()[static_cast<size_t>(pedal)].w * kThumb / 250.0f; };
    float sum = 0;
    for (int p : o) sum += wide(p);
    const float gap = (kPedalsW - 12.0f - sum) / static_cast<float>(std::max<size_t>(o.size(), 1));
    float x = kPedalsX + 6.0f + 0.5f * gap;
    for (size_t i = 0; i < o.size(); ++i) { at[i] = { x, kChainY + kThumbY, wide(o[i]), kThumb }; x += wide(o[i]) + gap; }
    return at;
}

void chainPedal(Ui& ui, int pedal, float x, float y, float w)
{
    Painter& g = ui.g;
    const bool on = ui.s.on(kPedalPlaces[pedal].onParam);
    drawPedalThumb(ui, pedal, x, y, kThumb);
    if (!on) g.box(x, y, w, kThumb, 3.5f, rgb(0x0b0f17, 0.32f));      // those that are off stand in the dark
    Style st = style(13, on ? theme::kInk : theme::kFaint);
    st.spacing = 0.02f;
    const char* const name = pedals()[static_cast<size_t>(pedal)].chainName;
    const float wide = g.width(name, st) + 13.0f, at = x + 0.5f * (w - wide), row = y + kThumb + 8.5f;
    if (on) g.light(at + 4, row, 10, 10, rgb(0xff5a3c, 0.8f));
    g.circle(at + 4, row, 3.6f, on ? rgb(0xff6a48) : rgb(0x3a4354));
    st.align = Align::Left;
    g.text(at + 13, row, name, st);
}

} // namespace

void drawChain(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    g.push();
    g.move(0, kChainY);
    g.line(24, 40, 1176, 40, rgb(0x4a5670), 2);
    g.line(0, 96.5f, kWidth, 96.5f, rgb(0x262e3d));

    const auto group = [&](Page p, const char* name, float x, float w, const char* zone) -> Zone& {
        const bool here = ui.page == p || (p == Page::Amp && ui.page == Page::Inside), hot = ui.hot(zone);
        g.box(x, kGroupY, w, kGroupH, 7, here ? rgb(0x1b2333) : rgb(0x111722));
        g.frame(x, kGroupY, w, kGroupH, 7, here ? theme::kGold : hot ? theme::kLine : rgb(0x232b3a));
        Style st = style(14, here ? theme::kGoldText : theme::kSoft);
        st.spacing = 0.07f;
        g.text(x + 0.5f * w, kGroupY + 79.5f, name, st);
        Zone& z = ui.zone(zone, x, kGroupY, w, kGroupH);
        z.click = [&ui, p] { ui.go(p); };
        return z;
    };
    // a click on one switches it, one below leads to the page
    const auto chip = [&](float x, int row, float w, const std::string& name, uint32_t colour, bool on, const std::string& zone, std::function<void()> toggle) {
        const float y = row ? 38.0f : 9.0f, h = 26.0f;
        const Colour full = rgb(colour), c = on || !toggle ? full : nvgLerpRGBA(rgb(0x10141c), full, 0.42f);
        g.gradient(x, y, w, h, 5, nvgLerpRGBA(c, rgb(0xffffff), 0.10f), c);
        g.frame(x, y, w, h, 5, toggle && ui.hot(zone) ? theme::kAmber : rgb(0x000000, 0.6f));
        Style st = style(13, rgb(0xffffff, on || !toggle ? 1.0f : 0.75f));
        st.spacing = 0.02f;
        const float lamp = toggle ? 11.0f : 0.0f, wide = g.width(name, st) + lamp, at = x + 0.5f * (w - wide);
        st.align = Align::Left;
        g.text(at + lamp, y + 0.5f * h, name, st);
        if (!toggle) return;
        if (on) g.light(at + 3, y + 0.5f * h, 10, 10, rgb(0xff5a3c, 0.8f));
        g.circle(at + 3, y + 0.5f * h, 3.4f, on ? rgb(0xff6a48) : rgb(0x20242c));
        ui.zone(zone, x, y, w, h).click = std::move(toggle);
    };
    const auto toggle = [&s](int param) { return [&s, param] { s.toggle(param); }; };

    group(Page::Guitar, "GUITAR", 24, 126, "page.guitar");
    chip(29, 0, 56, "INPUT", 0x3a4354, true, "", nullptr);
    chip(89, 0, 56, "GATE", 0x3a4354, s.gateOn(), "chain.gate", [&s] { s.toggleGate(); });
    chip(29, 1, 56, "CABLE", 0x3a4354, s.on(kGuitarOn), "chain.guitar_on", toggle(kGuitarOn));
    chip(89, 1, 56, "PITCH", 0x3a4354, s.on(kPitchOn), "chain.pitch_on", toggle(kPitchOn));

    {   // what one gets with the wheel stands below: the picture alone does not say it
        Zone& z = group(Page::Amp, "AMP", 756, 116, "page.amp");
        z.steps = [&ui](int d) { ui.turnToAmp(d); };
        z.tip = std::string(kAmpLabels[s.choice(kAmpModel)]) + "   Wheel: other amps";
    }
    drawAmpThumb(ui, s.choice(kAmpModel), 762, 11, 104, 53);
    if (s.on(kAmpBOn)) numberedDot(ui, 854, 20, 9, "2", theme::kMic2);

    {
        Zone& z = group(Page::Cabinet, "CABINET & MICS", 878, 144, "page.cabinet");
        z.steps = [&ui](int d) { ui.turnToCabinet(d); };
        z.tip = std::string(kCabLabels[s.choice(kCabinet)]) + "   Wheel: other cabinets";
    }
    for (const CabinetDevice& c : cabinets()) {
        if (c.value != s.choice(kCabinet)) continue;
        if (c.picture) g.picture(c.picture, 883, 10.5f, 60, 54);
        else g.icon(Icon::Close, 913, 38, 26, theme::kFaint);
        Style st = style(14, theme::kInk, Align::Left);
        while (st.size > 12.5f && g.width(c.shortName, st) > 68.0f) st.size -= 0.5f;
        g.text(948, c.value == 0 ? 38.0f : 29.0f, g.fit(c.shortName, st, 70), st);
        g.text(948, 47, s.irActive() || c.value == 0 ? "" : s.on(kMic2On) ? "2 mics" : s.text(kMicType), style(13, theme::kSoft, Align::Left));
    }

    group(Page::Studio, "STUDIO", 1028, 148, "page.studio");
    for (size_t i = 0; i < rack().size(); ++i) {
        const RackUnit& u = rack()[i];
        const bool right = i % 2 != 0;   // DOUBLER is the longest
        chip(right ? 1098.0f : 1033.0f, static_cast<int>(i / 2), right ? 73.0f : 61.0f, u.chainName, 0x39465c, s.on(u.onParam),
             std::string("chain.") + kParamInfo[u.onParam].symbol, toggle(u.onParam));
    }

    group(Page::Pedals, "PEDALS", kPedalsX, kPedalsW, "page.pedals");
    const PedalOrder order = ui.board();
    const std::array<Box, kNumPedals> places = chainPlaces(order);
    // the cable they hang on
    g.line(kPedalsX + 1, 40, kPedalsX + kPedalsW - 1, 40, rgb(0x000000, 0.5f), 5);
    g.line(kPedalsX + 1, 39, kPedalsX + kPedalsW - 1, 39, rgb(0x4a5670), 2.5f);
    int carried = -1;
    for (size_t i = 0; i < order.size(); ++i) {
        const int pedal = order[i];
        const Box& b = places[i];
        Ui::Glide& way = ui.inChain[pedal];
        if (ui.carries(pedal, chainPlaces)) {
            carried = static_cast<int>(i);
            const Box at = ui.carriedBox(kThumb);
            ui.glide(way, at.x, at.y);
            way.x = std::clamp(at.x, kPedalsX - 0.3f * b.w, kPedalsX + kPedalsW - 0.7f * b.w);
            way.y = std::clamp(at.y, b.y - 4.0f, b.y + 5.0f);
            continue;
        }
        ui.glide(way, b.x, b.y);
        const std::string zone = std::string("chain.") + kParamInfo[kPedalPlaces[pedal].onParam].symbol;
        if (ui.hot(zone) && !ui.carried.lifted) g.box(way.x - 7, kGroupY + 1, b.w + 14, kGroupH - 19, 6, rgb(0xffffff, 0.07f));
        chainPedal(ui, pedal, way.x, way.y - kChainY, b.w);
        if (!ui.carried.lifted)
            ui.pedalZone(zone, { b.x - 7, kGroupY + 1, b.w + 14, kGroupH - 19 }, pedal, chainPlaces, b, false, toggle(kPedalPlaces[pedal].onParam)).tip = "Click: on / off.   Drag: move";
    }
    if (carried >= 0) {
        const Box& b = places[static_cast<size_t>(carried)];
        const int pedal = order[static_cast<size_t>(carried)];
        g.box(b.x - 3, b.y - kChainY - 2, b.w + 6, b.h + 4, 5, rgb(0xd9a85a, 0.14f));
        g.dashedFrame(b.x - 3, b.y - kChainY - 2, b.w + 6, b.h + 4, 5, theme::kGold);
        const Ui::Glide& way = ui.inChain[pedal];
        g.push();
        g.move(way.x - 0.06f * b.w, way.y - kChainY - 0.06f * b.h);
        g.zoom(1.12f);
        g.shadow(1, 4, b.w - 2, b.h - 1, 4, 12, rgb(0x000000, 0.9f));
        drawPedalThumb(ui, pedal, 0, 0, kThumb);
        g.pop();
    }
    g.pop();
}

// ---------------------------------------------------------------- the first start
// a card in front of the cloth, where no control is
void drawInterfaceCard(Ui& ui)
{
    Painter& g = ui.g;
    constexpr float w = 800, h = 92;
    g.push();
    g.move(0.5f * (kWidth - w), kBottomY - h - 18);
    ui.wall("interface.card", 0, 0, w, h);
    g.shadow(0, 4, w, h, 10, 22, rgb(0x000000, 0.8f));
    g.box(0, 0, w, h, 8, rgb(0x0d121c, 0.98f));
    g.frame(0, 0, w, h, 8, theme::kGold);
    groupTitle(ui, 24, 24, "YOUR AUDIO INTERFACE");
    g.text(24, 50, "Tell Bluesglow how much level its input takes, and the amps get the real", prose(15.5f, theme::kInk));
    g.text(24, 70, "voltage of your guitar. It works without that, too: AUTO sets INPUT for you.", prose(15.5f, theme::kInk));
    Button b;
    b.textSize = 14;
    b.lit = true;
    button(ui, "interface.set", 548, 28, 118, 36, "SHOW ME", [&ui] {
        ui.s.answerInterface(false);
        ui.pointAtInterface = true;
        ui.go(Page::Guitar);
    }, b);
    b.lit = false;
    button(ui, "interface.without", 678, 28, 98, 36, "NO, THANKS", [&ui] { ui.s.answerInterface(true); }, b);
    g.pop();
}

// ---------------------------------------------------------------- bottom bar
namespace {

// picture, name, a line about it, arrows to the next one, `turn` with the wheel
void selector(Ui& ui, const std::string& name, const std::string& title, const std::string& text, float textX, const std::function<void(int)>& step,
              const std::function<void(int)>& turn, const std::function<void()>& open)
{
    Painter& g = ui.g;
    g.box(24, 8, 410, 48, 6, theme::kPanel);
    g.frame(24, 8, 410, 48, 6, ui.hot(name) ? rgb(0x5d6a83) : theme::kEdge);
    Zone& z = ui.zone(name, 24, 8, 410, 48);
    z.click = open;
    z.steps = turn;
    Button b;
    b.plain = true;
    b.textSize = 24;
    b.ink = theme::kGold;
    b.icon = static_cast<int>(Icon::Left);
    button(ui, name + ".previous", 26, 10, 32, 44, "", [step] { step(-1); }, b);
    b.icon = static_cast<int>(Icon::Right);
    button(ui, name + ".next", 400, 10, 32, 44, "", [step] { step(1); }, b);
    Style st = style(18, theme::kGoldText, Align::Left);
    st.spacing = 0.02f;
    g.text(textX, 23, title, st);
    g.text(textX, 42, text, prose(14.5f, theme::kSoft));
}

void drawerButton(Ui& ui, Drawer d, const std::string& name, float x, float w, const char* title, const std::string& below, float textX)
{
    const bool open = ui.drawer == d;
    Button b;
    b.gold = open;
    button(ui, name, x, 8, w, 48, "", [&ui, d] { ui.drawer = ui.drawer == d ? Drawer::None : d; ui.repaint(); }, b);
    ui.g.text(x + textX, below.empty() ? 32 : 24, title, style(15, theme::kInk, Align::Left));
    if (!below.empty()) ui.g.text(x + textX, 42, below, style(14, theme::kGold, Align::Left));
    ui.g.icon(open ? Icon::Down : Icon::Up, x + w - 21, 32, 22, theme::kSoft);
}

} // namespace

void drawBottomBar(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    g.push();
    g.move(0, kBottomY);
    ui.wall("bottom", 0, 0, kWidth, kBottomH);
    g.box(0, 0, kWidth, kBottomH, 0, rgb(0x0b0f17));
    g.line(0, 0.5f, kWidth, 0.5f, rgb(0x262e3d));
    Button gold;
    gold.gold = true;
    gold.textSize = 15;

    if (ui.page == Page::Amp) {
        const int m = s.choice(kAmpModel);
        selector(ui, "amp_model", kAmpLabels[m], amps()[static_cast<size_t>(m)].text, 154,
                 [&ui, m](int d) { ui.chooseAmp((m + d + kNumAmps) % kNumAmps); }, [&ui](int d) { ui.turnToAmp(d); }, [&ui] { ui.open(Dialog::Amps); });
        drawAmpThumb(ui, m, 62, 12, 80, 40);
        button(ui, "amps", 444, 8, 96, 48, "ALL AMPS", [&ui] { ui.open(Dialog::Amps); }, gold);
        button(ui, "inside", 548, 8, 136, 48, "INSIDE THE AMP", [&ui] { ui.go(Page::Inside); }, gold);
        drawerButton(ui, Drawer::Springs, "drawer.springs", 692, 134, "SPRINGS", s.text(kSpringTank), 14);
        drawerButton(ui, Drawer::Tubes, "drawer.tubes", 834, 186, "POWER & TUBES", "", 40);
        g.push();
        g.clip(840, 10, 26, 44);
        tube(ui, "tube-power", 842, 11, 0.19f, ui.tubeLight());
        g.pop();
        drawerButton(ui, Drawer::DualAmp, "drawer.dual", 1028, 148, "DUAL AMP", "", 14);
        if (s.on(kAmpBOn)) g.light(1122, 32, 13, 13, rgb(0xff5a3c, 0.8f));
        g.circle(1122, 32, 4.5f, s.on(kAmpBOn) ? rgb(0xff6a48) : rgb(0x2a303c));
    } else if (ui.page == Page::Cabinet) {
        size_t at = 0;
        const std::vector<CabinetDevice>& all = cabinets();
        while (at + 1 < all.size() && all[at].value != s.choice(kCabinet)) ++at;
        selector(ui, "cabinet", kCabLabels[all[at].value], all[at].text, 130, [&s, at](int d) {
            const std::vector<CabinetDevice>& list = cabinets();
            s.set(kCabinet, static_cast<float>(list[(at + list.size() + static_cast<size_t>(d + 1) - 1) % list.size()].value));
        }, [&ui](int d) { ui.turnToCabinet(d); }, [&ui] { ui.open(Dialog::Cabinets); });
        if (all[at].picture) g.picture(all[at].picture, 68, 10, 48, 43.2f);
        button(ui, "cabinets", 444, 8, 138, 48, "ALL CABINETS", [&ui] { ui.open(Dialog::Cabinets); }, gold);
        Button plain;
        plain.textSize = 15;
        button(ui, "ir.load", 592, 8, 100, 48, "LOAD IR", [&ui] { ui.host.askForIr(ui.s.irFolder()); }, plain);
        button(ui, "grille", 1038, 8, 138, 48, ui.grille ? "GRILLE: ON" : "GRILLE: OFF", [&ui] { ui.grille = !ui.grille; ui.repaint(); }, plain);
    } else if (ui.page == Page::Pedals) {
        drawShelf(ui);
    } else if (ui.page == Page::Inside) {   // what one can turn while looking at the values
        button(ui, "inside.back", 14, 8, 92, 48, "BACK", [&ui] { ui.go(Page::Amp); }, gold);
        const bool second = ui.inside.amp == 1 && s.on(kAmpBOn);
        const struct { int param; const char* label; } knobs[] = {
            { static_cast<int>(second ? kAmpBGain : kGain), "GAIN" }, { kTreble, "TREBLE" }, { kMiddle, "MIDDLE" }, { kBass, "BASS" }, { kPresence, "PRESENCE" }, { kMaster, "MASTER" },
            { kSag, "SAG" }, { kBias, "BIAS" }, { kVariac, "VARIAC" }, { kTubeAge, "TUBE AGE" }, { kSpeakerDrive, "SPEAKER" },
        };
        Knob k;
        k.size = 0.46f;
        k.ticks = false;
        k.labelY = 28;
        k.labelSize = 13;
        k.ink = rgb(0xb6bece);
        float x = 152;
        for (const auto& q : knobs) {
            k.label = q.label;
            knob(ui, q.param, x, 24, k);
            x += 76;
        }
        choices(ui, kRectifier, 966, 8, 218, 30, { { "Stock", 0 }, { "Tube", 1 }, { "Silicon", 2 } }, 14);
        g.text(1075, 52, "RECTIFIER", style(13, rgb(0xb6bece)));
    } else {
        const char* const text = ui.page == Page::Guitar ? "Everything between your guitar and the first pedal: level, noise, pickup and cable, pitch."
                                                         : "Works on the recorded sound, behind the microphones, from top to bottom.";
        g.text(24, 32, text, prose(16, theme::kSoft));
        g.text(1176, 32, "Double-click a control: default value.   Shift: fine.", prose(15, rgb(0x7f8a9f), Align::Right));
    }
    g.pop();
}

} // namespace bf::ui
