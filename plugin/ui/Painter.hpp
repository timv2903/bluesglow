// Bluesglow – drawing: texts, shapes, pictures, lamps, symbols
//
// The only part of the window that knows NanoVG. All sizes in units of the canvas (1200 x 792).
#pragma once

#include "Pictures.hpp"

#include "nanovg.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace bf::ui {

using Colour = NVGcolor;

inline Colour rgb(uint32_t hex, float alpha = 1.0f) noexcept
{
    Colour c;
    c.r = static_cast<float>((hex >> 16) & 255) / 255.0f;
    c.g = static_cast<float>((hex >> 8) & 255) / 255.0f;
    c.b = static_cast<float>(hex & 255) / 255.0f;
    c.a = alpha;
    return c;
}
inline Colour fade(Colour c, float alpha) noexcept { c.a *= alpha; return c; }

// the colours of everything that is not a picture
namespace theme {
inline const Colour kInk = rgb(0xdfe3ea), kSoft = rgb(0x9aa3b5), kFaint = rgb(0x8790a3), kPaper = rgb(0xf0ece0), kDark = rgb(0x17181b);
inline const Colour kGold = rgb(0xd9a85a), kGoldText = rgb(0xf1dcb4), kOnGold = rgb(0x171309), kAmber = rgb(0xffcf7a);
inline const Colour kPanel = rgb(0x121823), kField = rgb(0x090c13), kEdge = rgb(0x2c3444), kLine = rgb(0x4a5468);
inline const Colour kGood = rgb(0x8fe0a6), kWarn = rgb(0xffb45a), kBad = rgb(0xff7a62), kScreen = rgb(0x8ff0d2);
inline const Colour kMic1 = rgb(0xffcf7a), kMic2 = rgb(0x7ec3ff);
} // namespace theme

enum class Align { Left, Centre, Right };
enum class Weight { Medium, SemiBold, Bold };

struct Style {
    float size = 14.0f;
    Colour colour = theme::kInk;
    Align align = Align::Centre;
    Weight weight = Weight::SemiBold;
    float spacing = 0.04f;   // between the letters, in units of the size
    bool shadow = false;     // on pictures
};
inline Style style(float size, Colour colour, Align align = Align::Centre) { return { size, colour, align, Weight::SemiBold, 0.04f, false }; }
// longer texts: thinner and closer
inline Style prose(float size, Colour colour, Align align = Align::Left) { return { size, colour, align, Weight::Medium, 0.01f, false }; }

enum class Icon { Undo, Redo, Gear, Up, Down, Left, Right, Search, Close, Folder, Pin };

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(float px, float py) const noexcept { return px >= x && py >= y && px < x + w && py < y + h; }
};
inline Box overlap(const Box& a, const Box& b) noexcept
{
    const float x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
    const float x1 = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w, y1 = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    return { x0, y0, x1 > x0 ? x1 - x0 : 0.0f, y1 > y0 ? y1 - y0 : 0.0f };
}

class Painter {
public:
    explicit Painter(NVGcontext* vg);

    void begin(float scale, double now);
    double now() const noexcept { return now_; }
    NVGcontext* vg() const noexcept { return vg_; }

    // ---- the place where things are drawn, kept for whatever wants to know where it is on the canvas
    void push();
    void pop();
    void move(float dx, float dy);
    void zoom(float z);
    void clip(float x, float y, float w, float h);
    void opacity(float a);
    void lettering(bool on) noexcept { letters_ = on; }   // off: small pictures of devices, whose texts nobody could read
    Box onCanvas(float x, float y, float w, float h) const noexcept;
    const Box& clipBox() const noexcept { return place_.clip; }
    float zoomed() const noexcept { return place_.zoom; }

    // ---- text; y is the middle of the line. Returns the width
    float text(float x, float y, const std::string& s, const Style& st);
    float turnedText(float x, float y, float angle, const std::string& s, const Style& st);
    float width(const std::string& s, const Style& st);
    std::string fit(const std::string& s, const Style& st, float maxWidth);
    // several lines, broken between words; returns the number of lines
    int paragraph(float x, float y, float w, float lineHeight, const std::string& s, const Style& st);

    // ---- shapes
    void box(float x, float y, float w, float h, float r, Colour c);
    void gradient(float x, float y, float w, float h, float r, Colour first, Colour second, bool sideways = false);
    void frame(float x, float y, float w, float h, float r, Colour c, float width = 1.0f);
    void dashedFrame(float x, float y, float w, float h, float r, Colour c);
    void line(float x0, float y0, float x1, float y1, Colour c, float width = 1.0f);
    void polyline(const std::vector<float>& points, Colour c, float width);    // x, y, x, y ...
    // start, then two control points and the end for every piece
    void curve(const std::vector<float>& points, Colour c, float width);
    void circle(float x, float y, float r, Colour c);
    void ring(float x, float y, float r, Colour c, float width);
    // light: an ellipse that fades out, added to what is there (or drawn over it)
    void light(float x, float y, float rx, float ry, Colour c, bool add = true);
    void shadow(float x, float y, float w, float h, float r, float blur, Colour c);

    // ---- pictures
    void picture(const char* name, float x, float y, float w, float h, float opacity = 1.0f, float brightness = 1.0f);
    void pictureAdded(const char* name, float x, float y, float w, float h, float strength);   // as light
    void pictureUpsideDown(const char* name, float x, float y, float w, float h, float opacity = 1.0f);
    // one of cols x rows pictures in a sheet, around its centre, turned
    void sprite(const char* name, int cols, int rows, int index, float cx, float cy, float size, float angle, float opacity = 1.0f);
    int missingPictures() const noexcept { return pictures_.missing(); }

    // ---- lamps and symbols
    enum class Lamp { Red, Blue, Yellow, Green };
    void lamp(float x, float y, bool on, Lamp kind = Lamp::Red, float brightness = 1.0f, float size = 1.0f);
    void icon(Icon i, float cx, float cy, float size, Colour c, float width = 2.0f);
    void star(float cx, float cy, float r, bool on, Colour c);
    void screen(float x, float y, float w, float h);   // of a display

    // tests: every text that is drawn, with its place (tests/gui-check.py)
    struct Drawn { std::string text; Box box; Box clip; };
    void record(std::vector<Drawn>* list) noexcept { recorded_ = list; }

private:
    void setFont(const Style& st);
    void put(float x, float y, const std::string& s, const Style& st);
    void fillPicture(const Picture& p, const NVGpaint& paint, float x, float y, float w, float h);

    struct Place { float x = 0, y = 0, zoom = 1; Box clip; };
    NVGcontext* vg_;
    Pictures pictures_;
    double now_ = 0.0;
    int fonts_[3] = { -1, -1, -1 };
    Place place_;
    std::vector<Place> places_;
    std::vector<Drawn>* recorded_ = nullptr;
    bool letters_ = true;
};

} // namespace bf::ui
