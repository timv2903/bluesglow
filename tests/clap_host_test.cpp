// Bluesglow – minimal CLAP host for testing the built .clap binary.
//
// Loads the plugin, lists parameters and presets, sets parameters through
// CLAP events, renders a mono WAV (16-bit PCM) and writes a stereo float WAV.
//
//   clap_host_test plugin.clap in.wav out.wav [param_id=value ...]
#include "clap/entry.h"
#include "clap/plugin-factory.h"
#include "clap/ext/params.h"
#include "clap/ext/latency.h"

#ifdef _WIN32
#include <windows.h>
static void* openLib(const char* path)
{
    wchar_t w[2048];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 2048)) return nullptr;
    return (void*)LoadLibraryW(w);
}
static void* libSym(void* lib, const char* name) { return (void*)GetProcAddress((HMODULE)lib, name); }
static void closeLib(void* lib) { FreeLibrary((HMODULE)lib); }
static const char* libError() { return "LoadLibrary failed"; }
#else
#include <dlfcn.h>
static void* openLib(const char* path) { return dlopen(path, RTLD_NOW | RTLD_LOCAL); }
static void* libSym(void* lib, const char* name) { return dlsym(lib, name); }
static void closeLib(void* lib) { dlclose(lib); }
static const char* libError() { return dlerror(); }
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static const void* hostGetExtension(const clap_host_t*, const char*) { return nullptr; }
static void hostNoop(const clap_host_t*) {}

static bool readWav16(const char* path, std::vector<float>& d, uint32_t& fs)
{
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    uint8_t h[44];
    if (std::fread(h, 1, 44, f) != 44) { std::fclose(f); return false; }
    std::memcpy(&fs, h + 24, 4);
    uint32_t sz; std::memcpy(&sz, h + 40, 4);
    std::vector<int16_t> s(sz / 2);
    const size_t got = std::fread(s.data(), 2, s.size(), f);
    std::fclose(f);
    d.resize(got);
    for (size_t i = 0; i < got; ++i) d[i] = s[i] / 32768.0f;
    return true;
}

static void writeWavStereo(const char* path, const std::vector<float>& l, const std::vector<float>& r, uint32_t fs)
{
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    const uint32_t n = static_cast<uint32_t>(l.size()), dataSz = n * 8, riff = 36 + dataSz, fmtSz = 16, br = fs * 8;
    const uint16_t fmt = 3, ch = 2, align = 8, bits = 32;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmtSz, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f); std::fwrite(&fs, 4, 1, f);
    std::fwrite(&br, 4, 1, f); std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f);
    std::fwrite("data", 1, 4, f); std::fwrite(&dataSz, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i) { std::fwrite(&l[i], 4, 1, f); std::fwrite(&r[i], 4, 1, f); }
    std::fclose(f);
}

// input event list with parameter changes at sample 0 of the first block
struct EventList {
    std::vector<clap_event_param_value_t> ev;
    static uint32_t size(const clap_input_events_t* l) { return static_cast<uint32_t>(((EventList*)l->ctx)->ev.size()); }
    static const clap_event_header_t* get(const clap_input_events_t* l, uint32_t i) { return &((EventList*)l->ctx)->ev[i].header; }
};
static bool tryPush(const clap_output_events_t*, const clap_event_header_t*) { return true; }

