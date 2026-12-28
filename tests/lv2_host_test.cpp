// Bluesglow – minimal LV2 host (lilv) for testing the built .lv2 bundle.
// Provides urid:map, options (sample rate / block length), a worker and Atom
// event buffers like a real DAW. With ir=<file.wav> the "ir_file" state is
// restored through the LV2 state interface (like loading a saved project),
// and the plugin must report the IR as loaded.
//
//   LV2_PATH=build/bin lv2_host_test in.wav [ir=/path/ir.wav] [symbol=value ...]
//   LV2_PATH=build/bin lv2_host_test --presets      the presets a host finds: complete, and without the player's setup
#include "Presets.hpp"

#include <lilv/lilv.h>
#include <lv2/atom/atom.h>
#include <lv2/buf-size/buf-size.h>
#include <lv2/options/options.h>
#include <lv2/parameters/parameters.h>
#include <lv2/state/state.h>
#include <lv2/urid/urid.h>
#include <lv2/worker/worker.h>

#include <algorithm>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static std::map<std::string, LV2_URID> g_urids;
static LV2_URID mapUri(LV2_URID_Map_Handle, const char* uri)
{
    auto it = g_urids.find(uri);
    if (it != g_urids.end()) return it->second;
    const LV2_URID id = static_cast<LV2_URID>(g_urids.size() + 1);
    g_urids[uri] = id;
    return id;
}

// a control in a preset of the host's list
struct PresetValues { int found = 0, wrong = 0, global = 0; bf::AmpParams wanted; };
static void presetValue(const char* symbol, void* data, const void* value, uint32_t size, uint32_t type)
{
    auto* v = static_cast<PresetValues*>(data);
    for (int i = 0; i < static_cast<int>(bf::kNumInputParams); ++i) {
        if (std::strcmp(bf::kParamInfo[i].symbol, symbol) != 0) continue;
        ++v->found;
        v->global += bf::isGlobalParam(i);
        double x = 1e30;   // the type follows from how the number is written
        if (type == mapUri(nullptr, LV2_ATOM__Float) && size == 4) { float f; std::memcpy(&f, value, 4); x = f; }
        else if (type == mapUri(nullptr, LV2_ATOM__Double) && size == 8) std::memcpy(&x, value, 8);
        else if (type == mapUri(nullptr, LV2_ATOM__Int) && size == 4) { int32_t n; std::memcpy(&n, value, 4); x = n; }
        v->wrong += !(std::fabs(x - v->wanted[i]) < 1e-5);
    }
}
static int checkPresets(LilvWorld* world, const LilvPlugin* plugin, LV2_URID_Map* map)
{
    LilvNode* cls = lilv_new_uri(world, "http://lv2plug.in/ns/ext/presets#Preset");
    LilvNodes* all = lilv_plugin_get_related(plugin, cls);
    int count = 0, bad = 0, controls = 0;
    for (int i = 0; i < static_cast<int>(bf::kNumInputParams); ++i) controls += !bf::isGlobalParam(i);
    LILV_FOREACH(nodes, it, all) {
        const LilvNode* node = lilv_nodes_get(all, it);
        lilv_world_load_resource(world, node);
        LilvState* state = lilv_state_new_from_world(world, map, node);
        const char* label = state ? lilv_state_get_label(state) : nullptr;
        const int index = label ? bf::findPresetExact(label) : -1;
        PresetValues v;
        if (index >= 0) {
            v.wanted = bf::factorySettings(index);
            lilv_state_emit_port_values(state, presetValue, &v);
        }
        const bool ok = index >= 0 && v.found == controls && v.global == 0 && v.wrong == 0 && lilv_state_get_num_properties(state) == 1;
        if (!ok) std::printf("   %s: %d of %d controls, %d of the setup, %d wrong FAIL\n", label ? label : lilv_node_as_string(node), v.found, controls, v.global, v.wrong);
        bad += !ok;
        ++count;
        lilv_state_free(state);
    }
    lilv_nodes_free(all);
    lilv_node_free(cls);
    const bool ok = bad == 0 && count == bf::kNumPresets;
    std::printf("LV2: %d presets of %d, %d bad: %s\n", count, bf::kNumPresets, bad, ok ? "ALL OK" : "FAILED");
    return ok ? 0 : 1;
}

