// Bluesglow – the window: pages, drawers, dialogs, and what the mouse can reach
//
// Every time the window is drawn, each control draws itself and says where it can be clicked (a Zone). The
// mouse then works with the zones of the last picture, so what one sees and what one can click are the same
// thing. The values live in the Session, the look in the tables of Devices.hpp.
#pragma once

#include "Devices.hpp"
#include "Painter.hpp"
#include "Session.hpp"
#include "circuit/AmpProbe.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace bf::ui {

constexpr float kWidth = 1200.0f, kHeight = 792.0f;
constexpr float kPedalH = 250.0f, kShelfH = 45.0f;     // height of a pedal on the board and on the shelf
constexpr float kShelfY = 552.0f, kShelfBarH = 83.0f;  // the shelf on its page: a little higher than the bottom bar
constexpr float kChainY = 60.0f, kPageY = 157.0f, kPageH = 570.0f, kBottomY = 727.0f, kBottomH = 65.0f;

enum class Page { Guitar, Pedals, Amp, Cabinet, Studio, Inside };   // Inside: the circuit of the amp
enum class Drawer { None, Springs, Tubes, DualAmp };
enum class Dialog { None, Amps, Cabinets, Presets, Save, Settings, Tuner };
enum class Typing { None, PresetName, Search };

// what the window needs from the plugin format
class UiHost {
public:
    virtual ~UiHost() = default;
    virtual void askForIr(const std::string& folder) = 0;
    virtual void takeKeyboard() = 0;
    virtual void giveKeyboardBack() = 0;
    virtual void resizeTo(int percent) = 0;
    virtual int size() const = 0;   // percent
    virtual double now() const = 0;   // s
    // the running amp A (0) or B (1), and the waveform of one of its parts (ckt::AmpPart). The number of the picture:
    // a new one, a new number; 0: none yet, below 0: it cannot be reached from here
    virtual int lookInside(int amp, int part, ckt::AmpReading& r) = 0;
};

struct Zone {
    std::string name;                                  // the same in every picture
    Box box;                                           // on the canvas, only the part one can see
    bool round = false;
    float zoom = 1.0f;                                 // of what is drawn there
    int param = -1;                                    // turned by dragging and with the wheel
    float range = 220.0f;                              // way of the mouse from one end to the other
    bool wall = false;                                 // nothing below it can be reached
    std::function<void()> click, doubleClick;
    std::function<void(float, float)> press, drag;     // way of the mouse since the press, in units of the drawing
    std::function<void()> release;
    std::function<void(float)> wheel;                  // up: positive
    std::function<void(int)> steps;                    // or: one after the other in a list, down: the next one
    std::string tip;                                   // shown while the mouse is there
};

class Ui {
public:
    Ui(NVGcontext* vg, Session& session, UiHost& host);

    Painter g;
    Session& s;
    UiHost& host;

    // ---------------------------------------------------------------- drawing
    void draw(float scale);
    // a place for the mouse; valid until the next one is added
    Zone& zone(const std::string& name, float x, float y, float w, float h);
    // something that covers what is below it
    void wall(const std::string& name, float x, float y, float w, float h);
    bool hot(const std::string& name) const noexcept { return hot_ == name; }
    bool over(float x, float y, float w, float h) const noexcept;   // the mouse is there, on whatever control
    bool pressed(const std::string& name) const noexcept { return holding_ && grabbed_.name == name; }
    void idle() { if (page == Page::Inside && dialog == Dialog::None) lookInside(); }   // several times a second
    // things that are only a picture (galleries)
    bool passive = false;
    bool thumb = false;                                // small, but with the settings one has (signal chain)
    void repaint() { wanted_ = true; }
    bool shows(int param) const noexcept;              // false: a change of this value cannot be seen now
    bool wantsRepaint() { const bool w = wanted_; wanted_ = false; return w; }

    // ---------------------------------------------------------------- mouse and keyboard, on the canvas
    void mouse(bool press, float x, float y, bool shift, std::uint32_t at);   // at: when it was clicked, in ms
    void motion(float x, float y, bool shift);
    void wheel(float dy, float x, float y, bool shift);
    enum class Key { Enter, Escape, Backspace, Up, Down, Other };
    bool key(Key k);                                   // true: used
    bool character(uint32_t code, const char* utf8);

    // ---------------------------------------------------------------- where one is
    Page page = Page::Amp;
    Drawer drawer = Drawer::None;
    Dialog dialog = Dialog::None;
    void go(Page p);
    void open(Dialog d);
    void close();
    void chooseAmp(int model) { s.setAmp(model, cabinetWith(model), false); }
    int cabinetWith(int model) const;                  // the one that comes with this amp, below 0: it stays
    // with the mouse wheel, as one step for undo
    void turnToAmp(int d);
    void turnToCabinet(int d);                         // those one can hear: without Off, and without User IR as long as none is loaded
    float glow() const noexcept;                       // strength of the tubes, 0: off
    float tubeLight() const;                           // how much current flows, 0 .. 1

