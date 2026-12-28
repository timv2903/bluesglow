// Bluesglow – minimal CLAP host that opens the plugin GUI (X11, Windows) for testing.
//
// Runs the GUI for N seconds while processing a test signal (so meters move),
// then prints every parameter that differs from its default. Combine with
// xdotool / xwd under Xvfb to click the GUI and take screenshots.
//
//   clap_gui_test plugin.clap seconds [scale] [tone|noise|soft|loud] [state file]
//
// The time starts with "READY", when the GUI has been drawn for the first time. Slow computers get
// more of it: the GUI is updated at least 8 times per second asked for. SIGTERM ends it before that,
// just as if the time were over, and so does a file with the name in BLUESGLOW_GUI_STOP (Wine).
//
// Like in a DAW, the keyboard belongs to a small window of the host next to the plugin (GTK does
// it that way). The keys that arrive there are printed as "HOST KEY ...".
//
// With a state file the plugin state is loaded from it before the GUI opens (if
// it exists) and saved to it at the end, like a project in a DAW.
#include "clap/entry.h"
#include "clap/ext/gui.h"
#include "clap/ext/params.h"
#include "clap/ext/state.h"
#include "clap/ext/timer-support.h"
#include "clap/plugin-factory.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <X11/Xlib.h>
#include <dlfcn.h>
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

struct Timer { clap_id id; uint32_t period; double next; };
static std::vector<Timer> g_timers;
static volatile std::sig_atomic_t g_ended = 0;
static void endNow(int) { g_ended = 1; }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static bool regTimer(const clap_host_t*, uint32_t ms, clap_id* id)
{
    *id = static_cast<clap_id>(g_timers.size() + 1);
    g_timers.push_back({ *id, ms < 10 ? 10 : ms, now() });
    return true;
}
static bool unregTimer(const clap_host_t*, clap_id id)
{
    for (auto& t : g_timers) if (t.id == id) t.period = 0;
    return true;
}
static void noop(const clap_host_t*) {}
static bool reqResize(const clap_host_t*, uint32_t, uint32_t) { return true; }
static bool reqTrue(const clap_host_t*) { return true; }
static void guiClosed(const clap_host_t*, bool) {}
static void rescan(const clap_host_t*, clap_param_rescan_flags) {}
static void clearP(const clap_host_t*, clap_id, clap_param_clear_flags) {}

static const clap_host_timer_support_t kTimer { regTimer, unregTimer };
static const clap_host_gui_t kGui { noop, reqResize, reqTrue, reqTrue, guiClosed };
static const clap_host_params_t kParams { rescan, clearP, noop };

static const void* hostExt(const clap_host_t*, const char* id)
{
    if (!std::strcmp(id, CLAP_EXT_TIMER_SUPPORT)) return &kTimer;
    if (!std::strcmp(id, CLAP_EXT_GUI)) return &kGui;
    if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &kParams;
    return nullptr;
}

static uint32_t evSize(const clap_input_events_t*) { return 0; }
static const clap_event_header_t* evGet(const clap_input_events_t*, uint32_t) { return nullptr; }
static bool evPush(const clap_output_events_t*, const clap_event_header_t*) { return true; }

static int64_t streamWrite(const clap_ostream_t* s, const void* d, uint64_t n) { return static_cast<int64_t>(std::fwrite(d, 1, n, static_cast<std::FILE*>(s->ctx))); }
static int64_t streamRead(const clap_istream_t* s, void* d, uint64_t n) { return static_cast<int64_t>(std::fread(d, 1, n, static_cast<std::FILE*>(s->ctx))); }

static void hostKey(const char* name) { std::printf("HOST KEY %s\n", name ? name : "?"); std::fflush(stdout); }

// ---------------------------------------------------------------- the two systems
#ifdef _WIN32
static const char* const kWindowApi = CLAP_WINDOW_API_WIN32;

static LRESULT CALLBACK onMessage(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_KEYDOWN) {
        const char name[2] = { static_cast<char>(std::tolower(static_cast<int>(w & 0xFF))), 0 };
        hostKey(name);
    }
    return DefWindowProcA(h, m, w, l);
}

struct HostWindow {
    HWND win = nullptr, keys = nullptr;

