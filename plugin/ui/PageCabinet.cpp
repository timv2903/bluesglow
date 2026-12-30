// Bluesglow – page CABINET & MICS: the cabinet, its speaker cut open, and the microphones in front of it
#include "Controls.hpp"

#include <algorithm>
#include <cmath>

namespace bf::ui {

namespace {

struct Mic { int on, type, position, distance, level, pan; const char* number; const char* prefix; };
constexpr Mic kMics[2] = { { -1, kMicType, kMicPosition, kMicDistance, kMicLevel, kMicPan, "1", "mic1" },
                           { kMic2On, kMic2Type, kMic2Position, kMic2Distance, kMic2Level, kMic2Pan, "2", "mic2" } };
Colour micColour(int k) { return k ? theme::kMic2 : theme::kMic1; }

// where the microphones stand in the drawing: 0 = middle and front edge of the cone
constexpr float kAxisX = 192, kAxisY = 172, kFromCentre = 7.0f, kPerPosition = 8.4f, kPerDistance = 30.0f;
struct MicPicture { const char* name; float w, h, x, y; float dotX, dotY; };   // x, y: its front in the picture
constexpr float kMicZoom = 0.72f;
constexpr MicPicture kPictures[] = { { "mic-dynamic", 200, 70, 10, 35, 96, 35 }, { "mic-ribbon", 70, 200, 35, 55, 35, 112 }, { "mic-condenser", 80, 200, 40, 57, 40, 112 } };
static_assert(sizeof(kPictures) / sizeof(kPictures[0]) == sizeof(kMicLabels) / sizeof(kMicLabels[0]), "a picture for every microphone");

float centimetres(float cm) { return kAxisX + 300.0f * std::log(cm / 2.0f) / std::log(30.0f); }

void cabinet(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const CabinetDevice* c = &cabinets().front();
    for (const CabinetDevice& d : cabinets())
        if (d.value == s.choice(kCabinet)) c = &d;
    if (!c->picture) {
        g.text(270, 200, "NO CABINET", style(26, rgb(0xc3cad8)));
        g.text(270, 232, c->text, prose(16, theme::kSoft, Align::Centre));
        return;
    }
    g.push();
    g.move(20, 0);
    g.picture(ui.grille ? c->picture : (std::string(c->picture) + "-speakers").c_str(), 0, 0, 500, 450);
    if (s.userCabinet()) {   // the file
        g.box(90, 176, 320, 98, 8, rgb(0x0a0d14, 0.93f));
        g.frame(90, 176, 320, 98, 8, theme::kEdge);
        const Style name = style(18, theme::kGoldText);
        if (s.irFile().empty()) {
            g.text(250, 199, "No file loaded", name);
            g.text(250, 221, "Until then it sounds like 1x12 Open Back", prose(14.5f, theme::kSoft, Align::Centre));
        } else {
            g.text(250, 199, g.fit(s.irName(), name, 296), name);
            const bool failed = s.irFailed();
            g.text(250, 221, failed ? "Cannot be read" : s.value(kMeterIr) > 0.5f ? "Loaded" : "Loads when the host plays audio",
                   prose(14.5f, failed ? theme::kBad : theme::kSoft, Align::Centre));
        }
        const bool file = !s.irFile().empty();
        button(ui, "ir.file", file ? 130 : 190, 238, 120, 26, file ? "OTHER FILE" : "LOAD FILE", [&ui] { ui.host.askForIr(ui.s.irFolder()); });
        if (file) button(ui, "ir.remove", 260, 238, 110, 26, "REMOVE", [&s] { s.removeIr(); });
    }
    if (!c->speakers.empty() && !ui.grille) {   // the microphones, seen from the front: 1 above the middle, 2 below
        const Box& speaker = c->speakers.front();
        for (int k = 0; k < 2; ++k) {
            if (k && !s.on(kMic2On)) continue;
            const float d = 11.0f + 0.086f * speaker.w * s.value(kMics[k].position);
            numberedDot(ui, speaker.x, speaker.y + (k ? d : -d), 11, kMics[k].number, micColour(k));
        }
    }
    g.pop();
}

void section(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    g.push();
    g.move(532, 14);
    g.gradient(0, 0, 652, 352, 8, rgb(0x1a1f2a), rgb(0x10141c), true);
    for (float cm : { 2.0f, 5.0f, 10.0f, 20.0f, 60.0f }) {
        const float x = centimetres(cm);
        g.line(x, 1, x, 328, rgb(0xffffff, 0.07f));
        g.text(x, 339, std::to_string(static_cast<int>(cm)) + " cm", style(13.5f, theme::kSoft));
    }
    for (float x = 156; x < 640; x += 13) g.line(x, kAxisY, x + 7, kAxisY, fade(theme::kGold, 0.35f));
    g.picture("speaker-section", 46, 22, 150, 300);
    const bool ir = s.irActive(), none = s.choice(kCabinet) == 0;
    g.text(632, 20, ir ? "the file contains the microphone" : none ? "no cabinet, no microphone" : "drag the microphones", prose(14.5f, theme::kSoft, Align::Right));
    g.push();
    g.clip(1, 1, 650, 350);
    // the second one lies on top: it is drawn last if it is switched on
    for (int i = 0; i < 2; ++i) {
        const int k = s.on(kMic2On) ? i : 1 - i;
        const Mic& m = kMics[k];
        const MicPicture& p = kPictures[s.choice(m.type)];
        const bool above = k == 0, turned = above && p.h > p.w;   // stands on its head
        const float x = kAxisX + kPerDistance * s.value(m.distance);
        const float y = kAxisY + (above ? -1.0f : 1.0f) * (kFromCentre + kPerPosition * s.value(m.position));
        const float left = x - p.x * kMicZoom, top = y - (turned ? p.h - p.y : p.y) * kMicZoom, w = p.w * kMicZoom, h = p.h * kMicZoom;
        g.push();
        if (ir || none || (k && !s.on(kMic2On))) g.opacity(0.25f);
        g.light(left + 0.5f * w + 3, top + 0.5f * h + 6, 0.5f * w + 8, 0.5f * h + 8, rgb(0x000000, 0.35f), false);
        if (turned) g.pictureUpsideDown(p.name, left, top, w, h);
        else g.picture(p.name, left, top, w, h);
        numberedDot(ui, left + p.dotX * kMicZoom, top + (turned ? p.h - p.dotY : p.dotY) * kMicZoom, 11, m.number, micColour(k));
        g.pop();
        Zone& z = ui.zone(std::string(m.prefix) + ".place", left, top, w, h);
        z.tip = "Mic " + std::string(m.number) + "   position " + s.text(m.position) + "   distance " + s.text(m.distance);
        const int position = m.position, distance = m.distance;
        z.press = [&ui, position, distance](float, float) {
            ui.dragFrom[0] = ui.s.value(position);
            ui.dragFrom[1] = ui.s.value(distance);
            ui.s.take(position);
            ui.s.take(distance);
        };
        z.drag = [&ui, position, distance, above](float dx, float dy) {
            ui.s.turn(distance, ui.dragFrom[1] + dx / kPerDistance);
            ui.s.turn(position, ui.dragFrom[0] + (above ? -dy : dy) / kPerPosition);
        };
        z.release = [&s] { s.letGo(); };
    }
    g.pop();
    g.frame(0, 0, 652, 352, 8, theme::kEdge);
    g.pop();
}

void channel(Ui& ui, int k, float x)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    const Mic& m = kMics[k];
    const bool ir = s.irActive(), none = s.choice(kCabinet) == 0, off = none || ir || (k && !s.on(kMic2On));
    g.push();
    g.move(x, 376);
    panel(ui, 0, 0, 322, 184);
    if (k && !none && !ir) onOff(ui, m.on, 268, 11);
    g.push();
    if (off) g.opacity(0.5f);
    numberedDot(ui, 24, 22, 12, m.number, micColour(k));
    if (k && (none || ir)) onOff(ui, m.on, 268, 11);
    choices(ui, m.type, 46, 8, k ? 214 : 266, 28, { { "DYNAMIC", 0 }, { "RIBBON", 1 }, { "CONDENSER", 2 } }, k ? 12.5f : 13.0f);
    g.pop();
    const std::pair<int, const char*> knobs[] = { { m.position, "POSITION" }, { m.distance, "DISTANCE" }, { m.level, "LEVEL" }, { m.pan, "PAN" } };
    float at = 46;
    for (const auto& [param, label] : knobs) {
        Knob q;
        q.size = 0.72f;
        q.label = label;
        q.value = true;
        g.push();
        // of a user IR the distance of the first microphone still counts: it adds the room
        if (off && !(ir && k == 0 && param == kMicDistance)) g.opacity(0.5f);
        knob(ui, param, at, 90, q);
        g.pop();
        at += 77;
    }
    g.pop();
}

} // namespace

