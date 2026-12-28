// Bluesglow - project state: old projects, saving and loading, damaged states
//
// Loads the built .clap binary like a DAW and works with its project state.
//
//   state_test bluesglow.clap tests/projects            all checks
//   state_test bluesglow.clap --make tests/projects 7.0.0
//        stores a project of this version: every parameter has a value of its own. Run it once
//        for every release and keep the two files; later versions have to read them
//
// tests/projects: <version>.state is what the DAW stored, <version>.txt the values that belong to it.
#include "clap/entry.h"
#include "clap/events.h"
#include "clap/ext/params.h"
#include "clap/ext/state.h"
#include "clap/plugin-factory.h"

#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <vector>

static const void* hostGetExtension(const clap_host_t*, const char*) { return nullptr; }
static void hostNoop(const clap_host_t*) {}

struct Reader {
    const std::string& data; size_t at = 0; size_t chunk = 4096;
    static int64_t read(const clap_istream_t* s, void* to, uint64_t size)
    {
        auto* r = static_cast<Reader*>(s->ctx);
        const size_t n = std::min({ static_cast<size_t>(size), r->data.size() - r->at, r->chunk });
        std::memcpy(to, r->data.data() + r->at, n);
        r->at += n;
        return static_cast<int64_t>(n);
    }
};
static int64_t appendTo(const clap_ostream_t* s, const void* d, uint64_t n)
{
    static_cast<std::string*>(s->ctx)->append(static_cast<const char*>(d), n);
    return static_cast<int64_t>(n);
}

struct Events {
    std::vector<clap_event_param_value_t> ev;
    static uint32_t size(const clap_input_events_t* l) { return static_cast<uint32_t>(static_cast<Events*>(l->ctx)->ev.size()); }
    static const clap_event_header_t* get(const clap_input_events_t* l, uint32_t i) { return &static_cast<Events*>(l->ctx)->ev[i].header; }
};
static bool ignoreEvent(const clap_output_events_t*, const clap_event_header_t*) { return true; }

using Values = std::map<clap_id, double>;
static int failures = 0;

class Instance {
public:
    explicit Instance(const clap_plugin_factory_t* f)
    {
        host_.clap_version = CLAP_VERSION;
        host_.name = "bluesglow-state-test"; host_.vendor = "test"; host_.url = ""; host_.version = "1";
        host_.get_extension = hostGetExtension;
        host_.request_restart = host_.request_process = host_.request_callback = hostNoop;
        plug_ = f->create_plugin(f, &host_, f->get_plugin_descriptor(f, 0)->id);
        if (!plug_ || !plug_->init(plug_)) { std::fprintf(stderr, "cannot create the plugin\n"); std::exit(1); }
        params_ = static_cast<const clap_plugin_params_t*>(plug_->get_extension(plug_, CLAP_EXT_PARAMS));
        state_ = static_cast<const clap_plugin_state_t*>(plug_->get_extension(plug_, CLAP_EXT_STATE));
        for (uint32_t i = 0; i < params_->count(plug_); ++i) {
            clap_param_info_t info;
            params_->get_info(plug_, i, &info);
            if (!(info.flags & CLAP_PARAM_IS_READONLY)) infos_.push_back(info);
        }
    }
    ~Instance() { plug_->destroy(plug_); }

