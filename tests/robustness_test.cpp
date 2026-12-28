// Bluesglow - robustness: damaged files, random settings, real-time rules
//
//   robustness_test files [count]      damaged WAV and preset files
//   robustness_test settings [count]   random settings, buffer sizes, sample rates and input
//   robustness_test threads            settings and IRs from other threads while playing
//   robustness_test realtime           no memory allocation on the audio thread (Linux)
//
// Random, but the same in every run: a failure can be repeated.
// tests/sanitize.sh runs them with the sanitizers; `threads` shows most with the thread sanitizer.
#include "AmpEngine.hpp"
#include "ImpulseResponse.hpp"
#include "Presets.hpp"
#include "UserPresets.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace bf;

// ---- memory allocations of the current thread while `g_watch` is on -------------------------
static thread_local bool g_watch = false;
static thread_local long g_allocs = 0;

#if defined(__GLIBC__) && !defined(BLUESGLOW_SANITIZED)
extern "C" {
void* __libc_malloc(size_t);
void* __libc_calloc(size_t, size_t);
void* __libc_realloc(void*, size_t);
void* __libc_memalign(size_t, size_t);
void __libc_free(void*);
void* malloc(size_t n) { if (g_watch) ++g_allocs; return __libc_malloc(n); }
void* calloc(size_t n, size_t s) { if (g_watch) ++g_allocs; return __libc_calloc(n, s); }
void* realloc(void* p, size_t n) { if (g_watch) ++g_allocs; return __libc_realloc(p, n); }
void* aligned_alloc(size_t a, size_t n) { if (g_watch) ++g_allocs; return __libc_memalign(a, n); }
int posix_memalign(void** p, size_t a, size_t n) { if (g_watch) ++g_allocs; *p = __libc_memalign(a, n); return *p ? 0 : 12; }
void free(void* p) { if (g_watch && p) ++g_allocs; __libc_free(p); }
}
static constexpr bool kCanWatch = true;
#else
static constexpr bool kCanWatch = false;
#endif

static bool writeFile(const std::string& path, const std::vector<unsigned char>& d)
{
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(d.data(), 1, d.size(), f) == d.size();
    return std::fclose(f) == 0 && ok;
}