void drawCabinetPage(Ui& ui)
{
    Painter& g = ui.g;
    Session& s = ui.s;
    g.box(0, 0, kWidth, kPageH, 0, rgb(0x10141c));
    g.light(288, 194, 720, 400, rgb(0x2b313d, 0.9f), false);
    cabinet(ui);

    Knob k;
    k.size = 0.8f;
    k.numbers = false;
    k.value = true;
    const bool none = s.choice(kCabinet) == 0;
    knob(ui, kSpeakerDrive, 78, 476, [&] { Knob q = k; q.label = "SPEAKER DRIVE"; return q; }());
    g.push();
    if (none || s.irActive()) g.opacity(0.5f);
    knob(ui, kCabBody, 194, 476, k);
    g.pop();
    g.push();
    if (none) g.opacity(0.5f);
    knob(ui, kRoom, 300, 476, k);
    g.text(436, 460, "ROOM SIZE", style(14.5f, theme::kPaper));
    choices(ui, kRoomSize, 366, 474, 140, 28, { { "S", 0 }, { "M", 1 }, { "L", 2 } }, 14.5f);
    g.pop();

    // test build of 13.2: the three cabinets it changes, as in 13.1 or new
    if (const int now = s.choice(kCabinet); !s.irActive() && (now == 2 || now == 4 || now == 6)) {
        g.text(436, 520, "CABINET", style(14.5f, theme::kPaper));
        choices(ui, "compare.cabinet", 366, 532, 140, 28, { { "13.1", 0 }, { "NEW", 9 } }, cabinetsOf131(s.value(kCabinets131)) ? 0 : 9,
                [&s](int v) { s.set(kCabinets131, static_cast<float>(v)); }, 14.5f);
    }

    section(ui);
    channel(ui, 0, 532);
    channel(ui, 1, 862);
}

} // namespace bf::ui