    const std::vector<clap_param_info_t>& infos() const { return infos_; }
    Values values() const
    {
        Values v;
        for (const auto& i : infos_) params_->get_value(plug_, i.id, &v[i.id]);
        return v;
    }
    void set(const std::map<clap_id, double>& v)
    {
        Events e;
        for (const auto& [id, value] : v) {
            clap_event_param_value_t p {};
            p.header.size = sizeof(p); p.header.space_id = CLAP_CORE_EVENT_SPACE_ID; p.header.type = CLAP_EVENT_PARAM_VALUE;
            p.param_id = id; p.note_id = p.port_index = p.channel = p.key = -1; p.value = value;
            e.ev.push_back(p);
        }
        const clap_input_events_t in { &e, Events::size, Events::get };
        const clap_output_events_t out { nullptr, ignoreEvent };
        params_->flush(plug_, &in, &out);
    }
    std::string save() const
    {
        std::string s;
        const clap_ostream_t o { &s, appendTo };
        return state_->save(plug_, &o) ? s : std::string();
    }
    bool load(const std::string& s, size_t chunk = 4096)
    {
        Reader r { s, 0, chunk };
        const clap_istream_t i { &r, Reader::read };
        return state_->load(plug_, &i);
    }
    clap_id idOf(const char* name) const
    {
        for (uint32_t i = 0; i < params_->count(plug_); ++i) {
            clap_param_info_t info;
            if (params_->get_info(plug_, i, &info) && std::strcmp(info.name, name) == 0) return info.id;
        }
        std::printf("no parameter \"%s\"\n", name);
        ++failures;
        return 0;
    }
    double value(const char* name) const { double v = 0.0; params_->get_value(plug_, idOf(name), &v); return v; }
    // the left output for this input at 48 kHz, in a song of that tempo
    std::vector<float> render(const std::vector<float>& in, double bpm)
    {
        std::vector<float> l(in.size()), r(in.size());
        if (!plug_->activate(plug_, 48000.0, 1, 256) || !plug_->start_processing(plug_)) return {};
        Events none;
        const clap_input_events_t ie { &none, Events::size, Events::get };
        const clap_output_events_t oe { nullptr, ignoreEvent };
        clap_event_transport_t t {};
        t.header.size = sizeof(t); t.header.space_id = CLAP_CORE_EVENT_SPACE_ID; t.header.type = CLAP_EVENT_TRANSPORT;
        t.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | CLAP_TRANSPORT_IS_PLAYING;
        t.tempo = bpm; t.tsig_num = 4; t.tsig_denom = 4;
        for (size_t at = 0; at + 256 <= in.size(); at += 256) {
            float* ip[1] = { const_cast<float*>(in.data() + at) };
            float* op[2] = { l.data() + at, r.data() + at };
            clap_audio_buffer_t ib {}, ob {};
            ib.data32 = ip; ib.channel_count = 1; ob.data32 = op; ob.channel_count = 2;
            clap_process_t p {};
            p.steady_time = static_cast<int64_t>(at); p.frames_count = 256; p.transport = &t;
            p.audio_inputs = &ib; p.audio_inputs_count = 1; p.audio_outputs = &ob; p.audio_outputs_count = 1;
            p.in_events = &ie; p.out_events = &oe;
            plug_->process(plug_, &p);
        }
        plug_->stop_processing(plug_);
        plug_->deactivate(plug_);
        return l;
    }
    // plays half a second; true if the sound is finite and there is some
    bool plays(double fs = 48000.0)
    {
        if (!plug_->activate(plug_, fs, 1, 256) || !plug_->start_processing(plug_)) return false;
        std::vector<float> in(256), l(256), r(256);
        float* ip[1] = { in.data() };
        float* op[2] = { l.data(), r.data() };
        clap_audio_buffer_t ib {}, ob {};
        ib.data32 = ip; ib.channel_count = 1; ob.data32 = op; ob.channel_count = 2;
        Events none;
        const clap_input_events_t ie { &none, Events::size, Events::get };
        const clap_output_events_t oe { nullptr, ignoreEvent };
        double peak = 0.0;
        bool finite = true;
        for (int b = 0; b < 94; ++b) {
            for (int i = 0; i < 256; ++i) in[static_cast<size_t>(i)] = static_cast<float>(0.2 * std::sin(0.0288 * (b * 256 + i)));
            clap_process_t p {};
            p.steady_time = b * 256; p.frames_count = 256;
            p.audio_inputs = &ib; p.audio_inputs_count = 1; p.audio_outputs = &ob; p.audio_outputs_count = 1;
            p.in_events = &ie; p.out_events = &oe;
            plug_->process(plug_, &p);
            for (float v : l) { finite = finite && std::isfinite(v); peak = std::max(peak, static_cast<double>(std::fabs(v))); }
        }
        plug_->stop_processing(plug_);
        plug_->deactivate(plug_);
        return finite && peak > 1e-4 && peak <= 1.001 * std::pow(10.0, 12.0 / 20.0);
    }

private:
    clap_host_t host_ {};
    const clap_plugin_t* plug_ = nullptr;
    const clap_plugin_params_t* params_ = nullptr;
    const clap_plugin_state_t* state_ = nullptr;
    std::vector<clap_param_info_t> infos_;
};