    bool open() { return true; }
    static const clap_plugin_entry_t* load(const char* file)
    {
        std::string path = file;
        std::replace(path.begin(), path.end(), '/', '\\');
        const HMODULE lib = LoadLibraryA(path.c_str());
        if (!lib) { std::fprintf(stderr, "LoadLibrary: %lu\n", GetLastError()); return nullptr; }
        return reinterpret_cast<const clap_plugin_entry_t*>(reinterpret_cast<void*>(GetProcAddress(lib, "clap_entry")));
    }
    void show(uint32_t w, uint32_t h, clap_window_t& to)
    {
        WNDCLASSA c {};
        c.lpfnWndProc = onMessage;
        c.hInstance = GetModuleHandleA(nullptr);
        c.lpszClassName = "bluesglow-gui-test";
        c.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassA(&c);
        win = CreateWindowExA(0, c.lpszClassName, "Bluesglow GUI test", WS_POPUP | WS_CLIPCHILDREN | WS_VISIBLE, 0, 0, static_cast<int>(w), static_cast<int>(h), nullptr, nullptr, c.hInstance, nullptr);
        keys = CreateWindowExA(0, c.lpszClassName, "", WS_CHILD | WS_VISIBLE, -10, -10, 1, 1, win, nullptr, c.hInstance, nullptr);
        SetForegroundWindow(win);
        SetFocus(keys);
        to.api = kWindowApi;
        to.win32 = win;
    }
    void events()
    {
        // without a graphics card a picture takes longer than the timer of the GUI waits: while something moves in it,
        // the next message is always there already. The sound has to go on all the same, as in a DAW
        const double until = now() + 0.02;
        MSG m;
        while (now() < until && PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
    }
    void close() { DestroyWindow(win); }
};
#else
static const char* const kWindowApi = CLAP_WINDOW_API_X11;

struct HostWindow {
    Display* dpy = nullptr;
    Window win = 0;

    bool open()
    {
        dpy = XOpenDisplay(nullptr);
        if (!dpy) std::fprintf(stderr, "no X display\n");
        return dpy != nullptr;
    }
    static const clap_plugin_entry_t* load(const char* file)
    {
        void* const lib = dlopen(file, RTLD_NOW | RTLD_LOCAL);
        if (!lib) { std::fprintf(stderr, "dlopen: %s\n", dlerror()); return nullptr; }
        return static_cast<const clap_plugin_entry_t*>(dlsym(lib, "clap_entry"));
    }
    void show(uint32_t w, uint32_t h, clap_window_t& to)
    {
        win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, w, h, 0, 0, 0);
        XStoreName(dpy, win, "Bluesglow GUI test");
        const Window keys = XCreateSimpleWindow(dpy, win, -10, -10, 1, 1, 0, 0, 0);
        XSelectInput(dpy, keys, KeyPressMask);
        XMapWindow(dpy, keys);
        XMapWindow(dpy, win);
        XSync(dpy, False);
        XSetInputFocus(dpy, keys, RevertToParent, CurrentTime);
        XFlush(dpy);
        to.api = kWindowApi;
        to.x11 = win;
    }
    void events()
    {
        while (XPending(dpy)) {
            XEvent e;
            XNextEvent(dpy, &e);
            if (e.type == KeyPress) hostKey(XKeysymToString(XLookupKeysym(&e.xkey, 0)));
        }
    }
    void close() { XDestroyWindow(dpy, win); XCloseDisplay(dpy); }
};
#endif

