// Bluesglow – the window: drawing order, mouse, keyboard
#include "Ui.hpp"

#include "Devices.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace bf::ui {

namespace {
constexpr std::uint32_t kDoubleClick = 350;   // ms
constexpr float kFine = 6.0f;           // with Shift
constexpr float kWheelStep = 0.025f, kWheelFine = 0.004f;
constexpr double kTurnPause = 0.4;      // s: then a new turn of the wheel begins
constexpr size_t kLongestText = 60;     // bytes
} // namespace

Ui::Ui(NVGcontext* vg, Session& session, UiHost& h) : g(vg), s(session), host(h) {}

void Ui::draw(float scale)
{
    zones_.clear();
    wires_.clear();
    ++picture_;
    if (std::getenv("BLUESGLOW_GUI_LOG")) g.record(&texts_);
    g.begin(scale, host.now());
    if (deleteArmed >= 0 && host.now() > deleteUntil) deleteArmed = -1;
    // the tuner may be switched by the host, too
    if (s.on(kTunerOn) && dialog == Dialog::None) dialog = Dialog::Tuner;
    if (!s.on(kTunerOn) && dialog == Dialog::Tuner) dialog = Dialog::None;

    g.box(0, 0, kWidth, kHeight, 0, rgb(0x0b0f17));
    drawHeader(*this);
    drawChain(*this);
    g.push();
    g.clip(0, kPageY, kWidth, kPageH);
    g.move(0, kPageY);
    switch (page) {
    case Page::Guitar: drawGuitarPage(*this); break;
    case Page::Pedals: drawPedalPage(*this); break;
    case Page::Amp: drawAmpPage(*this); break;
    case Page::Cabinet: drawCabinetPage(*this); break;
    case Page::Studio: drawStudioPage(*this); break;
    case Page::Inside: drawInsidePage(*this); break;
    }
    g.pop();
    if (page == Page::Amp && drawer != Drawer::None) drawDrawer(*this);
    else if (page == Page::Amp && s.asksForInterface()) drawInterfaceCard(*this);
    drawBottomBar(*this);
    if (page == Page::Pedals) drawCarriedPedal(*this);
    if (dialog != Dialog::None) {
        zones_.clear();
        texts_.clear();
        // a click next to the dialog closes it
        g.box(0, 0, kWidth, kHeight, 0, rgb(0x05070b, 0.8f));
        Zone& z = zone("backdrop", 0, 0, kWidth, kHeight);
        z.wall = true;
        z.click = [this] { close(); };
        drawDialog(*this);
    }
    drawToast();
    drawTip();
    if (const char* file = std::getenv("BLUESGLOW_GUI_LOG")) writeLog(file);
}

Zone& Ui::zone(const std::string& name, float x, float y, float w, float h)
{
    static Zone nowhere;
    if (passive) { nowhere = Zone(); return nowhere; }
    Zone z;
    z.name = name;
    z.box = overlap(g.onCanvas(x, y, w, h), g.clipBox());
    z.zoom = g.zoomed();
    zones_.push_back(std::move(z));
    return zones_.back();
}

void Ui::wall(const std::string& name, float x, float y, float w, float h)
{
    Zone& z = zone(name, x, y, w, h);
    z.wall = true;
    const Box b = z.box;
    const auto covered = [&b](const Box& q) { return q.x >= b.x && q.y >= b.y && q.x + q.w <= b.x + b.w && q.y + q.h <= b.y + b.h; };
    zones_.erase(std::remove_if(zones_.begin(), zones_.end() - 1, [&](const Zone& q) { return covered(q.box); }), zones_.end() - 1);
    texts_.erase(std::remove_if(texts_.begin(), texts_.end(), [&](const Painter::Drawn& d) { return covered(d.box); }), texts_.end());
}

