// Bluesglow - sound fingerprint of all factory presets
//
// Renders the same synthetic guitar phrase through every preset and compares the result with
// the stored reference (tests/fingerprint.txt). Any change of the sound shows up here, also
// one that no other test looks for. A change that is wanted gets a new reference.
//
//   fingerprint_test tests/fingerprint.txt              compare (tolerance for other compilers)
//   fingerprint_test tests/fingerprint.txt --exact      every sample has to be identical
//   fingerprint_test tests/fingerprint.txt --write      store the current sound as the reference
//
// The fingerprint of a preset: the level in 9 bands and 4 sections of the phrase for left and
// right, and a hash over all samples.
#include "AmpEngine.hpp"
#include "Presets.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace bf;

static constexpr double kFs = 48000.0;
static constexpr int kSections = 4, kBands = 9, kValues = 2 * kSections * kBands;
static constexpr double kFloorDb = -90.0;     // levels below count as silence
static constexpr double kToleranceDb = 0.1;   // rounding differs between compilers and processors

// plucked strings: two single notes, a bend and a chord, 0.75 s each
static std::vector<float> makePhrase()
{
    std::vector<float> out(static_cast<size_t>(3.0 * kFs), 0.0f);
    uint32_t seed = 7;
    auto noise = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 9) / 4194304.0 - 1.0; };
    auto pluck = [&](double start, double f, double level, double seconds) {
        std::vector<double> line(static_cast<size_t>(kFs / f));
        for (double& v : line) v = noise();
        double last = 0.0;
        size_t k = 0;
        const size_t from = static_cast<size_t>(start * kFs), n = static_cast<size_t>(seconds * kFs);
        for (size_t i = 0; i < n && from + i < out.size(); ++i) {
            const double x = line[k];
            line[k] = 0.996 * (0.5 * x + 0.5 * last);
            last = x;
            k = (k + 1) % line.size();
            const double fade = i > n - 480 ? static_cast<double>(n - i) / 480.0 : 1.0;
            out[from + i] += static_cast<float>(level * fade * x);
        }
    };
    pluck(0.00, 110.00, 0.20, 0.70);
    pluck(0.75, 329.63, 0.18, 0.70);
    pluck(1.50, 659.26, 0.30, 0.70);
    for (double f : { 82.41, 123.47, 164.81, 207.65, 246.94 }) pluck(2.25, f, 0.09, 0.75);
    return out;
}

struct Fingerprint { uint64_t hash = 14695981039346656037ull; double db[kValues] {}; };

static Fingerprint analyse(const std::vector<float>& l, const std::vector<float>& r)
{
    Fingerprint f;
    for (const std::vector<float>* c : { &l, &r })
        for (float v : *c) {
            uint32_t u; std::memcpy(&u, &v, 4);
            for (int i = 0; i < 4; ++i) f.hash = (f.hash ^ ((u >> (8 * i)) & 255u)) * 1099511628211ull;
        }
    int k = 0;
    for (const std::vector<float>* c : { &l, &r })
        for (int b = 0; b < kBands; ++b) {
            // octave band 62.5 Hz .. 16 kHz: two band-pass filters in series
            const double w = 2.0 * kPi * 62.5 * std::pow(2.0, b) / kFs, alpha = std::sin(w) / (2.0 * 1.4), a0 = 1.0 + alpha;
            const double b0 = alpha / a0, a1 = -2.0 * std::cos(w) / a0, a2 = (1.0 - alpha) / a0;
            double z[2][2] {}, sum[kSections] {};
            const size_t n = c->size();
            for (size_t i = 0; i < n; ++i) {
                double x = (*c)[i];
                for (auto& s : z) {
                    const double y = b0 * x + s[0];
                    s[0] = s[1] - a1 * y;
                    s[1] = -b0 * x - a2 * y;
                    x = y;
                }
                sum[i * kSections / n] += x * x;
            }
            for (double s : sum) f.db[k++] = std::max(kFloorDb, 10.0 * std::log10(s * kSections / static_cast<double>(n) + 1e-20));
        }
    return f;
}