int main(int argc, char** argv)
{
    if (argc < 3) { std::fprintf(stderr, "usage: %s plugin.clap seconds [scale] [tone|noise|soft|loud] [state file]\n", argv[0]); return 2; }
    const double seconds = std::atof(argv[2]);
    const double scale = argc > 3 ? std::atof(argv[3]) : 1.0;
    const bool noise = argc > 4 && std::strcmp(argv[4], "noise") == 0;   // muted strings: hum and hiss only
    // peaks of the plucked notes: -15 dBFS, much too quiet, or beyond full scale
    const double level = argc > 4 && std::strcmp(argv[4], "soft") == 0 ? 0.02 : argc > 4 && std::strcmp(argv[4], "loud") == 0 ? 1.5 : 0.18;

    std::signal(SIGTERM, endNow);
    HostWindow window;
    if (!window.open()) return 1;
    const clap_plugin_entry_t* const entry = HostWindow::load(argv[1]);
    if (!entry) return 1;
    entry->init(argv[1]);
    auto* factory = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    const clap_plugin_descriptor_t* desc = factory->get_plugin_descriptor(factory, 0);

    clap_host_t host {};
    host.clap_version = CLAP_VERSION;
    host.name = "bluesglow-gui-test"; host.vendor = "test"; host.url = ""; host.version = "1";
    host.get_extension = hostExt;
    host.request_restart = noop; host.request_process = noop; host.request_callback = noop;

    const clap_plugin_t* plug = factory->create_plugin(factory, &host, desc->id);
    if (!plug || !plug->init(plug)) { std::fprintf(stderr, "init failed\n"); return 1; }
    auto* gui = (const clap_plugin_gui_t*)plug->get_extension(plug, CLAP_EXT_GUI);
    auto* timer = (const clap_plugin_timer_support_t*)plug->get_extension(plug, CLAP_EXT_TIMER_SUPPORT);
    auto* params = (const clap_plugin_params_t*)plug->get_extension(plug, CLAP_EXT_PARAMS);
    if (!gui || !gui->is_api_supported(plug, kWindowApi, false)) { std::fprintf(stderr, "no gui for %s\n", kWindowApi); return 1; }

    const char* const stateFile = argc > 5 ? argv[5] : nullptr;
    auto* state = (const clap_plugin_state_t*)plug->get_extension(plug, CLAP_EXT_STATE);
    if (std::FILE* f = stateFile ? std::fopen(stateFile, "rb") : nullptr) {
        clap_istream_t is { f, streamRead };
        std::printf("state loaded: %s\n", state && state->load(plug, &is) ? "yes" : "FAILED");
        std::fclose(f);
    }

    const double fs = 48000.0;
    const uint32_t block = 256;
    plug->activate(plug, fs, 1, block);
    plug->start_processing(plug);

    if (!gui->create(plug, kWindowApi, false)) { std::fprintf(stderr, "gui create failed\n"); return 1; }
    gui->set_scale(plug, scale);
    uint32_t w = 0, h = 0;
    gui->get_size(plug, &w, &h);
    clap_window_t cw {};
    window.show(w, h, cw);
    if (!gui->set_parent(plug, &cw) || !gui->show(plug)) { std::fprintf(stderr, "set_parent/show failed\n"); return 1; }
    std::vector<float> in(block), outL(block), outR(block);
    clap_input_events_t inEv { nullptr, evSize, evGet };
    clap_output_events_t outEv { nullptr, evPush };
    double phase = 0.0;
    const double opened = now();
    double start = opened, audioStart = opened;
    uint64_t pos = 0;
    int updates = 0;
    const int first = 10;   // updates until the GUI is certainly on the screen
    const auto ready = [&] {
        start = now();
        std::printf("READY %u %u\n", w, h);
        std::fflush(stdout);
    };
    const char* const stopFile = std::getenv("BLUESGLOW_GUI_STOP");
    while (!g_ended && now() - opened < 600.0 && (updates < first || now() - start < seconds || updates < first + 8.0 * seconds)) {
        window.events();
        if (std::FILE* f = stopFile ? std::fopen(stopFile, "rb") : nullptr) { std::fclose(f); g_ended = 1; }
        const double t = now();
        for (auto& tm : g_timers)
            if (tm.period && t >= tm.next) {
                tm.next = t + tm.period * 0.001;
                timer->on_timer(plug, tm.id);
                if (++updates == first) ready();
            }
#ifdef _WIN32
        // here the GUI has a timer of its own, which nobody can count
        if (updates >= first) ++updates;
        else if (t - opened > 2.0) { updates = first; ready(); }
#endif
        // the sound goes on while the window is drawn, as in a host, where it has a thread of its own
        for (int k = 0; k < 24 && static_cast<double>(pos) < (now() - audioStart) * fs; ++k) {
            // test signal: plucked-like 196 Hz bursts
            for (uint32_t i = 0; i < block; ++i) {
                const double env = std::exp(-std::fmod((pos + i) / fs, 1.0) * 3.0);
                in[i] = static_cast<float>(std::clamp(level * env * std::sin(phase), -1.0, 1.0));
                if (noise) in[i] = static_cast<float>(5e-4 * std::sin(phase * 50.0 / 196.0) + 4e-4 * (std::rand() / (0.5 * RAND_MAX) - 1.0));
                phase += 2.0 * 3.141592653589793 * 196.0 / fs;
            }
            float* ip[1] = { in.data() };
            float* op[2] = { outL.data(), outR.data() };
            clap_audio_buffer_t ib {}, ob {};
            ib.data32 = ip; ib.channel_count = 1;
            ob.data32 = op; ob.channel_count = 2;
            clap_process_t p {};
            p.steady_time = static_cast<int64_t>(pos); p.frames_count = block;
            p.audio_inputs = &ib; p.audio_inputs_count = 1;
            p.audio_outputs = &ob; p.audio_outputs_count = 1;
            p.in_events = &inEv; p.out_events = &outEv;
            plug->process(plug, &p);
            pos += block;
        }
        // a machine that is too slow does not run after what it has missed
        audioStart = std::fmax(audioStart, now() - static_cast<double>(pos) / fs - 0.1);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    // report all parameters that differ from their defaults
    const uint32_t np = params->count(plug);
    for (uint32_t i = 0; i < np; ++i) {
        clap_param_info_t info; params->get_info(plug, i, &info);
        if (info.flags & CLAP_PARAM_IS_READONLY) continue;
        double v; params->get_value(plug, info.id, &v);
        if (std::fabs(v - info.default_value) > 1e-4)
            std::printf("CHANGED %s = %.3f\n", info.name, v);
    }
    if (std::FILE* f = stateFile ? std::fopen(stateFile, "wb") : nullptr) {
        clap_ostream_t os { f, streamWrite };
        std::printf("state saved: %s\n", state && state->save(plug, &os) ? "yes" : "FAILED");
        std::fclose(f);
    }
    std::fflush(stdout);

    gui->hide(plug);
    gui->destroy(plug);
    plug->stop_processing(plug);
    plug->deactivate(plug);
    plug->destroy(plug);
    entry->deinit();
    window.close();
    return 0;
}