// ---------------------------------------------------------------------------------------------
static int testFiles(long count)
{
    std::mt19937 r(7);
    auto upTo = [&](size_t n) { return static_cast<size_t>(r() % static_cast<uint32_t>(n)); };
    const std::string dir = pathToUtf8(fs::temp_directory_path());
    const std::string tag = std::to_string(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
    const std::string wav = dir + "/bluesglow-" + tag + ".wav", preset = dir + "/bluesglow-" + tag + ".bfpreset";
    long wavOk = 0, presetOk = 0, bad = 0;
    for (long k = 0; k < count; ++k) {
        {   // a valid WAV file with some bytes changed or its end missing
            const int fmt = r() % 3 == 0 ? 3 : 1, pcm[3] = { 16, 24, 32 }, rates[4] = { 8000, 44100, 48000, 192000 };
            const int bits = fmt == 3 ? (r() % 2 ? 32 : 64) : pcm[upTo(3)], ch = 1 + static_cast<int>(upTo(2)), frames = static_cast<int>(upTo(400));
            const uint32_t bytes = static_cast<uint32_t>(frames * ch * bits / 8), rate = static_cast<uint32_t>(rates[upTo(4)]);
            std::vector<unsigned char> d;
            auto text = [&](const char* c) { d.insert(d.end(), c, c + 4); };
            auto num = [&](uint32_t v, int n) { for (int i = 0; i < n; ++i) d.push_back(static_cast<unsigned char>(v >> (8 * i))); };
            text("RIFF"); num(36 + bytes, 4); text("WAVE"); text("fmt "); num(16, 4); num(static_cast<uint32_t>(fmt), 2);
            num(static_cast<uint32_t>(ch), 2); num(rate, 4); num(0, 4); num(static_cast<uint32_t>(ch * bits / 8), 2);
            num(static_cast<uint32_t>(bits), 2); text("data"); num(bytes, 4);
            for (uint32_t i = 0; i < bytes; ++i) d.push_back(static_cast<unsigned char>(r()));
            for (size_t i = upTo(6); i-- > 0;) d[upTo(std::min<size_t>(d.size(), 60))] = static_cast<unsigned char>(r());
            if (r() % 3 == 0) d.resize(upTo(d.size()));
            if (!writeFile(wav, d)) { std::printf("cannot write %s\n", wav.c_str()); return 1; }
            std::vector<float> x; double fs = 0.0; std::string err;
            if (readWav(wav.c_str(), x, fs, err)) {
                ++wavOk;
                for (float v : prepareIr(x, fs, 48000.0))
                    if (!std::isfinite(v) || std::fabs(v) > 1e3f) { ++bad; break; }
            } else if (err.empty()) ++bad;   // a refused file has to say why
        }
        {   // a valid preset with some bytes changed, its end missing or a huge number inside
            std::string t = "# Bluesglow preset\nname=Test\nversion=6\n";
            for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) t += std::string(kParamInfo[i].symbol) + "=" + formatNumber(kParamInfo[i].def) + "\n";
            t += "ir_file=/x/y.wav\n";
            std::vector<unsigned char> d(t.begin(), t.end());
            for (size_t i = upTo(40); i-- > 0;) d[upTo(d.size())] = static_cast<unsigned char>(r());
            if (r() % 4 == 0) d.resize(upTo(d.size()));
            if (r() % 4 == 0) { const std::string big(5000, '9'); d.insert(d.begin() + static_cast<long>(upTo(d.size() + 1)), big.begin(), big.end()); }
            if (!writeFile(preset, d)) return 1;
            AmpParams p; std::string name, ir;
            if (loadUserPreset(utf8ToPath(preset), p, name, ir)) {
                ++presetOk;
                for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
                    if (!(p[i] >= kParamInfo[i].min && p[i] <= kParamInfo[i].max)) { ++bad; break; }
            }
        }
    }
    std::remove(wav.c_str());
    std::remove(preset.c_str());
    std::printf("damaged files: %ld WAV (%ld still readable) and %ld presets (%ld), %ld with invalid results: %s\n", count, wavOk, count,
                presetOk, bad, bad ? "FAIL" : "ok");
    return bad ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------
static int testSettings(long count)
{
    std::mt19937 r(11);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    auto engine = std::make_unique<AmpEngine>();
    const double rates[6] = { 44100, 48000, 88200, 96000, 192000, 22050 };
    std::vector<float> in(4096), l(4096), rgt(4096);
    long blocks = 0, changes = 0;
    bool finite = true;
    float peak = 0.0f;
    for (long round = 0; round < count; ++round) {
        AmpParams p;
        auto randomize = [&](int i) {
            const ParamInfo& k = kParamInfo[i];
            float v = k.min + (k.max - k.min) * (r() % 4 == 0 ? (r() % 2 ? 1.0f : 0.0f) : unit(r));   // often at an end stop
            if (k.type == PType::Toggle || k.type == PType::Enum) v = std::floor(v + 0.5f);
            p[i] = v;
        };
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) randomize(i);
        engine->setParams(p);
        const double fs = rates[round % 6];
        engine->prepare(fs);
        double phase = 0.0;
        for (int b = 0; b < 40; ++b) {
            const int n = 1 + static_cast<int>(r() % (b % 8 == 0 ? 4096u : 300u));
            const double f = 60.0 + 3000.0 * unit(r) * unit(r), level = b % 5 == 4 ? 0.0 : (r() % 6 == 0 ? 4.0 : 0.4 * unit(r));
            for (int i = 0; i < n; ++i) { phase += 2.0 * kPi * f / fs; in[static_cast<size_t>(i)] = static_cast<float>(level * std::sin(phase)); }
            for (int k = static_cast<int>(r() % 4); k-- > 0; ++changes) randomize(static_cast<int>(r() % static_cast<uint32_t>(kNumInputParams)));
            if (r() % 25 == 0) { applyPreset(p, static_cast<int>(r() % static_cast<uint32_t>(kNumPresets))); ++changes; }
            engine->setParams(p);
            engine->setTempo(40.0 + 200.0 * unit(r));
            engine->process(in.data(), l.data(), rgt.data(), n);
            ++blocks;
            for (int i = 0; i < n; ++i) {
                finite = finite && std::isfinite(l[static_cast<size_t>(i)]) && std::isfinite(rgt[static_cast<size_t>(i)]);
                peak = std::max(peak, std::max(std::fabs(l[static_cast<size_t>(i)]), std::fabs(rgt[static_cast<size_t>(i)])));
            }
        }
    }
    // the safety limiter ends at 0 dBFS, the output knob adds up to 12 dB
    const bool ok = finite && peak < 4.1f;
    std::printf("random settings: %ld starts, %ld blocks, %ld changes, output %s, peak %.2f: %s\n", count, blocks, changes,
                finite ? "finite" : "NOT FINITE", peak, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------
// a project is loaded, automation runs and an IR is changed while the audio thread plays
static int testThreads()
{
    auto engine = std::make_unique<AmpEngine>();
    auto probe = std::make_unique<ckt::AmpProbe>();
    engine->setProbe(probe.get());
    engine->prepare(48000.0);
    std::atomic<int> running { 3 };
    auto pause = [] { std::this_thread::sleep_for(std::chrono::milliseconds(1)); };
    std::thread projects([&] {
        AmpParams p;
        for (int i = 0; i < 300; ++i) { applyPreset(p, i % kNumPresets); engine->setParams(p); pause(); }
        --running;
    });
    std::thread automation([&] {
        for (int i = 0; i < 300; ++i) { engine->setParam(kTreble, static_cast<float>(i % 11)); engine->setParam(kDelayTime, 100.0f + static_cast<float>(i)); engine->setParam(kSpringSend, static_cast<float>(i % 11)); pause(); }
        --running;
    });
    std::thread loader([&] {
        std::vector<float> h(2000, 0.0f);
        for (int i = 0; i < 40; ++i) { h[static_cast<size_t>(i)] = 0.5f; engine->setUserIr(h.data(), i % 5 == 4 ? 0 : static_cast<int>(h.size())); for (int k = 0; k < 7; ++k) pause(); }
        --running;
    });
    // the window with the page "Inside the Amp"
    std::atomic<bool> open { true };
    std::atomic<long> pictures { 0 }, torn { 0 };
    std::thread window([&] {
        auto r = std::make_unique<ckt::AmpReading>();
        unsigned last = 0;
        for (int i = 0; open; ++i) {
            probe->look(i / 200 % 2, i / 7 % ckt::kNumAmpParts);
            const unsigned n = probe->read(*r);
            if (n != last) {
                last = n;
                ++pictures;
                torn += !(r->model >= 0 && r->model < 8 && r->preamp >= 2 && std::isfinite(r->watts) && std::isfinite(r->supply[0].mean) && r->supply[0].low <= r->supply[0].high);
            }
            pause();
        }
    });
    float in[64], l[64], r[64];
    bool finite = true;
    long at = 0, blocks = 0;
    // (while the presets change all the time, no picture gets finished: some more blocks after that)
    for (long more = 0; running > 0 || (pictures < 20 && more < 20000); ++blocks) {
        more += running == 0;
        for (float& v : in) v = static_cast<float>(0.2 * std::sin(0.0288 * static_cast<double>(at++)));
        engine->process(in, l, r, 64);
        for (int i = 0; i < 64; ++i) finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
    }
    projects.join(); automation.join(); loader.join();
    open = false;
    window.join();
    // two writers at the same time, each with controls of its own: every last value has to arrive
    int lost = 0;
    for (int round = 0; round < 20; ++round) {
        auto write = [&](int first) { for (int n = 0; n <= 2000; ++n) for (int i = first; i < static_cast<int>(kNumInputParams); i += 2) engine->setParam(i, static_cast<float>(n + i + round)); };
        std::thread a(write, 0), b(write, 1);
        a.join(); b.join();
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) lost += engine->param(i) != static_cast<float>(2000 + i + round);
    }
    const bool ok = finite && lost == 0 && pictures > 5 && torn == 0;
    std::printf("threads: %ld blocks with changes from three other threads, output %s, %d values lost; %ld looks inside the amp, %ld of them wrong: %s\n",
                blocks, finite ? "finite" : "NOT FINITE", lost, pictures.load(), torn.load(), ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------------------------
static int testRealtime()
{
    if (!kCanWatch) { std::printf("real time: allocations can only be watched with glibc and without sanitizers - not checked\n"); return 0; }
    {   // does the watching work at all?
        g_allocs = 0; g_watch = true;
        std::vector<double>* volatile x = new std::vector<double>(100);   // volatile: Clang would remove the pair otherwise
        delete x;
        g_watch = false;
        if (g_allocs < 4) { std::printf("real time: the watch does not see allocations: FAIL\n"); return 1; }
    }
    auto engine = std::make_unique<AmpEngine>();
    AmpParams p;
    engine->setParams(p);
    engine->prepare(48000.0);
    std::vector<float> h(24000), in(512), l(512), r(512);
    for (size_t i = 0; i < h.size(); ++i) h[i] = static_cast<float>(std::exp(-static_cast<double>(i) / 3000.0) * std::sin(0.3 * static_cast<double>(i * i % 977)));
    engine->setUserIr(h.data(), static_cast<int>(h.size()));
    auto probe = std::make_unique<ckt::AmpProbe>();
    engine->setProbe(probe.get());
    long total = 0, at = 0;
    int blocks = 0;
    auto run = [&](const char* what, int count) {
        g_allocs = 0;
        for (int b = 0; b < count; ++b, ++blocks) {
            for (float& v : in) v = static_cast<float>(0.3 * std::sin(0.0288 * static_cast<double>(at++)));
            probe->look(blocks / 50 % 2, blocks % ckt::kNumAmpParts);   // with the page "Inside the Amp" open
            g_watch = true;
            engine->setParams(p);
            engine->process(in.data(), l.data(), r.data(), 512);
            g_watch = false;
        }
        if (g_allocs) std::printf("   %s: %ld allocations on the audio thread\n", what, g_allocs);
        total += g_allocs;
    };
    // every preset, then every parameter from one end to the other with everything switched on
    for (int i = 0; i < kNumPresets; ++i) { applyPreset(p, i); run(kPresets[i].name, 30); }
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) if (kParamInfo[i].type == PType::Toggle) p[i] = 1.0f;
    p[kTunerOn] = 0.0f;
    run("everything on", 30);
    for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
        if (i == kTrebleOn) {   // other eight pedals, those before were the first eight
            setPedalOrder(p, { kPedalTreble, kPedalRadio, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalBoost, kPedalVibe, kPedalEcho });
            run("everything on, with the boosters", 30);
        }
        if (i == kBreakerOn) {
            setPedalOrder(p, { kPedalTreble, kPedalWah, kPedalBoost, kPedalOctave, kPedalScreamer, kPedalBreaker, kPedalVibe, kPedalEcho });
            run("everything on, with the breaker and the octave", 30);
        }
        const float old = p[i];
        if (kParamInfo[i].type == PType::Enum)
            for (int k = 0; k < kParamInfo[i].numLabels; ++k) { p[i] = static_cast<float>(k); run(kParamInfo[i].name, 30); }
        else
            for (float v : { kParamInfo[i].min, kParamInfo[i].max }) { p[i] = v; run(kParamInfo[i].name, 4); }
        p[i] = old;
    }
    std::printf("real time: %d blocks, all presets and parameters, %ld allocations on the audio thread: %s\n", blocks, total, total ? "FAIL" : "ok");
    return total ? 1 : 0;
}

int main(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    const long count = argc > 2 ? std::atol(argv[2]) : 0;
    int rc = 2;
    if (what == "files") rc = testFiles(count > 0 ? count : 16000);
    else if (what == "settings") rc = testSettings(count > 0 ? count : 150);
    else if (what == "threads") rc = testThreads();
    else if (what == "realtime") rc = testRealtime();
    else std::fprintf(stderr, "usage: %s files|settings [count] | threads | realtime\n", argv[0]);
    if (rc < 2) std::printf("%s\n", rc ? "FAILED" : "ALL OK");
    return rc;
}
