// Bluesglow – pictures and fonts that are part of the plugin (plugin/ui/graphics, plugin/ui/fonts)
//
// CMake writes the table: every file in the two folders is in it, under its file name.
#pragma once

#include <cstddef>
#include <string_view>

namespace bf::ui {

struct Asset {
    const char* name;
    const unsigned char* data;
    const unsigned char* end;
    size_t size() const noexcept { return static_cast<size_t>(end - data); }
};

const Asset* findAsset(std::string_view name) noexcept;   // nullptr if there is none

} // namespace bf::ui
