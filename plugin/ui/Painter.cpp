// Bluesglow – drawing: texts, shapes, pictures, lamps, symbols
#include "Painter.hpp"

#include "Assets.hpp"

#include <algorithm>
#include <cmath>

namespace bf::ui {

namespace {
// NanoVG measures a font from the top of its capitals with accents to the bottom of its descenders:
// 1.2 em in Barlow Condensed
constexpr float kFontHeight = 1.2f;
constexpr float kPi = 3.14159265f;
} // namespace

Painter::Painter(NVGcontext* vg) : vg_(vg), pictures_(vg)
{
    static const char* const kFiles[] = { "BarlowCondensed-Medium.ttf", "BarlowCondensed-SemiBold.ttf", "BarlowCondensed-Bold.ttf" };
    const int fallback = nvgFindFont(vg_, "__dpf_dejavusans_ttf__");   // letters Barlow does not have (names of presets)
    for (int i = 0; i < 3; ++i) {
        const Asset* const a = findAsset(kFiles[i]);
        if (!a) continue;
        fonts_[i] = nvgFindFont(vg_, kFiles[i]);
        if (fonts_[i] >= 0) continue;
        fonts_[i] = nvgCreateFontMem(vg_, kFiles[i], const_cast<unsigned char*>(a->data), static_cast<int>(a->size()), 0);
        if (fallback >= 0 && fonts_[i] >= 0) nvgAddFallbackFontId(vg_, fonts_[i], fallback);
    }
}

void Painter::begin(float scale, double now)
{
    now_ = now;
    pictures_.tidy(now);
    places_.clear();
    place_ = Place();
    place_.clip = { 0, 0, 1e6f, 1e6f };
    if (recorded_) recorded_->clear();
    nvgScale(vg_, scale, scale);
}

// ---------------------------------------------------------------- place
void Painter::push() { places_.push_back(place_); nvgSave(vg_); }
void Painter::pop()
{
    nvgRestore(vg_);
    if (places_.empty()) return;
    place_ = places_.back();
    places_.pop_back();
}
void Painter::move(float dx, float dy)
{
    place_.x += dx * place_.zoom;
    place_.y += dy * place_.zoom;
    nvgTranslate(vg_, dx, dy);
}
void Painter::zoom(float z) { place_.zoom *= z; nvgScale(vg_, z, z); }
void Painter::clip(float x, float y, float w, float h)
{
    place_.clip = overlap(place_.clip, onCanvas(x, y, w, h));
    nvgIntersectScissor(vg_, x, y, w, h);
}
void Painter::opacity(float a) { nvgGlobalAlpha(vg_, a); }
Box Painter::onCanvas(float x, float y, float w, float h) const noexcept
{
    return { place_.x + x * place_.zoom, place_.y + y * place_.zoom, w * place_.zoom, h * place_.zoom };
}

// ---------------------------------------------------------------- text
void Painter::setFont(const Style& st)
{
    nvgFontFaceId(vg_, fonts_[static_cast<int>(st.weight)]);
    nvgFontSize(vg_, st.size * kFontHeight);
    nvgTextLetterSpacing(vg_, st.spacing * st.size);
}

float Painter::width(const std::string& s, const Style& st)
{
    setFont(st);
    nvgTextAlign(vg_, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    const float w = nvgTextBounds(vg_, 0, 0, s.c_str(), nullptr, nullptr);
    return s.empty() ? 0.0f : w - st.spacing * st.size;   // not the space behind the last letter
}

void Painter::put(float x, float y, const std::string& s, const Style& st)
{
    if (st.shadow) {
        nvgFillColor(vg_, rgb(0x000000, 0.75f * st.colour.a));
        nvgFontBlur(vg_, 0.12f * st.size);
        nvgText(vg_, x, y + 1.0f, s.c_str(), nullptr);
        nvgFontBlur(vg_, 0.0f);
    }
    nvgFillColor(vg_, st.colour);
    nvgText(vg_, x, y, s.c_str(), nullptr);
}

float Painter::text(float x, float y, const std::string& s, const Style& st)
{
    if (s.empty()) return 0.0f;
    const float w = width(s, st);   // sets the font, too
    if (!letters_) return w;
    if (st.align == Align::Centre) x -= 0.5f * w;
    else if (st.align == Align::Right) x -= w;
    put(x, y, s, st);
    // the capitals reach from 0.3 em above the middle to 0.4 em below
    if (recorded_) recorded_->push_back({ s, onCanvas(x, y - 0.3f * st.size, w, 0.7f * st.size), place_.clip });
    return w;
}

float Painter::turnedText(float x, float y, float angle, const std::string& s, const Style& st)
{
    if (!letters_) return width(s, st);
    nvgSave(vg_);
    nvgTranslate(vg_, x, y);
    nvgRotate(vg_, angle);
    const float w = width(s, st);
    put(-0.5f * w, 0.0f, s, st);
    nvgRestore(vg_);
    return w;
}

std::string Painter::fit(const std::string& s, const Style& st, float maxWidth)
{
    if (width(s, st) <= maxWidth) return s;
    std::string t = s;
    while (!t.empty()) {
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();   // a whole UTF-8 character
        if (!t.empty()) t.pop_back();
        while (!t.empty() && t.back() == ' ') t.pop_back();
        const std::string u = t + "\xE2\x80\xA6";
        if (width(u, st) <= maxWidth) return u;
    }
    return t;
}

int Painter::paragraph(float x, float y, float w, float lineHeight, const std::string& s, const Style& st)
{
    int lines = 0;
    std::string line;
    const auto flush = [&] {
        if (!line.empty()) text(x, y + lineHeight * static_cast<float>(lines++), line, st);
        line.clear();
    };
    for (size_t at = 0; at < s.size();) {
        size_t end = s.find(' ', at);
        if (end == std::string::npos) end = s.size();
        const std::string word = s.substr(at, end - at), longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && width(longer, st) > w) { flush(); line = word; }
        else line = longer;
        at = end + 1;
    }
    flush();
    return lines;
}

// ---------------------------------------------------------------- shapes
namespace {
void path(NVGcontext* vg, float x, float y, float w, float h, float r)
{
    nvgBeginPath(vg);
    if (r > 0.0f) nvgRoundedRect(vg, x, y, w, h, r);
    else nvgRect(vg, x, y, w, h);
}
} // namespace

void Painter::box(float x, float y, float w, float h, float r, Colour c)
{
    if (w <= 0.0f || h <= 0.0f) return;
    path(vg_, x, y, w, h, std::min(r, 0.5f * std::min(w, h)));
    nvgFillColor(vg_, c);
    nvgFill(vg_);
}
void Painter::gradient(float x, float y, float w, float h, float r, Colour first, Colour second, bool sideways)
{
    if (w <= 0.0f || h <= 0.0f) return;
    path(vg_, x, y, w, h, r);
    nvgFillPaint(vg_, sideways ? nvgLinearGradient(vg_, x, y, x + w, y, first, second) : nvgLinearGradient(vg_, x, y, x, y + h, first, second));
    nvgFill(vg_);
}
void Painter::frame(float x, float y, float w, float h, float r, Colour c, float width)
{
    path(vg_, x + 0.5f * width, y + 0.5f * width, w - width, h - width, r);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    nvgStroke(vg_);
}
void Painter::dashedFrame(float x, float y, float w, float h, float r, Colour c)
{
    const auto dashes = [&](float x0, float y0, float x1, float y1) {
        const float len = std::hypot(x1 - x0, y1 - y0);
        const int n = std::max(1, static_cast<int>(len / 10.0f));
        for (int i = 0; i < n; ++i) {
            const float a = (static_cast<float>(i) + 0.2f) / static_cast<float>(n), b = (static_cast<float>(i) + 0.8f) / static_cast<float>(n);
            nvgMoveTo(vg_, x0 + a * (x1 - x0), y0 + a * (y1 - y0));
            nvgLineTo(vg_, x0 + b * (x1 - x0), y0 + b * (y1 - y0));
        }
    };
    nvgBeginPath(vg_);
    dashes(x + r, y, x + w - r, y);
    dashes(x + r, y + h, x + w - r, y + h);
    dashes(x, y + r, x, y + h - r);
    dashes(x + w, y + r, x + w, y + h - r);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, 1.0f);
    nvgStroke(vg_);
}
void Painter::line(float x0, float y0, float x1, float y1, Colour c, float width)
{
    nvgBeginPath(vg_);
    nvgMoveTo(vg_, x0, y0);
    nvgLineTo(vg_, x1, y1);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    nvgStroke(vg_);
}
void Painter::polyline(const std::vector<float>& p, Colour c, float width)
{
    nvgBeginPath(vg_);
    for (size_t i = 0; i + 1 < p.size(); i += 2) {
        if (i == 0) nvgMoveTo(vg_, p[0], p[1]);
        else nvgLineTo(vg_, p[i], p[i + 1]);
    }
    nvgLineJoin(vg_, NVG_ROUND);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    nvgStroke(vg_);
}
void Painter::curve(const std::vector<float>& p, Colour c, float width)
{
    nvgBeginPath(vg_);
    nvgMoveTo(vg_, p[0], p[1]);
    for (size_t i = 2; i + 5 < p.size(); i += 6) nvgBezierTo(vg_, p[i], p[i + 1], p[i + 2], p[i + 3], p[i + 4], p[i + 5]);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    nvgStroke(vg_);
}
void Painter::circle(float x, float y, float r, Colour c)
{
    nvgBeginPath(vg_);
    nvgCircle(vg_, x, y, r);
    nvgFillColor(vg_, c);
    nvgFill(vg_);
}
void Painter::ring(float x, float y, float r, Colour c, float width)
{
    nvgBeginPath(vg_);
    nvgCircle(vg_, x, y, r);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    nvgStroke(vg_);
}
void Painter::light(float x, float y, float rx, float ry, Colour c, bool add)
{
    if (c.a <= 0.003f) return;
    nvgSave(vg_);
    if (add) nvgGlobalCompositeOperation(vg_, NVG_LIGHTER);
    nvgTranslate(vg_, x, y);
    nvgScale(vg_, rx, ry);
    nvgBeginPath(vg_);
    nvgRect(vg_, -1, -1, 2, 2);
    // two cones, one inside the other: rounder than a single one
    Colour half = fade(c, 0.5f);
    nvgFillPaint(vg_, nvgRadialGradient(vg_, 0, 0, 0.0f, 1.0f, half, fade(half, 0.0f)));
    nvgFill(vg_);
    nvgFillPaint(vg_, nvgRadialGradient(vg_, 0, 0, 0.0f, 0.55f, half, fade(half, 0.0f)));
    nvgFill(vg_);
    nvgRestore(vg_);
}
void Painter::shadow(float x, float y, float w, float h, float r, float blur, Colour c)
{
    nvgBeginPath(vg_);
    nvgRect(vg_, x - blur, y - blur, w + 2 * blur, h + 2 * blur);
    nvgFillPaint(vg_, nvgBoxGradient(vg_, x, y, w, h, r, blur, c, fade(c, 0.0f)));
    nvgFill(vg_);
}

