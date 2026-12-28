// Bluesglow – who gets the keys while the plugin sits in the window of a DAW
#pragma once

#include <cstdint>

namespace bf {

// The window that gets the keys now, 0 if unknown. `own` is the window of the plugin
std::uintptr_t keyboardOwner(std::uintptr_t own) noexcept;

// Gives the keyboard back to the window that had it before, so that the shortcuts of the DAW (space for
// play) work again. Only if the plugin still has it: nothing is taken from a window chosen since then
void returnKeyboard(std::uintptr_t own, std::uintptr_t to) noexcept;

} // namespace bf