bool Ui::over(float x, float y, float w, float h) const noexcept
{
    return dialog == Dialog::None && !holding_ && overlap(g.onCanvas(x, y, w, h), g.clipBox()).has(mouseX_, mouseY_);
}
int Ui::find(float x, float y) const
{
    for (int i = static_cast<int>(zones_.size()) - 1; i >= 0; --i) {
        const Zone& z = zones_[static_cast<size_t>(i)];
        if (!z.box.has(x, y)) continue;
        if (z.round) {
            const float r = 0.5f * z.box.w, dx = x - z.box.x - r, dy = y - z.box.y - 0.5f * z.box.h;
            if (dx * dx + dy * dy > r * r) continue;
        }
        return i;
    }
    return -1;
}

// ---------------------------------------------------------------- the pedalboard
namespace {
constexpr float kLift = 6.0f;           // way of the mouse that makes a click a move
constexpr double kGlide = 0.055;        // s: time constant of the way to a new place
} // namespace

PedalOrder Ui::board() const noexcept
{
    PedalOrder o = s.order();
    if (carried.lifted) o.place(carried.pedal, carried.to);
    return o;
}
Box Ui::carriedBox(float height) const
{
    const Carried& c = carried;
    const float w = c.rest.w * height / c.rest.h;
    return { c.rest.x + c.dx + c.gripX * (c.rest.w - w), c.rest.y + c.dy + c.gripY * (c.rest.h - height), w, height };
}
void Ui::carry(float dx, float dy)
{
    if (carried.pedal < 0) return;
    carried.dx = dx;
    carried.dy = dy;
    const PedalOrder now = s.order();
    if (!carried.lifted) {
        if (std::fabs(dx) + std::fabs(dy) < kLift) return;
        carried.lifted = true;
        carried.to = now.find(carried.pedal);
        carried.height = carried.rest.h;
    }
    if (carried.shelf && carried.rest.y + carried.gripY * carried.rest.h + dy > kShelfY) {
        carried.to = -1;
        return;
    }
    // the place whose middle is next to the middle of the pedal; the one it has is a little stickier
    const int n = static_cast<int>(now.size()), places = now.find(carried.pedal) < 0 && n < kBoardRoom ? n + 1 : n;
    float best = 1e9f;
    int to = carried.to;
    for (int t = 0; t < places; ++t) {
        PedalOrder o = now;
        o.place(carried.pedal, t);
        const Box q = carried.places(o)[static_cast<size_t>(t)], b = carriedBox(q.h);
        const float d = std::hypot(b.x + 0.5f * b.w - q.x - 0.5f * q.w, b.y + 0.5f * b.h - q.y - 0.5f * q.h) - (t == carried.to ? 0.06f * b.h : 0.0f);
        if (d < best) { best = d; to = t; }
    }
    carried.to = to;
}
Zone& Ui::pedalZone(const std::string& name, const Box& b, int pedal, PedalPlaces places, const Box& picture, bool shelf, const std::function<void()>& click, float below)
{
    Zone& z = zone(name, b.x, b.y, b.w, b.h);
    const float left = picture.x - b.x, top = picture.y - b.y;
    const Box rest = { picture.x, picture.y + below, picture.w, picture.h };
    z.press = [this, pedal, places, rest, shelf, left, top](float x, float y) {
        carried = Carried();
        carried.pedal = pedal;
        carried.places = places;
        carried.shelf = shelf;
        carried.rest = rest;
        carried.gripX = (x - left) / rest.w;
        carried.gripY = std::clamp((y - top) / rest.h, 0.0f, 1.0f);
        if (carried.gripX < 0.0f || carried.gripX > 1.0f) {   // taken by its name: it comes to the mouse
            carried.rest.x += (carried.gripX - 0.5f) * rest.w;
            carried.gripX = 0.5f;
        }
    };
    z.drag = [this](float dx, float dy) { carry(dx, dy); };
    z.release = [this, click] {
        const Carried c = carried;
        carried = Carried();
        if (c.lifted) s.placePedal(c.pedal, c.to);
        else if (c.pedal >= 0 && click) click();
        repaint();
    };
    return z;
}
void Ui::glide(Glide& a, float x, float y)
{
    if (a.picture + 1 != picture_ && a.picture != picture_) {   // it was not on the last picture
        a.x = x;
        a.y = y;
        a.moving = false;
    } else if (std::fabs(a.x - x) + std::fabs(a.y - y) > 0.5f) {
        const double dt = a.moving ? std::min(g.now() - a.at, 0.05) : 0.016;
        const float k = static_cast<float>(1.0 - std::exp(-dt / kGlide));
        a.x += k * (x - a.x);
        a.y += k * (y - a.y);
        a.moving = true;
        repaint();
    } else {
        a.x = x;
        a.y = y;
        a.moving = false;
    }
    a.picture = picture_;
    a.at = g.now();
}