int main(int argc, char** argv)
{
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s plugin.clap in.wav out.wav [param_id=value ...]\n", argv[0]);
        return 2;
    }
    void* lib = openLib(argv[1]);
    if (!lib) { std::fprintf(stderr, "cannot load plugin: %s\n", libError()); return 1; }
    auto* entry = (const clap_plugin_entry_t*)libSym(lib, "clap_entry");
    if (!entry || !entry->init(argv[1])) { std::fprintf(stderr, "no clap_entry\n"); return 1; }
    auto* factory = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    const clap_plugin_descriptor_t* desc = factory->get_plugin_descriptor(factory, 0);
    std::printf("plugin: %s (%s) v%s by %s\n", desc->name, desc->id, desc->version, desc->vendor);

    clap_host_t host {};
    host.clap_version = CLAP_VERSION;
    host.name = "bluesglow-test-host"; host.vendor = "test"; host.url = ""; host.version = "1";
    host.get_extension = hostGetExtension;
    host.request_restart = hostNoop; host.request_process = hostNoop; host.request_callback = hostNoop;

    const clap_plugin_t* plug = factory->create_plugin(factory, &host, desc->id);
    if (!plug || !plug->init(plug)) { std::fprintf(stderr, "create/init failed\n"); return 1; }

    auto* params = (const clap_plugin_params_t*)plug->get_extension(plug, CLAP_EXT_PARAMS);
    const uint32_t np = params ? params->count(plug) : 0;
    std::printf("%u parameters:\n", np);
    for (uint32_t i = 0; i < np; ++i) {
        clap_param_info_t info; params->get_info(plug, i, &info);
        double v; params->get_value(plug, info.id, &v);
        char txt[64] = ""; params->value_to_text(plug, info.id, v, txt, sizeof(txt));
        std::printf("  [%2u] %-20s %7.2f .. %7.2f  = %s\n", info.id, info.name, info.min_value, info.max_value, txt);
    }
    auto* lat = (const clap_plugin_latency_t*)plug->get_extension(plug, CLAP_EXT_LATENCY);
    std::printf("reported latency: %u samples\n", lat ? lat->get(plug) : 0);

    std::vector<float> in; uint32_t fs = 48000;
    if (!readWav16(argv[2], in, fs)) { std::fprintf(stderr, "cannot read %s\n", argv[2]); return 1; }

    EventList events;
    for (int a = 4; a < argc; ++a) {
        clap_event_param_value_t e {};
        e.header.size = sizeof(e); e.header.time = 0; e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.header.type = CLAP_EVENT_PARAM_VALUE; e.header.flags = 0;
        e.param_id = static_cast<clap_id>(std::atoi(argv[a]));
        e.cookie = nullptr; e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
        e.value = std::atof(std::strchr(argv[a], '=') + 1);
        events.ev.push_back(e);
    }

    const uint32_t block = 128;
    if (!plug->activate(plug, fs, 1, block) || !plug->start_processing(plug)) { std::fprintf(stderr, "activate failed\n"); return 1; }

    std::vector<float> outL(in.size()), outR(in.size());
    clap_input_events_t inEv { &events, EventList::size, EventList::get };
    EventList empty;
    clap_input_events_t noEv { &empty, EventList::size, EventList::get };
    clap_output_events_t outEv { nullptr, tryPush };

    bool finite = true;
    for (size_t pos = 0; pos < in.size(); pos += block) {
        const uint32_t n = static_cast<uint32_t>(std::min<size_t>(block, in.size() - pos));
        float* inPtr[1] = { in.data() + pos };
        float* outPtr[2] = { outL.data() + pos, outR.data() + pos };
        clap_audio_buffer_t ib {}, ob {};
        ib.data32 = inPtr; ib.channel_count = 1;
        ob.data32 = outPtr; ob.channel_count = 2;
        clap_process_t p {};
        p.steady_time = static_cast<int64_t>(pos); p.frames_count = n;
        p.audio_inputs = &ib; p.audio_inputs_count = 1;
        p.audio_outputs = &ob; p.audio_outputs_count = 1;
        p.in_events = pos == 0 ? &inEv : &noEv; p.out_events = &outEv;
        if (plug->process(plug, &p) == CLAP_PROCESS_ERROR) { std::fprintf(stderr, "process error\n"); return 1; }
        for (uint32_t i = 0; i < n; ++i) finite &= std::isfinite(outL[pos + i]) && std::isfinite(outR[pos + i]);
    }

    double peak = 0, rms = 0;
    for (float v : outL) { peak = std::max(peak, (double)std::fabs(v)); rms += v * v; }
    rms = std::sqrt(rms / outL.size());
    std::printf("rendered %zu frames @ %u Hz: %s, peak %.1f dBFS, rms %.1f dBFS\n", in.size(), fs,
                finite ? "finite" : "NaN/Inf!", 20 * std::log10(peak + 1e-12), 20 * std::log10(rms + 1e-12));
    writeWavStereo(argv[3], outL, outR, fs);

    plug->stop_processing(plug);
    plug->deactivate(plug);
    plug->destroy(plug);
    entry->deinit();
    closeLib(lib);
    return finite ? 0 : 1;
}