// ---------------------------------------------------------------- pictures
void Painter::fillPicture(const Picture& p, const NVGpaint& paint, float x, float y, float w, float h)
{
    if (p.image == 0) return;
    nvgBeginPath(vg_);
    nvgRect(vg_, x, y, w, h);
    nvgFillPaint(vg_, paint);
    nvgFill(vg_);
}
void Painter::picture(const char* name, float x, float y, float w, float h, float opacity, float brightness)
{
    const Picture& p = pictures_.get(name, now_);
    NVGpaint paint = nvgImagePattern(vg_, x, y, w, h, 0.0f, p.image, opacity);
    paint.innerColor.r = paint.innerColor.g = paint.innerColor.b = brightness;
    fillPicture(p, paint, x, y, w, h);
}
void Painter::pictureAdded(const char* name, float x, float y, float w, float h, float strength)
{
    if (strength <= 0.003f) return;
    nvgSave(vg_);
    nvgGlobalCompositeOperation(vg_, NVG_LIGHTER);
    for (; strength > 0.003f; strength -= 1.0f) picture(name, x, y, w, h, std::min(strength, 1.0f));   // more than 1: twice
    nvgRestore(vg_);
}
void Painter::pictureUpsideDown(const char* name, float x, float y, float w, float h, float opacity)
{
    nvgSave(vg_);
    nvgTranslate(vg_, x, y + h);
    nvgScale(vg_, 1.0f, -1.0f);
    picture(name, 0, 0, w, h, opacity);
    nvgRestore(vg_);
}
void Painter::sprite(const char* name, int cols, int rows, int index, float cx, float cy, float size, float angle, float opacity)
{
    const Picture& p = pictures_.get(name, now_);
    const float half = 0.5f * size;
    nvgSave(vg_);
    nvgTranslate(vg_, cx, cy);
    if (angle != 0.0f) nvgRotate(vg_, angle);
    // half a pixel of the texture inside the cell: nothing of the next one shows up
    const float in = 0.5f * size * static_cast<float>(cols) / static_cast<float>(std::max(p.w, 1));
    const float ox = -half - static_cast<float>(index % cols) * size, oy = -half - static_cast<float>(index / cols) * size;
    fillPicture(p, nvgImagePattern(vg_, ox, oy, size * static_cast<float>(cols), size * static_cast<float>(rows), 0.0f, p.image, opacity),
                -half + in, -half + in, size - 2 * in, size - 2 * in);
    nvgRestore(vg_);
}