// ---------------------------------------------------------------- mouse
void Ui::mouse(bool press, float x, float y, bool shift, std::uint32_t at)
{
    mouseX_ = x;
    mouseY_ = y;
    repaint();
    if (!press) {
        if (!holding_) return;
        holding_ = false;
        if (grabbed_.param >= 0) s.letGo();
        else if (grabbed_.release) grabbed_.release();
        motion(x, y, shift);
        return;
    }
    if (holding_) return;
    ++presses_;
    pressedAfter_ = at - pressedAt_;
    pressedAt_ = at;
    const int i = find(x, y);
    if (i < 0) {
        lastClick_.clear();
        if (typing == Typing::Search) endTyping();
        return;
    }
    grabbed_ = zones_[static_cast<size_t>(i)];   // the next picture has new ones
    const bool twice = grabbed_.name == lastClick_ && at - lastClickAt_ < kDoubleClick;   // the clock of the system may start anew
    lastClick_ = twice ? std::string() : grabbed_.name;
    lastClickAt_ = at;
    if (typing == Typing::Search && grabbed_.name != "search") endTyping();   // the keys belong to the host again

    if (grabbed_.param >= 0) {
        if (twice) { s.set(grabbed_.param, s.defaultOf(grabbed_.param)); return; }
        holding_ = true;
        fine_ = shift;
        pressX_ = x;
        pressY_ = y;
        position_ = s.position(grabbed_.param);
        s.take(grabbed_.param);
        return;
    }
    if (twice && grabbed_.doubleClick) { grabbed_.doubleClick(); return; }
    if (grabbed_.click) { grabbed_.click(); return; }
    if (grabbed_.press || grabbed_.drag) {
        holding_ = true;
        fine_ = shift;
        pressX_ = x;
        pressY_ = y;
        if (grabbed_.press) grabbed_.press((x - grabbed_.box.x) / grabbed_.zoom, (y - grabbed_.box.y) / grabbed_.zoom);
    }
}

void Ui::motion(float x, float y, bool shift)
{
    mouseX_ = x;
    mouseY_ = y;
    if (holding_) {
        if (std::fabs(x - pressX_) + std::fabs(y - pressY_) > 2.0f) lastClick_.clear();   // turned: the next press is no double click
        if (shift != fine_) {   // go on from here
            fine_ = shift;
            if (grabbed_.param >= 0) {
                pressX_ = x;
                pressY_ = y;
                position_ = s.position(grabbed_.param);
            }
        }
        if (grabbed_.param >= 0) {
            const float range = grabbed_.range * (fine_ ? kFine : 1.0f);
            s.turn(grabbed_.param, Session::valueAt(grabbed_.param, position_ + (pressY_ - y) / range));
        } else if (grabbed_.drag) {
            grabbed_.drag((x - pressX_) / grabbed_.zoom, (y - pressY_) / grabbed_.zoom);
            repaint();
        }
        return;
    }
    const int i = find(x, y);
    const std::string now = i < 0 ? std::string() : zones_[static_cast<size_t>(i)].name;
    if (now != hot_) { hot_ = now; repaint(); }
}

