// Bluesglow – who gets the keys while the plugin sits in the window of a DAW (see KeyboardFocus.hpp)
#include "KeyboardFocus.hpp"

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace bf {

std::uintptr_t keyboardOwner(std::uintptr_t) noexcept { return reinterpret_cast<std::uintptr_t>(GetFocus()); }

void returnKeyboard(std::uintptr_t own, std::uintptr_t to) noexcept
{
    const HWND w = reinterpret_cast<HWND>(to);
    if (to != 0 && to != own && GetFocus() == reinterpret_cast<HWND>(own) && IsWindow(w)) SetFocus(w);
}

} // namespace bf

#elif defined(__linux__) || defined(__FreeBSD__)

#include <X11/Xlib.h>

namespace bf {
namespace {

// a connection of our own, for a moment: that of the GUI library is not accessible
struct Connection {
    Display* const d = XOpenDisplay(nullptr);
    ~Connection() { if (d) XCloseDisplay(d); }
    Connection() = default;
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
};

::Window focused(Display* d) noexcept
{
    ::Window w = 0;
    int revert = 0;
    XGetInputFocus(d, &w, &revert);
    return w;
}

// Is `w` one of the windows around the plugin, or directly inside of one? A window that is gone would end
// the program of the DAW with an X error as soon as it is touched. These here are found by asking for
// them, starting at our own, so they exist. (Toolkits like GTK have the focus in a small window of their own
// next to the content)
bool around(Display* d, ::Window own, ::Window w) noexcept
{
    ::Window root = 0;
    for (::Window at = own; at != 0;) {
        ::Window parent = 0, *children = nullptr;
        unsigned int n = 0;
        if (!XQueryTree(d, at, &root, &parent, &children, &n)) return false;
        bool found = at == w;
        for (unsigned int i = 0; i < n; ++i) found = found || children[i] == w;
        if (children) XFree(children);
        if (found) return true;
        if (at == root) return false;
        at = parent;
    }
    return false;
}

} // namespace

std::uintptr_t keyboardOwner(std::uintptr_t) noexcept
{
    const Connection c;
    return c.d ? static_cast<std::uintptr_t>(focused(c.d)) : 0;
}

void returnKeyboard(std::uintptr_t own, std::uintptr_t to) noexcept
{
    if (own == 0 || to <= PointerRoot || to == own) return;
    const Connection c;
    XWindowAttributes a;
    if (c.d && focused(c.d) == own && around(c.d, own, to) && XGetWindowAttributes(c.d, to, &a) && a.map_state == IsViewable)
        XSetInputFocus(c.d, to, RevertToParent, CurrentTime);
}

} // namespace bf

#else

namespace bf {
std::uintptr_t keyboardOwner(std::uintptr_t) noexcept { return 0; }
void returnKeyboard(std::uintptr_t, std::uintptr_t) noexcept {}
} // namespace bf

#endif
