// Bluesglow – the pictures as textures
//
// A picture is read when it is drawn for the first time. "name.jpg" has the colours, "name.a.png" the opacity,
// if parts of it are transparent. Large ones that have not been on the screen for a while are given back.
#pragma once

#include <string>
#include <unordered_map>

struct NVGcontext;

namespace bf::ui {

struct Picture {
    int image = 0;   // of NanoVG, 0: does not exist
    int w = 0, h = 0;
    double used = 0.0;
};

class Pictures {
public:
    explicit Pictures(NVGcontext* vg) noexcept : vg_(vg) {}
    // all calls: only while the window draws
    const Picture& get(const char* name, double now);
    void tidy(double now);
    // number of files that could not be read, for the tests
    int missing() const noexcept { return missing_; }

private:
    Picture load(const std::string& name);

    NVGcontext* vg_;
    std::unordered_map<std::string, Picture> pictures_;
    double tidied_ = 0.0;
    int missing_ = 0;
};

} // namespace bf::ui