void Ui::wheel(float dy, float x, float y, bool shift)
{
    if (holding_ || dy == 0.0f) return;
    for (int i = static_cast<int>(zones_.size()) - 1; i >= 0; --i) {
        const Zone& z = zones_[static_cast<size_t>(i)];
        if (!z.box.has(x, y)) continue;
        if (z.steps) {
            // a notch is one step. Touchpads and fine wheels send many small parts of one
            const double now = host.now();
            if (z.name != turnedZone_ || now - turnedAt_ > kTurnPause || turned_ * dy < 0.0f) turned_ = 0.0f;
            turnedZone_ = z.name;
            turnedAt_ = now;
            turned_ += dy;
            const int n = static_cast<int>(turned_ + (turned_ > 0.0f ? 0.01f : -0.01f));
            if (n == 0) return;
            turned_ -= static_cast<float>(n);
            const std::function<void(int)> step = z.steps;
            step(n > 0 ? -1 : 1);
            repaint();
            return;
        }
        if (z.wheel) {
            const std::function<void(float)> turn = z.wheel;
            turn(dy);
            repaint();
            return;
        }
        if (z.param >= 0) {
            const int p = z.param;
            const ParamInfo& info = kParamInfo[p];
            if (info.type == PType::Enum) s.nudge(p, s.value(p) + (dy > 0.0f ? 1.0f : -1.0f));
            else if (p == kPitchShift) s.nudge(p, s.value(p) + (dy > 0.0f ? 1.0f : -1.0f));
            else s.nudge(p, Session::valueAt(p, s.position(p) + dy * (shift ? kWheelFine : kWheelStep)));
            repaint();
            return;
        }
        if (z.wall) return;
    }
}

int Ui::cabinetWith(int model) const
{
    const int now = s.choice(kCabinet);
    // someone who uses an IR of their own or none at all keeps it
    return s.cabinetFollows() && now != 0 && now != kCabUserIr ? amps()[static_cast<size_t>(model)].cabinet : -1;
}
void Ui::turnToAmp(int d)
{
    const int model = (s.choice(kAmpModel) + d + kNumAmps) % kNumAmps;
    s.setAmp(model, cabinetWith(model), true);
}
void Ui::turnToCabinet(int d)
{
    const std::vector<CabinetDevice>& all = cabinets();
    const int n = static_cast<int>(all.size());
    int at = 0;
    while (at + 1 < n && all[static_cast<size_t>(at)].value != s.choice(kCabinet)) ++at;
    const auto silent = [this](int c) { return c == 0 || (c == kCabUserIr && s.irName().empty()); };
    do at = (at + d + n) % n;
    while (silent(all[static_cast<size_t>(at)].value));
    s.nudge(kCabinet, static_cast<float>(all[static_cast<size_t>(at)].value));
}

// ---------------------------------------------------------------- keyboard
void Ui::startTyping(Typing what, bool select)
{
    typing = what;
    selectAll = select;
    host.takeKeyboard();
    repaint();
}
void Ui::endTyping()
{
    if (typing == Typing::None) return;
    typing = Typing::None;
    selectAll = false;
    host.giveKeyboardBack();
    repaint();
}
void Ui::fieldChanged()
{
    if (typing == Typing::Search) {
        PresetQuery q = s.query();
        q.text = searchText_;
        s.search(q);
        scroll[1] = 0;
    }
    repaint();
}
bool Ui::key(Key k)
{
    if (typing == Typing::None) return false;
    switch (k) {
    case Key::Enter:
        if (typing == Typing::PresetName) commitSave();
        else close();
        break;
    case Key::Escape:
        if (typing == Typing::PresetName) close();
        else endTyping();
        break;
    case Key::Up:
    case Key::Down:
        if (typing == Typing::Search) { s.stepPreset(k == Key::Up ? -1 : 1); showCurrent = true; }
        break;
    case Key::Backspace: {
        std::string& t = field();
        if (selectAll) t.clear();
        selectAll = false;
        while (!t.empty()) {   // one UTF-8 character
            const unsigned char c = static_cast<unsigned char>(t.back());
            t.pop_back();
            if ((c & 0xC0) != 0x80) break;
        }
        fieldChanged();
        break;
    }
    case Key::Other: break;
    }
    repaint();
    return true;   // the host gets no key while one types
}
bool Ui::character(uint32_t code, const char* utf8)
{
    if (typing == Typing::None) return false;
    if (code < 0x20 || code == 0x7F) return true;
    std::string& t = field();
    if (selectAll) t.clear();   // typing replaces the suggestion
    selectAll = false;
    if (t.size() < 40 && t.size() + std::string(utf8).size() <= kLongestText) t += utf8;
    fieldChanged();
    return true;
}