// a value for every parameter that differs from its default and from the others
static std::map<clap_id, double> ownValues(const Instance& p)
{
    std::map<clap_id, double> v;
    for (const auto& i : p.infos()) {
        const double pos = 0.15 + 0.7 * std::fmod(static_cast<double>(i.id) * 0.61803, 1.0), span = i.max_value - i.min_value;
        double x = i.min_value + pos * span;
        if (i.flags & CLAP_PARAM_IS_STEPPED) {
            x = std::floor(x + 0.5);
            if (x == i.default_value) x = x + 1.0 <= i.max_value ? x + 1.0 : x - 1.0;
        } else x = std::round(x * 100.0) / 100.0;
        v[i.id] = x;
    }
    return v;
}

static std::string readFile(const std::filesystem::path& p)
{
    std::string s;
    if (std::FILE* f = std::fopen(p.c_str(), "rb")) {
        char b[4096];
        for (size_t n; (n = std::fread(b, 1, sizeof(b), f)) > 0;) s.append(b, n);
        std::fclose(f);
    }
    return s;
}

static void report(const std::string& what, bool ok)
{
    std::printf("%s: %s\n", what.c_str(), ok ? "ok" : "FAIL");
    failures += !ok;
}

static bool sameValues(const Values& want, const Instance& p, const char* title)
{
    bool ok = true;
    const Values have = p.values();
    for (const auto& [id, v] : want) {
        const auto it = have.find(id);
        if (it == have.end() || std::fabs(it->second - v) > 1e-3) {
            const char* name = "?";
            for (const auto& i : p.infos()) if (i.id == id) name = i.name;
            std::printf("   %s: %u (%s) should be %g, is %s\n", title, id, name, v, it == have.end() ? "gone" : std::to_string(it->second).c_str());
            ok = false;
        }
    }
    return ok;
}

