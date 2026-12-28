// Bluesglow – windows on top of the pages: all amps, all cabinets, presets, save, settings, tuner
#include "Controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bf::ui {

namespace {

// title, frame and close button; leaves the painter at its upper left corner. Ends with pop()
void begin(Ui& ui, float w, float h, const char* title)
{
    Painter& g = ui.g;
    const float x = 0.5f * (kWidth - w), y = 0.5f * (kHeight - h);
    g.shadow(x, y + 10, w, h, 12, 40, rgb(0x000000, 0.9f));
    g.push();
    g.move(x, y);
    ui.wall("dialog", 0, 0, w, h);
    g.box(0, 0, w, h, 12, rgb(0x111722));
    g.frame(0, 0, w, h, 12, rgb(0x5f512f));
    Style st = style(21, theme::kGoldText, Align::Left);
    st.spacing = 0.06f;
    g.text(26, 30, title, st);
    Button b;
    b.icon = static_cast<int>(Icon::Close);
    b.textSize = 19;
    button(ui, "dialog.close", w - 46, 14, 32, 32, "", [&ui] { ui.close(); }, b);
}

// a filter that is on or off; returns its width
float chip(Ui& ui, const std::string& name, float x, float y, const std::string& text, bool on, const std::function<void()>& click)
{
    Painter& g = ui.g;
    const Style st = style(14, on ? theme::kOnGold : rgb(0xb4bccb));
    const float w = g.width(text, st) + 20;
    g.box(x, y, w, 26, 13, on ? theme::kGold : rgb(0x1a2130));
    g.frame(x, y, w, 26, 13, on ? theme::kGold : ui.hot(name) ? rgb(0x5d6a83) : theme::kEdge);
    g.text(x + 0.5f * w, y + 13, text, st);
    ui.zone(name, x, y, w, 26).click = click;
    return w;
}

void card(Ui& ui, const std::string& name, float x, float y, float w, float h, bool on, const std::function<void()>& click, const std::function<void()>& picture)
{
    Painter& g = ui.g;
    g.box(x, y, w, h, 8, rgb(0x0c111a));
    picture();
    g.frame(x, y, w, h, 8, on ? theme::kGold : ui.hot(name) ? rgb(0x8a94aa) : theme::kEdge, on ? 2.0f : 1.0f);
    ui.zone(name, x, y, w, h).click = click;
}

// cards in columns, more of them than fit are scrolled
struct Grid { int columns; float w, h, gapX, gapY; };
float gridHeight(const Grid& k, size_t n) { return std::ceil(static_cast<float>(n) / static_cast<float>(k.columns)) * (k.h + k.gapY); }

// ---------------------------------------------------------------- all amps
void allAmps(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Grid k { 4, 256, 204, 14, 14 };
    const float room = std::min(654.0f, gridHeight(k, amps().size()));
    begin(ui, 1120, 66 + room + 48, "ALL AMPS");
    float x = 150;
    x += chip(ui, "tag.all", x, 17, "All", ui.ampTag.empty(), [&ui] { ui.ampTag.clear(); ui.scroll[0] = 0; }) + 6;
    for (const char* t : ampTags())
        x += chip(ui, std::string("tag.") + t, x, 17, t, ui.ampTag == t, [&ui, t] { ui.ampTag = t; ui.scroll[0] = 0; }) + 6;
    std::vector<int> shown;
    for (size_t i = 0; i < amps().size(); ++i) {
        const std::vector<const char*>& tags = amps()[i].tags;
        if (ui.ampTag.empty() || std::any_of(tags.begin(), tags.end(), [&](const char* t) { return ui.ampTag == t; })) shown.push_back(static_cast<int>(i));
    }
    scrollArea(ui, "amps.list", 26, 62, 1066, room + 4, gridHeight(k, shown.size()), 80, ui.scroll[0]);
    g.push();
    g.clip(22, 62, 1074, room + 4);
    g.move(26, 66 - ui.scroll[0]);
    for (size_t i = 0; i < shown.size(); ++i) {
        const int m = shown[i];
        const AmpDevice& a = amps()[static_cast<size_t>(m)];
        const float cx = static_cast<float>(i % 4) * (k.w + k.gapX), cy = static_cast<float>(i / 4) * (k.h + k.gapY);
        card(ui, "amp_model=" + std::to_string(m), cx, cy, k.w, k.h, s.choice(kAmpModel) == m, [&ui, m] { ui.close(); ui.chooseAmp(m); }, [&] {
            drawAmpThumb(ui, m, cx + 1, cy + 1, k.w - 2, 121);
            g.text(cx + 12, cy + 143, kAmpLabels[m], style(18, theme::kGoldText, Align::Left));
            g.text(cx + 12, cy + 166, a.text, prose(14.5f, rgb(0xa9b2c4)));
            std::string tags;
            for (const char* t : a.tags) tags += (tags.empty() ? "" : "  \xC2\xB7  ") + std::string(t);
            g.text(cx + 12, cy + 187, tags, prose(14, theme::kFaint));
        });
    }
    g.pop();
    // below the pictures: whether an amp brings its cabinet
    const float y = 66 + room + 21;
    onOff(ui, "cabinet_follows", 26, y - 11, s.cabinetFollows(), [&s] { s.setCabinetFollows(!s.cabinetFollows()); });
    g.text(82, y, "WITH ITS CABINET", style(15, theme::kInk, Align::Left));
    const char* const now = s.choice(kCabinet) == 0 ? "No cabinet is on: that stays so" : s.userCabinet() ? "Your own IR stays"
                          : s.cabinetFollows() ? "Choosing an amp also brings the cabinet that belongs to it" : "Off: the cabinet stays as it is when you change the amp";
    g.text(214, y, now, prose(15, theme::kSoft));
    g.pop();
}

// ---------------------------------------------------------------- all cabinets
void allCabinets(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const std::vector<CabinetDevice>& all = cabinets();
    const Grid k { 4, 256, 190, 14, 12 };   // three rows fit without scrolling
    const float room = std::min(606.0f, gridHeight(k, all.size()));
    begin(ui, 1120, 66 + room + 14, "ALL CABINETS");
    scrollArea(ui, "cabinets.list", 26, 62, 1066, room + 4, gridHeight(k, all.size()), 80, ui.scroll[0]);
    g.push();
    g.clip(22, 62, 1074, room + 4);
    g.move(26, 66 - ui.scroll[0]);
    for (size_t i = 0; i < all.size(); ++i) {
        const CabinetDevice& c = all[i];
        const float cx = static_cast<float>(i % 4) * (k.w + k.gapX), cy = static_cast<float>(i / 4) * (k.h + k.gapY);
        const int value = c.value;
        card(ui, "cabinet=" + std::to_string(value), cx, cy, k.w, k.h, s.choice(kCabinet) == value, [&ui, value] { ui.close(); ui.s.set(kCabinet, static_cast<float>(value)); }, [&] {
            if (c.picture) g.picture(c.picture, cx + 58, cy + 6, 140, 126);
            else g.text(cx + 128, cy + 72, "NO CABINET", style(18, theme::kFaint));
            g.text(cx + 128, cy + 148, kCabLabels[value], style(18, theme::kGoldText));
            g.text(cx + 128, cy + 170, c.text, prose(14.5f, rgb(0xa9b2c4), Align::Centre));
        });
    }
    g.pop();
    g.pop();
}

// ---------------------------------------------------------------- presets
std::string firstWord(const char* name)
{
    const char* const space = std::strchr(name, ' ');
    return space ? std::string(name, space) : std::string(name);
}

void textField(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::string& text, const char* empty, Typing what, float left)
{
    Painter& g = ui.g;
    const bool typing = ui.typing == what;
    g.box(x, y, w, h, 6, theme::kField);
    g.frame(x, y, w, h, 6, typing ? theme::kGold : ui.hot(name) ? rgb(0x5d6a83) : theme::kEdge, typing ? 1.5f : 1.0f);
    const Style st = prose(17, theme::kInk);
    const float room = w - left - 40, wide = g.width(text, st), from = x + left;
    g.push();
    g.clip(from - 2, y, room + 6, h);
    const float shift = typing && wide > room ? room - wide : 0.0f;   // the end is what one types
    if (typing && ui.selectAll && !text.empty()) g.box(from - 2, y + 7, std::min(wide, room) + 4, h - 14, 2, fade(theme::kGold, 0.35f));
    if (text.empty()) g.text(from, y + 0.5f * h, empty, prose(16, theme::kFaint));
    else g.text(from + shift, y + 0.5f * h, typing ? text : g.fit(text, st, room), st);
    if (typing && !ui.selectAll) g.line(from + shift + wide + 1.5f, y + 8, from + shift + wide + 1.5f, y + h - 8, theme::kAmber, 1.5f);
    g.pop();
    ui.zone(name, x, y, w, h).click = [&ui, what] { ui.startTyping(what, false); };
}

void presets(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    begin(ui, 1120, 690, "PRESETS");
    const PresetQuery q = s.query();
    textField(ui, "search", 290, 14, 560, 34, q.text, "Search for a name, an amp or a style", Typing::Search, 40);
    g.icon(Icon::Search, 310, 31, 20, theme::kFaint);
    const auto ask = [&ui](const PresetQuery& n) { ui.s.search(n); ui.scroll[1] = 0; };
    if (!q.text.empty()) {
        Button b;
        b.icon = static_cast<int>(Icon::Close);
        b.plain = true;
        b.textSize = 16;
        b.ink = theme::kSoft;
        button(ui, "search.clear", 818, 16, 30, 30, "", [&ui] { ui.clearSearch(); }, b);
    }

    // ---- filters
    float y = 66;
    const auto part = [&](const char* title, float height, const std::vector<std::pair<std::string, bool>>& all, const std::function<void(size_t)>& choose, const char* zone) {
        Style st = style(14.5f, theme::kFaint, Align::Left);
        st.spacing = 0.06f;
        g.text(26, y + 9, title, st);
        y += 24;
        float x = 26;
        for (size_t i = 0; i < all.size(); ++i) {
            const float w = g.width(all[i].first, style(14, theme::kInk)) + 20;
            if (x + w > 272) { x = 26; y += 31; }
            chip(ui, std::string(zone) + "." + all[i].first, x, y, all[i].first, all[i].second, [choose, i] { choose(i); });
            x += w + 5;
        }
        y += 26 + height;
    };
    static const char* const kShow[] = { "All", "Favourites", "Factory", "Mine" };
    std::vector<std::pair<std::string, bool>> list;
    for (int i = 0; i < 4; ++i) list.push_back({ kShow[i], q.show == i });
    part("SHOW", 18, list, [q, ask](size_t i) { PresetQuery n = q; n.show = static_cast<PresetQuery::Show>(i); ask(n); }, "show");
    list = { { "All", q.amp < 0 } };
    for (int i = 0; i < kNumAmps; ++i) list.push_back({ firstWord(kAmpLabels[i]), q.amp == i });
    part("AMP", 18, list, [q, ask](size_t i) { PresetQuery n = q; n.amp = static_cast<int>(i) - 1; ask(n); }, "amp");
    list = { { "All", q.style.empty() } };
    for (const std::string& t : s.styles()) list.push_back({ t, q.style == t });
    const std::vector<std::string> styles = s.styles();
    part("STYLE", 18, list, [q, ask, styles](size_t i) { PresetQuery n = q; n.style = i ? styles[i - 1] : std::string(); ask(n); }, "style");

    // ---- the list
    constexpr float kRow = 36, kTop = 66, kRoom = 576, kLeft = 290, kWide = 796;
    const std::vector<int>& found = s.found();
    const float all = kRow * static_cast<float>(found.size());
    if (ui.showCurrent) {
        ui.showCurrent = false;
        const auto it = std::find(found.begin(), found.end(), s.preset());
        if (it != found.end()) {
            const float at = kRow * static_cast<float>(it - found.begin());
            if (at < ui.scroll[1] || at + kRow > ui.scroll[1] + kRoom) ui.scroll[1] = std::max(0.0f, at - 0.5f * (kRoom - kRow));
        }
    }
    scrollArea(ui, "presets.list", kLeft, kTop, kWide, kRoom, all, 3 * kRow, ui.scroll[1]);
    g.line(kLeft, kTop - 0.5f, kLeft + kWide, kTop - 0.5f, rgb(0x1d2534));
    g.push();
    g.clip(kLeft, kTop, kWide, kRoom);
    if (found.empty())
        g.text(kLeft + 0.5f * kWide, kTop + 90, q.show == PresetQuery::Mine && q.text.empty() ? "No presets of your own yet: SAVE stores the current sound"
                                              : q.show == PresetQuery::Favourites && q.text.empty() ? "No favourites here yet: click the star of a preset" : "Nothing found",
               prose(17, theme::kSoft, Align::Centre));
    const size_t first = static_cast<size_t>(ui.scroll[1] / kRow), last = std::min(found.size(), first + static_cast<size_t>(kRoom / kRow) + 2);
    for (size_t r = first; r < last; ++r) {
        const int i = found[r];
        const PresetItem* item = nullptr;
        for (const PresetItem& p : s.allPresets())
            if (p.index == i) { item = &p; break; }
        if (!item) continue;
        const std::string name = "preset." + std::to_string(i);
        const bool now = i == s.preset(), armed = ui.deleteArmed == i, hot = ui.hot(name) || ui.hot(name + ".star") || ui.hot(name + ".delete");
        const float at = kTop + kRow * static_cast<float>(r) - ui.scroll[1], middle = at + 0.5f * kRow;
        if (now) g.box(kLeft, at, kWide, kRow - 1, 0, rgb(0x2b2413));
        else if (hot) g.box(kLeft, at, kWide, kRow - 1, 0, rgb(0x171e2b));
        g.line(kLeft, at + kRow - 0.5f, kLeft + kWide, at + kRow - 0.5f, rgb(0x1d2534));
        const Style title = style(17, now ? theme::kAmber : item->user ? rgb(0x9fd0ff) : theme::kInk, Align::Left);
        g.text(kLeft + 46, middle, g.fit(item->name, title, 330), title);
        g.text(kLeft + 390, middle, kAmpLabels[std::clamp(item->amp, 0, kNumAmps - 1)], prose(15.5f, theme::kSoft));
        const std::string style_ = item->folder.empty() ? "Default" : folderName(item->folder);
        g.text(kLeft + 540, middle, style_, prose(15.5f, theme::kSoft));
        Zone& z = ui.zone(name, kLeft, at, kWide, kRow - 1);
        z.click = [&s, i] { s.loadPreset(i); };
        z.doubleClick = [&ui] { ui.close(); };
        const bool starred = s.isFavourite(i);
        g.star(kLeft + 22, middle, 8, starred, starred ? theme::kGold : ui.hot(name + ".star") ? theme::kAmber : rgb(0x5b667c));
        ui.zone(name + ".star", kLeft + 4, at, 36, kRow - 1).click = [&s, i] { s.toggleFavourite(i); };
        if (item->user) {
            Button b;
            b.textSize = 13;
            b.ink = armed ? theme::kBad : theme::kSoft;
            button(ui, name + ".delete", kLeft + kWide - 90, at + 5, 80, kRow - 11, armed ? "SURE?" : "DELETE", [&ui, i] { ui.deletePreset(i); }, b);
        }
    }
    g.pop();
    g.text(kLeft, 665, std::to_string(found.size()) + " of " + std::to_string(s.numPresets()) + " presets", prose(15, theme::kFaint));
    g.text(kLeft + kWide, 665, "Click: listen.   Double-click: take it and close.", prose(15, theme::kFaint, Align::Right));
    g.pop();
}

// ---------------------------------------------------------------- save
void save(Ui& ui)
{
    Painter& g = ui.g;
    begin(ui, 560, 214, "SAVE PRESET");
    textField(ui, "name", 26, 66, 508, 40, ui.presetName, "Name of the preset", Typing::PresetName, 12);
    const bool again = !ui.presetName.empty() && ui.s.replaces(ui.presetName);
    g.text(26, 126, again ? "Replaces your preset with this name" : "Stored under Mine in the preset browser", prose(15, again ? theme::kWarn : theme::kSoft));
    Button ok;
    ok.lit = true;
    ok.textSize = 15;
    button(ui, "save.cancel", 306, 158, 108, 36, "CANCEL", [&ui] { ui.close(); });
    button(ui, "save.ok", 426, 158, 108, 36, again ? "REPLACE" : "SAVE", [&ui] { ui.commitSave(); }, ok);
    g.pop();
}

// ---------------------------------------------------------------- settings
void settings(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    begin(ui, 780, 396, "SETTINGS");
    const auto row = [&](float y, const char* name, const char* text) {
        g.text(30, y, name, style(17, theme::kInk, Align::Left));
        g.text(30, y + 21, text, prose(14.5f, theme::kSoft));
    };
    row(88, "TUBE GLOW", "Orange heaters, blue glow that follows the current");
    choices(ui, "glow", 450, 80, 300, 34, { { "OFF", 0 }, { "SUBTLE", 1 }, { "STRONG", 2 } }, s.tubeGlow(), [&s](int v) { s.setTubeGlow(v); }, 14);
    row(158, "QUALITY", "Eco: less CPU load.   High: for mixing down");
    choices(ui, kQuality, 450, 150, 300, 34, { { "ECO", 2 }, { "NORMAL", 0 }, { "HIGH", 1 } }, 14);
    row(228, "SIZE OF THE WINDOW", "Can also be changed at the corner of the window");
    choices(ui, "window", 450, 220, 300, 34, { { "75 %", 75 }, { "100 %", 100 }, { "125 %", 125 }, { "150 %", 150 }, { "200 %", 200 } }, ui.host.size(), [&ui](int v) {
        ui.s.setWindowSize(v);
        ui.host.resizeTo(v);
    }, 14);
    row(298, "INTERFACE", "Maximum input level of your audio interface in dBu");
    const auto step = [&s](float d) { s.set(kInterface, 0.5f * std::round(2.0f * s.value(kInterface) + d)); };
    Button b;
    b.textSize = 20;
    b.icon = static_cast<int>(Icon::Left);
    button(ui, "interface.less", 540, 290, 36, 34, "", [step] { step(-1); }, b);
    b.icon = static_cast<int>(Icon::Right);
    button(ui, "interface.more", 714, 290, 36, 34, "", [step] { step(1); }, b);
    display(ui, 582, 290, 126, 34, s.text(kInterface), 17, theme::kGoldText);
    Zone& z = ui.zone("interface", 582, 290, 126, 34);
    z.param = kInterface;
    z.range = 440;
    char version[48];
    std::snprintf(version, sizeof version, "Bluesglow %d.%d.%d", BLUESGLOW_VERSION_MAJOR, BLUESGLOW_VERSION_MINOR, BLUESGLOW_VERSION_PATCH);
    g.text(30, 366, version, prose(14.5f, theme::kFaint));
    g.pop();
}

// ---------------------------------------------------------------- tuner
void tuner(Ui& ui)
{
    Painter& g = ui.g;
    begin(ui, 680, 360, "TUNER");
    constexpr float kMiddle = 340, kPerCent = 5.0f, kY = 236;
    const float f = ui.s.value(kMeterTuner);
    const bool heard = f >= 20.0f;
    float cents = 0.0f;
    Colour c = theme::kFaint;
    if (heard) {
        static const char* const kNotes[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const double midi = 69.0 + 12.0 * std::log2(static_cast<double>(f) / 440.0);
        const int n = static_cast<int>(std::lround(midi));
        cents = std::clamp(static_cast<float>((midi - n) * 100.0), -50.0f, 50.0f);
        c = std::fabs(cents) < 3.0f ? theme::kGood : std::fabs(cents) < 15.0f ? theme::kAmber : theme::kBad;
        Style big { 96, c, Align::Centre, Weight::Bold, 0.0f, false };
        const char* const name = kNotes[((n % 12) + 12) % 12];
        g.text(kMiddle, 132, name, big);
        g.text(kMiddle + 0.5f * g.width(name, big) + 8, 158, std::to_string(n / 12 - 1), style(20, fade(c, 0.8f), Align::Left));
        char b[48];
        std::snprintf(b, sizeof b, "%.1f Hz", static_cast<double>(f));
        g.text(80, 158, b, style(17, rgb(0xa9b2c4), Align::Left));
        std::snprintf(b, sizeof b, "%s%.1f cent", cents < -0.05f ? "\xE2\x88\x92" : "+", static_cast<double>(std::fabs(cents)));
        g.text(600, 158, b, style(17, c, Align::Right));
        g.lamp(56, kY, cents <= -3.0f, Painter::Lamp::Red, 1.0f, 1.2f);
        g.lamp(624, kY, cents >= 3.0f, Painter::Lamp::Red, 1.0f, 1.2f);
    } else {
        g.text(kMiddle, 132, "\xE2\x80\x93", { 96, rgb(0x5f6a80), Align::Centre, Weight::Bold, 0.0f, false });
        g.text(kMiddle, 196, "play a single string", prose(17, theme::kSoft, Align::Centre));
        g.lamp(56, kY, false, Painter::Lamp::Red, 1.0f, 1.2f);
        g.lamp(624, kY, false, Painter::Lamp::Red, 1.0f, 1.2f);
    }
    for (int i = -50; i <= 50; i += 5) {
        const bool big = i % 25 == 0;
        const float x = kMiddle + kPerCent * static_cast<float>(i), l = big ? 13.0f : 7.0f;
        g.line(x, kY - l, x, kY + l, i ? theme::kFaint : theme::kGood, i ? (big ? 2.0f : 1.4f) : 3.0f);
        if (big) g.text(x, kY + 28, i < 0 ? "\xE2\x88\x92" + std::to_string(-i) : (i ? "+" : "") + std::to_string(i), style(14, theme::kFaint));
    }
    if (heard) {
        const float x = kMiddle + kPerCent * cents;
        g.light(x, kY, 16, 34, fade(c, 0.5f));
        g.box(x - 2.5f, kY - 20, 5, 40, 2, c);
    }
    g.text(330, 318, "MUTE WHILE TUNING", style(15.5f, theme::kInk, Align::Right));
    onOff(ui, kTunerMute, 346, 307);
    g.pop();
}

} // namespace

void drawDialog(Ui& ui)
{
    switch (ui.dialog) {
    case Dialog::Amps: allAmps(ui); break;
    case Dialog::Cabinets: allCabinets(ui); break;
    case Dialog::Presets: presets(ui); break;
    case Dialog::Save: save(ui); break;
    case Dialog::Settings: settings(ui); break;
    case Dialog::Tuner: tuner(ui); break;
    case Dialog::None: break;
    }
}

} // namespace bf::ui