// ---------------------------------------------------------------- lamps and symbols
void Painter::lamp(float x, float y, bool on, Lamp kind, float brightness, float size)
{
    static const uint32_t kLit[4][3] = { { 0xffd9c9, 0xff4a2a, 0xc4200c }, { 0xe2f1ff, 0x4aa8ff, 0x0c5ec4 },
                                         { 0xfff3cf, 0xffb52a, 0xc4780c }, { 0xe0ffe6, 0x4fdc74, 0x12813a } };
    static const uint32_t kUnlit[4][2] = { { 0x7a2a22, 0x2a0c08 }, { 0x24486e, 0x0a1a2c }, { 0x7a5a22, 0x2a1c08 }, { 0x22603a, 0x082614 } };
    const uint32_t* const lit = kLit[static_cast<int>(kind)];
    const float r = 5.5f * size;
    circle(x, y, r + 3.0f * size, rgb(0x8c8f95));
    circle(x, y, r + 2.0f * size, rgb(0x1b1b1d));
    const uint32_t* const dark = kUnlit[static_cast<int>(kind)];
    const auto ball = [&](Colour inner, Colour outer) {
        nvgBeginPath(vg_);
        nvgCircle(vg_, x, y, r);
        nvgFillPaint(vg_, nvgRadialGradient(vg_, x - 0.25f * r, y - 0.35f * r, 0.1f * r, 1.3f * r, inner, outer));
        nvgFill(vg_);
    };
    ball(rgb(dark[0]), rgb(dark[1]));
    if (!on || brightness <= 0.0f) return;
    light(x, y, 3.4f * r, 3.4f * r, rgb(lit[1], 0.55f * brightness));
    nvgSave(vg_);
    nvgGlobalAlpha(vg_, brightness);
    ball(rgb(lit[1]), rgb(lit[2]));
    nvgBeginPath(vg_);
    nvgCircle(vg_, x, y, r);
    nvgFillPaint(vg_, nvgRadialGradient(vg_, x - 0.15f * r, y - 0.25f * r, 0.05f * r, 0.75f * r, rgb(lit[0]), rgb(lit[0], 0.0f)));
    nvgFill(vg_);
    nvgRestore(vg_);
}