    // ---------------------------------------------------------------- the pedalboard, on its page and in the signal chain
    // A pedal is taken and carried to another place. The others make room at once, the sound follows when it is let go.
    // On its page a pedal can also go to the shelf below the board and come back from there
    using PedalPlaces = std::array<Box, kNumPedals> (*)(const PedalOrder&);   // of those on the board
    struct Carried {
        int pedal = -1;                                // Pedal, -1: none
        bool lifted = false;                           // moved far enough: this is no click any more
        PedalPlaces places = nullptr;                  // where it is carried around
        bool shelf = false;                            // the shelf is within reach
        Box rest;                                      // where it was taken, as the places
        float gripX = 0, gripY = 0;                    // the point where it was taken, 0 .. 1
        float dx = 0, dy = 0;                          // the way of the mouse
        int to = 0;                                    // its new place, below 0: on the shelf
        float height = 0;                              // as it is drawn: small on the shelf
    } carried;
    bool carries(int pedal, PedalPlaces where) const noexcept { return carried.lifted && carried.pedal == pedal && carried.places == where; }
    PedalOrder board() const noexcept;                 // the order one sees
    Box carriedBox(float height) const;                // where the mouse has it
    // picture: where it stands within the zone; below: how far this origin lies below the one of the places; click: when it is not carried
    Zone& pedalZone(const std::string& name, const Box& b, int pedal, PedalPlaces places, const Box& picture, bool shelf, const std::function<void()>& click, float below = 0);
    float shelfEnd = 0, barEnd = 0;                    // the room beside the shelf
    // things on their way to a new place
    struct Glide { float x = 0, y = 0; unsigned picture = 0; double at = 0; bool moving = false; };
    void glide(Glide& g, float x, float y);
    Glide onBoard[kNumPedals], inChain[kNumPedals];

    // the page "Inside the Amp"
    struct Inside {
        int amp = 0, part = ckt::kPartPower;           // what one looks at
        bool live = false, linked = true;              // values are coming; the amp can be reached
        bool missed = false;                           // nothing has come for a second
        ckt::AmpReading fresh, now;                    // the last picture, and following it smoothly: what moves
        ckt::AmpReading gathered, shown;               // the pictures since the last numbers, and the numbers
        int number = 0, shownAmp = 0, pictures = 0;
        double at = 0.0, numbersAt = 0.0;              // when they came
        int drawn = 0, drawnNumber = 0;                // so many of them were drawn (for the tests)
    } inside;
    void noteWire(float x0, float y0, float x1, float y1) { const Box p = g.onCanvas(x0, y0, x1 - x0, y1 - y0); wires_.push_back(p); }
    void lookInside();

    // what the pages remember
    std::string ampTag;                                // filter of the gallery, empty: all
    bool pointAtInterface = false;                     // the way there was asked for
    bool grille = false;                               // cabinet with its cloth
    float scroll[2] = { 0, 0 };                        // galleries, presets
    float scrollStart = 0.0f;                          // where the handle of a scroll bar was taken
    float dragFrom[2] = { 0, 0 };                      // values when something was taken that moves two of them
    bool showCurrent = false;                          // scroll the list of presets to the one that is playing
    int deleteArmed = -1;                              // preset whose deletion waits for a second click
    double deleteUntil = 0.0;
    void deletePreset(int index);
    void clearSearch();

    // ---------------------------------------------------------------- text fields
    Typing typing = Typing::None;
    std::string presetName;
    bool selectAll = false;
    void startTyping(Typing what, bool select);
    void endTyping();
    void commitSave();

    // tests: names and places of all zones and texts of the last picture, and the values
    void writeLog(const char* file);

private:
    void drawToast();
    void drawTip();
    std::string& field() { return typing == Typing::PresetName ? presetName : searchText_; }
    void fieldChanged();
    int find(float x, float y) const;
    void carry(float dx, float dy);
    static std::pair<float, float> way(const Zone& z, float dx, float dy) { return { dx / z.zoom, dy / z.zoom }; }

    std::vector<Zone> zones_;
    std::vector<Box> wires_;                          // for the tests: the lines on the page "Inside the Amp", w and h: to the other end
    std::string hot_;
    float mouseX_ = -1, mouseY_ = -1;
    bool holding_ = false, fine_ = false;
    Zone grabbed_;
    float pressX_ = 0, pressY_ = 0, position_ = 0;     // where the press was, and of the control then
    std::string lastClick_;
    std::uint32_t lastClickAt_ = 0;
    std::uint32_t presses_ = 0, pressedAt_ = 0, pressedAfter_ = 0;   // for the tests: how many, and the ms between the last two
    std::string tip_;                                  // the one that is shown
    std::string turnedZone_;                           // the wheel: parts of a notch so far
    double turnedAt_ = 0.0;
    float turned_ = 0.0f;
    std::string searchText_;
    bool wanted_ = true;
    unsigned picture_ = 1;                             // number of the one that is drawn
    std::vector<Painter::Drawn> texts_;
    std::string logged_;
};

// ---------------------------------------------------------------- the parts of the window
void drawHeader(Ui&);
void drawChain(Ui&);
void drawGuitarPage(Ui&);
void drawPedalPage(Ui&);
void drawShelf(Ui&);                                  // the pedals that are not on the board, in the bottom bar
void drawCarriedPedal(Ui&);                           // above everything else on the page
void drawAmpPage(Ui&);
void drawCabinetPage(Ui&);
void drawStudioPage(Ui&);
void drawInsidePage(Ui&);
void drawInterfaceCard(Ui&);                          // first start: it asks for the audio interface
void drawBottomBar(Ui&);
void drawDrawer(Ui&);
void drawDialog(Ui&);

// the front of an amp, 1200 x 570. live: with controls and light, else as a picture of it
void drawAmpFront(Ui&, int model, bool live);
// the same, small, from the upper left corner of a box
void drawAmpThumb(Ui&, int model, float x, float y, float w, float h);
// a pedal, small, with its settings but without letters
void drawPedalThumb(Ui&, int pedal, float x, float y, float h);

} // namespace bf::ui