// ---------------------------------------------------------------- where one is
void Ui::go(Page p)
{
    page = p;
    if (p == Page::Inside) {   // the values from last time are no longer true
        inside.live = inside.missed = false;
        inside.at = host.now();
    }
    if (p != Page::Guitar) pointAtInterface = false;
    drawer = Drawer::None;
    repaint();
}
void Ui::open(Dialog d)
{
    close();
    dialog = d;
    if (d == Dialog::Presets) {
        s.refreshUserPresets();
        searchText_ = s.query().text;
        showCurrent = true;
    }
    if (d == Dialog::Amps || d == Dialog::Cabinets) scroll[0] = 0;
    if (d == Dialog::Save) {
        s.refreshUserPresets();
        presetName = s.suggestedName();
        startTyping(Typing::PresetName, true);
    }
    repaint();
}
void Ui::close()
{
    if (dialog == Dialog::Tuner && s.on(kTunerOn)) s.set(kTunerOn, 0.0f);
    dialog = Dialog::None;
    deleteArmed = -1;
    endTyping();
    repaint();
}
void Ui::deletePreset(int index)
{
    if (deleteArmed == index) {
        deleteArmed = -1;
        s.deletePreset(index);
    } else {
        deleteArmed = index;
        deleteUntil = host.now() + 3.0;
    }
    repaint();
}
void Ui::clearSearch()
{
    searchText_.clear();
    PresetQuery q = s.query();
    q.text.clear();
    s.search(q);
    scroll[1] = 0;
    repaint();
}
void Ui::commitSave()
{
    const std::string name = presetName;
    if (sanitizePresetName(name).empty()) { s.say("Enter a name first"); return; }
    close();
    s.savePreset(name);
}

// the current of the simulated power tubes, from a little below its value at rest to that of hard playing
float Ui::tubeLight() const
{
    const AmpDevice& a = amps()[static_cast<size_t>(s.choice(kAmpModel))];
    const float dark = 0.8f * a.idleMa;
    return std::clamp((s.value(kMeterTubes) - dark) / (a.topMa - dark), 0.0f, 1.0f);
}
bool Ui::shows(int param) const noexcept
{
    if (param == kMeterTuner) return dialog == Dialog::Tuner;
    if (param == kMeterTubes) return page == Page::Amp && dialog == Dialog::None && glow() > 0.0f;
    if (param == kMeterComp || param == kMeterRadio) return page == Page::Pedals;
    if (param == kMeterNoise || param == kMeterGate) return page == Page::Guitar;
    return true;
}
float Ui::glow() const noexcept { return s.tubeGlow() == 0 ? 0.0f : s.tubeGlow() == 1 ? 0.45f : 1.0f; }

// ---------------------------------------------------------------- on top of everything
void Ui::drawToast()
{
    if (s.message().empty()) return;
    const Style st = style(17, s.messageIsError() ? theme::kBad : theme::kGoldText);
    const std::string t = g.fit(s.message(), st, 1000);
    const float w = g.width(t, st) + 40;
    // beside the shelf, where it does not lie on a pedal
    const bool bar = page == Page::Pedals && dialog == Dialog::None && w < barEnd - shelfEnd;
    const float x = bar ? barEnd - w : 0.5f * (kWidth - w), y = bar ? kBottomY - 2 : kBottomY - 58;
    g.shadow(x, y + 3, w, 38, 8, 16, rgb(0x000000, 0.8f));
    g.box(x, y, w, 38, 8, rgb(0x0a0d14, 0.97f));
    g.frame(x, y, w, 38, 8, s.messageIsError() ? theme::kBad : theme::kGold);
    g.text(x + 0.5f * w, y + 19, t, st);
}