void Painter::icon(Icon i, float cx, float cy, float size, Colour c, float width)
{
    nvgSave(vg_);
    nvgTranslate(vg_, cx, cy);
    nvgScale(vg_, size / 24.0f, size / 24.0f);   // drawn on 24 x 24
    nvgTranslate(vg_, -12.0f, -12.0f);
    nvgLineCap(vg_, NVG_ROUND);
    nvgLineJoin(vg_, NVG_ROUND);
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, width);
    const auto poly = [&](std::initializer_list<float> p, bool close = false) {
        for (auto it = p.begin(); it != p.end(); it += 2) {
            if (it == p.begin()) nvgMoveTo(vg_, it[0], it[1]);
            else nvgLineTo(vg_, it[0], it[1]);
        }
        if (close) nvgClosePath(vg_);
    };
    nvgBeginPath(vg_);
    switch (i) {
    case Icon::Undo: poly({ 9, 5, 4, 10, 9, 15 }); poly({ 4, 10, 13, 10 }); nvgArc(vg_, 13, 15, 5, -0.5f * kPi, 0.5f * kPi, NVG_CW); nvgLineTo(vg_, 10, 20); break;
    case Icon::Redo: poly({ 15, 5, 20, 10, 15, 15 }); poly({ 20, 10, 11, 10 }); nvgArc(vg_, 11, 15, 5, -0.5f * kPi, 0.5f * kPi, NVG_CCW); nvgLineTo(vg_, 14, 20); break;
    case Icon::Gear: {
        nvgCircle(vg_, 12, 12, 3);
        for (int k = 0; k < 32; ++k) {   // eight teeth
            const float a = (static_cast<float>(k) + 0.5f) * kPi / 16.0f, r = k % 4 == 0 || k % 4 == 3 ? 10.0f : 7.2f;
            if (k == 0) nvgMoveTo(vg_, 12 + r * std::sin(a), 12 - r * std::cos(a));
            else nvgLineTo(vg_, 12 + r * std::sin(a), 12 - r * std::cos(a));
        }
        nvgClosePath(vg_);
        break;
    }
    case Icon::Up: poly({ 7, 14, 12, 9, 17, 14 }); break;
    case Icon::Down: poly({ 7, 10, 12, 15, 17, 10 }); break;
    case Icon::Left: poly({ 14, 6, 8, 12, 14, 18 }); break;
    case Icon::Right: poly({ 10, 6, 16, 12, 10, 18 }); break;
    case Icon::Search: nvgCircle(vg_, 10.5f, 10.5f, 5.5f); poly({ 15, 15, 20, 20 }); break;
    case Icon::Close: poly({ 6, 6, 18, 18 }); poly({ 18, 6, 6, 18 }); break;
    case Icon::Folder: poly({ 3, 19, 3, 5, 9, 5, 11, 8, 21, 8, 21, 19 }, true); break;
    case Icon::Pin: poly({ 7, 3, 17, 3 }); poly({ 9.5f, 3, 9.5f, 9, 6, 14, 18, 14, 14.5f, 9, 14.5f, 3 }); poly({ 12, 14, 12, 22 }); break;
    }
    nvgStroke(vg_);
    nvgRestore(vg_);
}