static bool readReference(const char* path, std::vector<std::string>& names, std::vector<Fingerprint>& prints)
{
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    char line[2048];
    while (std::fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        char* tab = std::strchr(line, '\t');
        if (!tab) continue;
        Fingerprint p;
        char* at = tab + 1;
        p.hash = std::strtoull(at, &at, 16);
        for (double& v : p.db) v = std::strtod(at, &at);
        names.emplace_back(line, tab);
        prints.push_back(p);
    }
    std::fclose(f);
    return true;
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "usage: %s fingerprint.txt [--exact | --write]\n", argv[0]); return 2; }
    bool write = false, exact = false;
    for (int i = 2; i < argc; ++i) {
        write |= std::strcmp(argv[i], "--write") == 0;
        exact |= std::strcmp(argv[i], "--exact") == 0;
    }

    const std::vector<float> in = makePhrase();
    const int count = kNumPresets;
    std::vector<Fingerprint> now(static_cast<size_t>(count));
    ckt::prebuildTables();
    std::atomic<int> next { 0 };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back([&]() {
            auto engine = std::make_unique<AmpEngine>();
            engine->setHelper(false);   // one thread per preset is enough, the sound is the same
            std::vector<float> l(in.size()), r(in.size());
            for (int i; (i = next++) < count;) {
                AmpParams p;
                applyPreset(p, i);
                engine->setParams(p);
                engine->prepare(kFs);
                engine->setTempo(120.0);
                for (size_t at = 0; at < in.size(); at += 256)
                    engine->process(in.data() + at, l.data() + at, r.data() + at, static_cast<int>(std::min<size_t>(256, in.size() - at)));
                now[static_cast<size_t>(i)] = analyse(l, r);
            }
        });
    for (std::thread& t : pool) t.join();

    if (write) {
        std::FILE* f = std::fopen(argv[1], "wb");
        if (!f) { std::fprintf(stderr, "cannot write %s\n", argv[1]); return 1; }
        std::fprintf(f, "# Sound fingerprint of the factory presets, written by fingerprint_test --write\n"
                        "# preset, hash of all samples, level in dB: left then right, 9 octave bands from 62.5 Hz, 4 sections each\n");
        for (int i = 0; i < count; ++i) {
            const Fingerprint& p = now[static_cast<size_t>(i)];
            std::fprintf(f, "%s\t%016llx", kPresets[i].name, static_cast<unsigned long long>(p.hash));
            for (double v : p.db) std::fprintf(f, " %.2f", v);
            std::fprintf(f, "\n");
        }
        std::fclose(f);
        std::printf("wrote %d fingerprints to %s\n", count, argv[1]);
        return 0;
    }

    std::vector<std::string> names;
    std::vector<Fingerprint> ref;
    if (!readReference(argv[1], names, ref)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    int changed = 0, identical = 0;
    double worst = 0.0;
    if (static_cast<int>(ref.size()) != count) {
        std::printf("%zu fingerprints in the reference, %d from the plugin\n", ref.size(), count);
        ++changed;
    }
    for (size_t i = 0; i < std::min(ref.size(), now.size()); ++i) {
        double most = 0.0;
        for (int k = 0; k < kValues; ++k) most = std::max(most, std::fabs(now[i].db[k] - ref[i].db[k]));
        const bool same = now[i].hash == ref[i].hash, name = names[i] == kPresets[i].name;
        identical += same;
        worst = std::max(worst, most);
        if (!(most <= kToleranceDb) || !name || (exact && !same)) {
            ++changed;
            std::printf("   %-36s differs by up to %.2f dB%s%s\n", kPresets[i].name, most, name ? "" : ", reference: ", name ? "" : names[i].c_str());
        }
    }
    std::printf("%d fingerprints: %d identical to the last bit, largest deviation %.3f dB (limit %.2f)\n%s\n", count, identical,
                worst, kToleranceDb, changed ? "FAILED" : "ALL OK");
    return changed ? 1 : 0;
}