// A host may end without closing the plugin file. In a process of its own: that ends well, or it does not
static bool endsWithoutGoodbye(const char* file)
{
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        void* lib = dlopen(file, RTLD_NOW | RTLD_LOCAL);
        const auto* entry = lib ? static_cast<const clap_plugin_entry_t*>(dlsym(lib, "clap_entry")) : nullptr;
        if (!entry || !entry->init(file)) std::exit(3);
        bool ok = false;
        { Instance p(static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID))); ok = p.plays(); }
        std::exit(ok ? 0 : 4);
    }
    int status = -1;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::fprintf(stderr, "usage: %s bluesglow.clap projects | bluesglow.clap --make projects version\n", argv[0]); return 2; }
    if (std::strcmp(argv[2], "--make") != 0) report("the host ends without closing the plugin file", endsWithoutGoodbye(argv[1]));
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { std::fprintf(stderr, "cannot load the plugin: %s\n", dlerror()); return 1; }
    const auto* entry = static_cast<const clap_plugin_entry_t*>(dlsym(lib, "clap_entry"));
    if (!entry || !entry->init(argv[1])) return 1;
    const auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));

    if (std::strcmp(argv[2], "--make") == 0 && argc > 4) {
        Instance p(factory);
        p.set(ownValues(p));
        const std::string base = std::string(argv[3]) + "/" + argv[4], state = p.save();
        std::FILE* f = std::fopen((base + ".state").c_str(), "wb");
        std::FILE* t = std::fopen((base + ".txt").c_str(), "wb");
        if (!f || !t || state.empty()) { std::fprintf(stderr, "cannot write %s\n", base.c_str()); return 1; }
        std::fwrite(state.data(), 1, state.size(), f);
        const Values v = p.values();
        for (const auto& i : p.infos()) std::fprintf(t, "%u\t%.6g\t%s\n", i.id, v.at(i.id), i.name);
        std::fclose(f); std::fclose(t);
        std::printf("wrote %s.state and .txt, %zu parameters\n", base.c_str(), p.infos().size());
        return 0;
    }

    // ---- projects of older versions
    Values defaults;
    { Instance p(factory); defaults = p.values(); }
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(argv[2]))
        if (e.path().extension() == ".state") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    report("projects found (" + std::to_string(files.size()) + ")", !files.empty());
    for (const auto& f : files) {
        Values want = defaults;   // parameters that did not exist yet keep their default
        size_t stored = 0;
        std::string text = readFile(std::filesystem::path(f).replace_extension(".txt"));
        for (char *save = nullptr, *line = strtok_r(text.data(), "\r\n", &save); line; line = strtok_r(nullptr, "\r\n", &save))
            if (char* tab = std::strchr(line, '\t')) { want[static_cast<clap_id>(std::atoi(line))] = std::atof(tab + 1); ++stored; }
        Instance p(factory);
        const bool ok = p.load(readFile(f)) && stored > 0 && sameValues(want, p, f.filename().c_str());
        report("project of " + f.stem().string() + ", " + std::to_string(stored) + " stored values", ok && p.plays());
    }

    // ---- save, load into a new instance, save again: nothing may change
    {
        Instance a(factory), b(factory), c(factory);
        a.set(ownValues(a));
        const std::string s = a.save();
        bool ok = !s.empty() && b.load(s) && b.save() == s && sameValues(a.values(), b, "round trip");
        report("saving and loading (" + std::to_string(s.size()) + " bytes)", ok);
        // CLAP allows a host to hand over the data in smaller pieces than asked for. DPF then loses
        // values (docs/audit-6.3.md, finding D1), so for now this is a note and not a failure
        int lost = 0;
        for (size_t n = 1; n < 511; ++n) lost += !(c.load(s, n) && c.save() == s);
        std::printf("loading in pieces of 1 to 510 bytes: %d of 510 sizes lose values%s\n", lost, lost ? " (known, DPF)" : "");
    }

    // ---- damaged states: any answer is fine, but no crash, and the values stay in their range
    {
        std::mt19937 r(3);
        Instance p(factory);
        const std::string good = p.save();
        bool ok = true;
        int accepted = 0;
        for (int k = 0; k < 3000 && ok; ++k) {
            std::string s = good;
            for (int i = static_cast<int>(r() % 12); i-- > 0;) s[r() % s.size()] = static_cast<char>(r());
            if (r() % 3 == 0) s.resize(r() % s.size());
            if (r() % 5 == 0) s.insert(r() % (s.size() + 1), std::string(2000, "9e-\0"[r() % 4]));
            std::fflush(stderr);
            accepted += p.load(s, 1 + r() % 600);
            const Values v = p.values();
            for (const auto& i : p.infos()) {
                const double x = v.at(i.id);
                if (!(x >= i.min_value && x <= i.max_value)) { std::printf("   %s = %g is out of range\n", i.name, x); ok = false; }
            }
        }
        ok = ok && p.load(good) && p.plays();
        report("3000 damaged states (" + std::to_string(accepted) + " accepted), plays afterwards", ok);
    }

    // a short burst after half a second, and when something comes later: the loudest sample in between
    std::vector<float> burst(4 * 48000, 0.0f);
    for (int i = 0; i < 240; ++i) burst[static_cast<size_t>(24000 + i)] = static_cast<float>(0.1 * std::sin(0.0785 * i) * std::sin(0.01309 * i));
    auto echoAfter = [](const std::vector<float>& x, size_t from, size_t to) {
        auto less = [](float a, float b) { return std::fabs(a) < std::fabs(b); };
        if (x.size() < to) return 0.0;
        const auto first = std::max_element(x.begin() + 24000, x.begin() + 24000 + 1200, less);
        const auto echo = std::max_element(x.begin() + static_cast<long>(24000 + from), x.begin() + static_cast<long>(to), less);
        return std::fabs(*echo) < 0.02f * std::fabs(*first) ? 0.0 : static_cast<double>(echo - first) / 48.0;
    };

    // ---- the tempo of the host reaches the delay
    {
        Instance p(factory);
        p.set({ { p.idOf("Spring Reverb"), 0 }, { p.idOf("Delay On"), 1 }, { p.idOf("Delay Sync"), 1 }, { p.idOf("Delay Mix"), 10 },
                { p.idOf("Delay Feedback"), 0 }, { p.idOf("Delay Modulation"), 0 } });
        const double a = echoAfter(p.render(burst, 100.0), 12000, burst.size()), b = echoAfter(p.render(burst, 50.0), 12000, burst.size());
        std::printf("   1/2 note at 100 and 50 BPM: echo after %.0f and %.0f ms\n", a, b);
        report("tempo of the host", std::fabs(a - 1200.0) < 2.0 && std::fabs(b - 2400.0) < 2.0);
    }

    // ---- IR file from a project: it sounds, an unusable one is reported, both stay in the project
    {
        const std::string dir = std::filesystem::temp_directory_path().string(), tag = std::to_string(static_cast<unsigned long>(reinterpret_cast<uintptr_t>(&dir) ^ std::random_device {}()));
        const std::string good = dir + "/bluesglow-state-" + tag + ".wav", bad = dir + "/bluesglow-state-" + tag + "-bad.wav";
        std::string w = "RIFF....WAVEfmt ";
        auto num = [&](uint32_t v, int n) { for (; n-- > 0; v >>= 8) w.push_back(static_cast<char>(v & 0xFF)); };
        num(16, 4); num(1, 2); num(1, 2); num(48000, 4); num(96000, 4); num(2, 2); num(16, 2); w += "data"; num(2 * 6000, 4);
        for (int i = 0; i < 6000; ++i) num(i == 2 ? 30000 : (i == 2402 ? 20000 : 0), 2);   // two clicks, 50 ms apart
        for (const std::string& f : { good, bad }) {
            if (std::FILE* o = std::fopen(f.c_str(), "wb")) { std::fwrite(w.data(), 1, f == good ? w.size() : 30, o); std::fclose(o); }
        }
        auto project = [&](const std::string& ir) {
            Instance p(factory);
            p.set({ { p.idOf("Spring Reverb"), 0 }, { p.idOf("Cabinet"), 5 } });
            std::string s = p.save();
            const size_t at = s.find("ir_file");
            return at == std::string::npos ? std::string() : s.insert(at + 8, ir);
        };
        struct Case { const char* what; std::string file; double status, echo; };
        for (const Case& c : { Case { "IR file from a project", good, 1, 50 }, Case { "damaged IR file", bad, 2, 0 }, Case { "missing IR file", good + "x", 2, 0 }, Case { "no IR file", "", 0, 0 } }) {
            Instance p(factory);
            const std::string s = project(c.file);
            const bool loaded = p.load(s);
            const double echo = echoAfter(p.render(burst, 120.0), 1600, 24000 + 4800);
            const double status = p.value("User IR Status");
            const bool kept = p.save() == s;
            std::printf("   %s: status %.0f, second click after %.0f ms\n", c.what, status, echo);
            report(c.what, loaded && kept && status == c.status && std::fabs(echo - c.echo) < 1.0);
        }
        std::remove(good.c_str()); std::remove(bad.c_str());
    }

    entry->deinit();
    dlclose(lib);
    std::printf("%s\n", failures ? "FAILED" : "ALL OK");
    return failures ? 1 : 0;
}