void Painter::star(float cx, float cy, float r, bool on, Colour c)
{
    nvgBeginPath(vg_);
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i) * kPi / 5.0f, q = i % 2 ? 0.46f * r : r;
        const float x = cx + q * std::sin(a), y = cy - q * std::cos(a);
        if (i == 0) nvgMoveTo(vg_, x, y);
        else nvgLineTo(vg_, x, y);
    }
    nvgClosePath(vg_);
    nvgLineJoin(vg_, NVG_ROUND);
    if (on) { nvgFillColor(vg_, c); nvgFill(vg_); }
    nvgStrokeColor(vg_, c);
    nvgStrokeWidth(vg_, 1.4f);
    nvgStroke(vg_);
}

void Painter::screen(float x, float y, float w, float h)
{
    box(x, y + 1, w, h, 4, rgb(0xffffff, 0.13f));
    box(x, y, w, h, 4, rgb(0x0a1210));
    nvgBeginPath(vg_);
    nvgRoundedRect(vg_, x, y, w, h, 4);
    nvgFillPaint(vg_, nvgBoxGradient(vg_, x, y + 2, w, h, 4, 8, rgb(0x000000, 0.0f), rgb(0x000000, 0.8f)));
    nvgFill(vg_);
    frame(x, y, w, h, 4, rgb(0x000000));
}

} // namespace bf::ui