// name and value of the control under the mouse
void Ui::drawTip()
{
    tip_.clear();
    const Zone* z = nullptr;
    if (holding_) z = &grabbed_;
    else {
        const int i = find(mouseX_, mouseY_);
        const std::string now = i < 0 ? std::string() : zones_[static_cast<size_t>(i)].name;
        if (now != hot_) { hot_ = now; repaint(); }   // the page may have changed under the mouse
        if (i >= 0) z = &zones_[static_cast<size_t>(i)];
    }
    if (!z || typing != Typing::None || carried.lifted) return;
    std::string t = z->tip;
    if (t.empty() && z->param >= 0) t = s.name(z->param) + "   " + s.text(z->param);
    if (t.empty()) return;
    tip_ = t;
    const Style st = style(15, theme::kGoldText);
    const float w = g.width(t, st) + 20, h = 26;
    const float x = std::clamp(z->box.x + 0.5f * (z->box.w - w), 6.0f, kWidth - w - 6.0f);
    float y = z->box.y - h - 6.0f;
    if (y < 4.0f) y = z->box.y + z->box.h + 8.0f;
    if (z->box.y >= kChainY && z->box.y + z->box.h <= kPageY) y = kPageY + 6.0f;   // the levels above stay free
    if (page == Page::Pedals && dialog == Dialog::None && z->box.y >= kPageY + kShelfY) y = kPageY + kShelfY - h - 5.0f;   // so do the types on the shelf
    g.box(x, y, w, h, 5, rgb(0x0a0d14, 0.97f));
    g.frame(x, y, w, h, 5, theme::kGold);
    g.record(nullptr);   // may lie on top of other texts
    g.text(x + 0.5f * w, y + 0.5f * h, t, st);
    if (std::getenv("BLUESGLOW_GUI_LOG")) g.record(&texts_);
}

void Ui::writeLog(const char* file)
{
    std::string text;
    char b[200];
    const auto place = [&](const Box& q) {
        std::snprintf(b, sizeof b, "\t%.1f\t%.1f\t%.1f\t%.1f", static_cast<double>(q.x), static_cast<double>(q.y), static_cast<double>(q.w), static_cast<double>(q.h));
        text += b;
    };
    std::snprintf(b, sizeof b, "missing pictures\t%d\n", g.missingPictures());
    text += b;
    const auto moves = [this](const Glide& a) { return a.picture == picture_ && a.moving; };
    if (std::any_of(std::begin(onBoard), std::end(onBoard), moves) || std::any_of(std::begin(inChain), std::end(inChain), moves)) text += "gliding\n";
    for (const Zone& z : zones_) {
        text += "zone\t" + z.name;
        place(z.box);
        text += z.param >= 0 ? std::string("\t") + kParamInfo[z.param].symbol : "\t-";
        text += z.wall ? "\twall\n" : z.round ? "\tround\n" : "\t-\n";
    }
    for (const Box& q : wires_) {
        text += "wire";
        place(q);
        text += "\n";
    }
    std::snprintf(b, sizeof b, "presses\t%u\t%u\n", static_cast<unsigned>(presses_), static_cast<unsigned>(pressedAfter_));
    text += b;
    if (!tip_.empty()) text += "tip\t" + tip_ + "\n";
    for (const Painter::Drawn& d : texts_) {
        text += "text\t" + d.text;
        place(d.box);
        place(d.clip);
        text += "\n";
    }
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
        const ParamInfo& p = kParamInfo[i];
        std::snprintf(b, sizeof b, "value\t%s\t%.5f\t%g\t%g\t%g\n", p.symbol, static_cast<double>(s.value(i)), static_cast<double>(p.min), static_cast<double>(p.max), static_cast<double>(p.def));
        text += b;
    }
    text += std::string("preset\t") + s.presetName(s.preset()) + (s.modified() ? "\tmodified\n" : "\t-\n");
    text += "message\t" + s.message() + "\n";
    if (text == logged_) return;
    logged_ = text;
    text += "drawn\t" + std::to_string(inside.drawn) + "\n";   // not worth a new file by itself
    std::string error;
    replaceFile(utf8ToPath(file), text, error);
}

} // namespace bf::ui