// synchronous worker: runs the plugin's work() at once and delivers the
// responses after the next run(), as allowed for offline hosts
struct Worker {
    const LV2_Worker_Interface* iface = nullptr;
    LV2_Handle handle = nullptr;
    std::vector<std::vector<uint8_t>> responses;
};
static LV2_Worker_Status workerRespond(LV2_Worker_Respond_Handle h, uint32_t size, const void* data)
{
    auto* w = static_cast<Worker*>(h);
    const uint8_t* b = static_cast<const uint8_t*>(data);
    w->responses.emplace_back(b, b + size);
    return LV2_WORKER_SUCCESS;
}
static LV2_Worker_Status workerSchedule(LV2_Worker_Schedule_Handle h, uint32_t size, const void* data)
{
    auto* w = static_cast<Worker*>(h);
    if (!w->iface || !w->iface->work) return LV2_WORKER_ERR_UNKNOWN;
    return w->iface->work(w->handle, workerRespond, w, size, data);
}

// state retrieve: only the IR file
struct StateData { std::string key, value; LV2_URID keyUrid = 0, pathType = 0; };
static const void* stateRetrieve(LV2_State_Handle h, uint32_t key, size_t* size, uint32_t* type, uint32_t* flags)
{
    auto* s = static_cast<StateData*>(h);
    if (key != s->keyUrid || s->value.empty()) return nullptr;
    *size = s->value.size() + 1;
    *type = s->pathType;
    *flags = LV2_STATE_IS_POD | LV2_STATE_IS_PORTABLE;
    return s->value.c_str();
}
static char* absolutePath(LV2_State_Map_Path_Handle, const char* p) { return strdup(p); }
static char* abstractPath(LV2_State_Map_Path_Handle, const char* p) { return strdup(p); }
static void freePath(LV2_State_Free_Path_Handle, char* p) { std::free(p); }

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "usage: %s in.wav [symbol=value ...] | --presets\n", argv[0]); return 2; }
    const char* const kUri = "https://github.com/timv2903/git/bluesface";

    if (std::strcmp(argv[1], "--presets") == 0) {
        LilvWorld* world = lilv_world_new();
        lilv_world_load_all(world);
        LilvNode* uri = lilv_new_uri(world, kUri);
        const LilvPlugin* plugin = lilv_plugins_get_by_uri(lilv_world_get_all_plugins(world), uri);
        LV2_URID_Map map { nullptr, mapUri };
        const int result = plugin ? checkPresets(world, plugin, &map) : 1;
        if (!plugin) std::fprintf(stderr, "plugin not found (set LV2_PATH)\n");
        lilv_node_free(uri);
        lilv_world_free(world);
        return result;
    }

    // read 16-bit mono wav
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) return 1;
    uint8_t h[44];
    if (std::fread(h, 1, 44, f) != 44) return 1;
    uint32_t fs, sz; std::memcpy(&fs, h + 24, 4); std::memcpy(&sz, h + 40, 4);
    std::vector<int16_t> pcm(sz / 2);
    pcm.resize(std::fread(pcm.data(), 2, pcm.size(), f));
    std::fclose(f);
    std::vector<float> in(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) in[i] = pcm[i] / 32768.0f;

    LilvWorld* world = lilv_world_new();
    lilv_world_load_all(world);
    LilvNode* uri = lilv_new_uri(world, kUri);
    const LilvPlugin* plugin = lilv_plugins_get_by_uri(lilv_world_get_all_plugins(world), uri);
    if (!plugin) { std::fprintf(stderr, "plugin not found (set LV2_PATH)\n"); return 1; }

    LV2_URID_Map map { nullptr, mapUri };
    const int32_t maxBlock = 256, minBlock = 1;
    const float sampleRate = static_cast<float>(fs);
    const LV2_URID tInt = mapUri(nullptr, LV2_ATOM__Int), tFloat = mapUri(nullptr, LV2_ATOM__Float);
    LV2_Options_Option opts[] = {
        { LV2_OPTIONS_INSTANCE, 0, mapUri(nullptr, LV2_BUF_SIZE__maxBlockLength), sizeof(int32_t), tInt, &maxBlock },
        { LV2_OPTIONS_INSTANCE, 0, mapUri(nullptr, LV2_BUF_SIZE__minBlockLength), sizeof(int32_t), tInt, &minBlock },
        { LV2_OPTIONS_INSTANCE, 0, mapUri(nullptr, LV2_PARAMETERS__sampleRate), sizeof(float), tFloat, &sampleRate },
        { LV2_OPTIONS_INSTANCE, 0, 0, 0, 0, nullptr },
    };
    LV2_Feature fMap { LV2_URID__map, &map }, fOpts { LV2_OPTIONS__options, opts },
        fBounded { LV2_BUF_SIZE__boundedBlockLength, nullptr };
    Worker worker;
    LV2_Worker_Schedule schedule { &worker, workerSchedule };
    LV2_Feature fWorker { LV2_WORKER__schedule, &schedule };
    const LV2_Feature* features[] = { &fMap, &fOpts, &fBounded, &fWorker, nullptr };

    LilvInstance* inst = lilv_plugin_instantiate(plugin, fs, features);
    if (!inst) { std::fprintf(stderr, "instantiate failed\n"); return 1; }
    worker.handle = lilv_instance_get_handle(inst);
    worker.iface = static_cast<const LV2_Worker_Interface*>(lilv_instance_get_extension_data(inst, LV2_WORKER__interface));

    // restore the IR file state, like a DAW loading a project
    std::string irFile;
    for (int a = 2; a < argc; ++a)
        if (std::strncmp(argv[a], "ir=", 3) == 0) irFile = argv[a] + 3;
    if (!irFile.empty()) {
        const auto* state = static_cast<const LV2_State_Interface*>(lilv_instance_get_extension_data(inst, LV2_STATE__interface));
        if (!state) { std::fprintf(stderr, "no state interface\n"); return 1; }
        StateData sd;
        sd.keyUrid = mapUri(nullptr, "https://github.com/timv2903/git/bluesface#ir_file");
        sd.pathType = mapUri(nullptr, LV2_ATOM__Path);
        sd.value = irFile;
        LV2_State_Map_Path mp { nullptr, abstractPath, absolutePath };
        LV2_State_Free_Path fp { nullptr, freePath };
        LV2_Feature fMp { LV2_STATE__mapPath, &mp }, fFp { LV2_STATE__freePath, &fp };
        const LV2_Feature* sf[] = { &fMp, &fFp, nullptr };
        if (state->restore(worker.handle, stateRetrieve, &sd, 0, sf) != LV2_STATE_SUCCESS) { std::fprintf(stderr, "restore failed\n"); return 1; }
    }

    const uint32_t nPorts = lilv_plugin_get_num_ports(plugin);
    std::vector<float> ctrl(nPorts, 0.0f), mins(nPorts), maxs(nPorts), defs(nPorts);
    lilv_plugin_get_port_ranges_float(plugin, mins.data(), maxs.data(), defs.data());
    LilvNode* audioClass = lilv_new_uri(world, LILV_URI_AUDIO_PORT);
    LilvNode* inputClass = lilv_new_uri(world, LILV_URI_INPUT_PORT);
    LilvNode* atomClass = lilv_new_uri(world, LV2_ATOM__AtomPort);
    // Atom sequence buffers (8-byte aligned): input stays empty, output gets capacity each run
    constexpr uint32_t kAtomCap = 8192;
    std::vector<uint64_t> atomIn(kAtomCap / 8), atomOut(kAtomCap / 8);
    const LV2_URID tSeq = mapUri(nullptr, LV2_ATOM__Sequence), tChunk = mapUri(nullptr, LV2_ATOM__Chunk);
    auto resetAtoms = [&]() {
        auto* si = reinterpret_cast<LV2_Atom_Sequence*>(atomIn.data());
        si->atom.size = sizeof(LV2_Atom_Sequence_Body); si->atom.type = tSeq; si->body.unit = 0; si->body.pad = 0;
        auto* so = reinterpret_cast<LV2_Atom_Sequence*>(atomOut.data());
        so->atom.size = kAtomCap - sizeof(LV2_Atom); so->atom.type = tChunk;
    };
    resetAtoms();
    int irStatusPort = -1;

    std::vector<float> outL(maxBlock), outR(maxBlock), inBuf(maxBlock);
    int outIdx = 0;
    for (uint32_t p = 0; p < nPorts; ++p) {
        const LilvPort* port = lilv_plugin_get_port_by_index(plugin, p);
        if (lilv_port_is_a(plugin, port, atomClass)) {
            lilv_instance_connect_port(inst, p, (lilv_port_is_a(plugin, port, inputClass) ? atomIn : atomOut).data());
        } else if (lilv_port_is_a(plugin, port, audioClass)) {
            if (lilv_port_is_a(plugin, port, inputClass)) lilv_instance_connect_port(inst, p, inBuf.data());
            else lilv_instance_connect_port(inst, p, (outIdx++ == 0 ? outL : outR).data());
        } else {
            ctrl[p] = std::isnan(defs[p]) ? 0.0f : defs[p];
            const char* sym = lilv_node_as_string(lilv_port_get_symbol(plugin, port));
            if (std::strcmp(sym, "meter_ir") == 0) irStatusPort = static_cast<int>(p);
            for (int a = 2; a < argc; ++a) {
                const char* eq = std::strchr(argv[a], '=');
                if (eq && std::string(argv[a], static_cast<size_t>(eq - argv[a])) == sym) ctrl[p] = static_cast<float>(std::atof(eq + 1));
            }
            lilv_instance_connect_port(inst, p, &ctrl[p]);
        }
    }

    lilv_instance_activate(inst);
    double peak = 0;
    bool finite = true;
    for (size_t pos = 0; pos < in.size(); pos += maxBlock) {
        const uint32_t n = static_cast<uint32_t>(std::min<size_t>(maxBlock, in.size() - pos));
        std::memcpy(inBuf.data(), in.data() + pos, n * sizeof(float));
        resetAtoms();
        lilv_instance_run(inst, n);
        if (worker.iface && worker.iface->work_response) {
            for (auto& r : worker.responses)
                worker.iface->work_response(worker.handle, static_cast<uint32_t>(r.size()), r.data());
            worker.responses.clear();
            if (worker.iface->end_run) worker.iface->end_run(worker.handle);
        }
        for (uint32_t i = 0; i < n; ++i) {
            finite &= std::isfinite(outL[i]) && std::isfinite(outR[i]);
            peak = std::max(peak, (double)std::fabs(outL[i]));
        }
    }
    lilv_instance_deactivate(inst);
    std::printf("LV2: rendered %zu frames @ %u Hz: %s, peak %.1f dBFS\n", in.size(), fs,
                finite ? "finite" : "NaN/Inf!", 20 * std::log10(peak + 1e-12));
    bool irOk = true;
    if (!irFile.empty()) {
        const float st = irStatusPort >= 0 ? ctrl[static_cast<size_t>(irStatusPort)] : -1.0f;
        irOk = st == 1.0f;
        std::printf("LV2: IR state restored, plugin reports status %.0f -> %s\n", st, irOk ? "loaded" : "FAIL");
    }

    lilv_instance_free(inst);
    lilv_node_free(audioClass); lilv_node_free(inputClass); lilv_node_free(atomClass); lilv_node_free(uri);
    lilv_world_free(world);
    return finite && irOk ? 0 : 1;
}
