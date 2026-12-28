// Bluesglow – knobs, levers, footswitches, switches, buttons: each draws itself and can be clicked at once
#pragma once

#include "Ui.hpp"

#include <initializer_list>

namespace bf::ui {

struct Knob {
    KnobLook look = KnobLook::Studio;
    float size = 1.0f;
    Colour ink = theme::kPaper;
    const char* label = nullptr;    // nullptr: the short name of the parameter, "": none
    float labelY = 0.0f;            // below the middle, 0: as it fits
    float labelSize = 14.5f;
    float scaleRadius = 0.0f;       // 0: as it fits the knob
    bool ticks = true, numbers = true;
    bool middle = true;             // the number at half of the way, too
    bool value = false;             // written below the label
    Colour valueInk = theme::kGoldText;
};
void knob(Ui& ui, int param, float x, float y, const Knob& k = {});

struct Lever {
    float size = 0.62f;
    Colour ink = theme::kPaper;
    const char* label = "";         // below
    float labelY = 60.0f;
    const char* up = "";            // next to its two ends
    const char* down = "";
};
void lever(Ui& ui, int param, float x, float y, const Lever& l = {});

void footswitch(Ui& ui, int param, float x, float y, float size);
void fader(Ui& ui, int param, float x, float y, float length);            // y: its middle position
void lampFor(Ui& ui, int param, float x, float y, Painter::Lamp kind = Painter::Lamp::Red, float brightness = 1.0f);
void onOff(Ui& ui, int param, float x, float y);                          // 44 x 22
void onOff(Ui& ui, const std::string& name, float x, float y, bool on, const std::function<void()>& click);

// choices next to each other
struct Choice { const char* text; int value; };
void choices(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::vector<Choice>& all, int now,
             const std::function<void(int)>& choose, float textSize = 13.0f);
void choices(Ui& ui, int param, float x, float y, float w, float h, const std::vector<Choice>& all, float textSize = 13.0f);
// one choice, with arrows to the next ones
void stepper(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::string& text, const std::function<void(int)>& step);

struct Button {
    float textSize = 14.0f;
    bool lit = false, disabled = false, plain = false, gold = false;   // plain: without a box; gold: edge and letters
    float round = 6.0f;
    int icon = -1;                   // instead of the text
    Colour ink = theme::kInk;
};
void button(Ui& ui, const std::string& name, float x, float y, float w, float h, const std::string& text, const std::function<void()>& click, const Button& b = {});

void panel(Ui& ui, float x, float y, float w, float h, Colour c = theme::kPanel);
void display(Ui& ui, float x, float y, float w, float h, const std::string& text, float size = 17.0f, Colour c = theme::kScreen);
void numberedDot(Ui& ui, float x, float y, float r, const char* text, Colour c);
void groupTitle(Ui& ui, float x, float y, const char* text, Colour c = theme::kGoldText);   // from the left
void scrollBar(Ui& ui, float x, float y, float h, float shown, float all, float at);
// a list that is longer than its box: the wheel moves `at`
void scrollArea(Ui& ui, const std::string& name, float x, float y, float w, float h, float all, float step, float& at);

// one power or rectifier tube, 110 x 230 times size, with its light
void tube(Ui& ui, const char* picture, float x, float y, float size, float current);   // current: blue light 0 .. 1, below 0: none

} // namespace bf::ui
