// Bluesglow – offline tests: distortion/level sweeps, preset level matching,
// stability, automation stress, tuner accuracy, user IR loading, CPU benchmark
// and optional WAV rendering.
//
//   ./bluesglow_test            run all checks
//   ./bluesglow_test --part 0/4 run a quarter of the checks (0/4 .. 3/4 in
//                               parallel: tests/run-tests.sh), without the benchmark
//   ./bluesglow_test --cpu      only the CPU benchmark
//   ./bluesglow_test in.wav     additionally render in.wav through all presets
#include "AmpEngine.hpp"
#include "ImpulseResponse.hpp"
#include "PresetList.hpp"
#include "Presets.hpp"
#include "CompareSlots.hpp"
#include "UserPresets.hpp"
#include "UserSettings.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <complex>

using namespace bf;

static AmpEngine g_eng;   // large object, keep off the stack

static void render(const AmpParams& p, const std::vector<float>& in, double fs,
                   std::vector<float>& outL, std::vector<float>& outR)
{
    g_eng.prepare(fs);
    g_eng.setParams(p);
    outL.assign(in.size(), 0.0f);
    outR.assign(in.size(), 0.0f);
    for (size_t i = 0; i < in.size(); i += 256) {
        const int n = static_cast<int>(std::min<size_t>(256, in.size() - i));
        g_eng.process(in.data() + i, outL.data() + i, outR.data() + i, n);
    }
}

static double goertzelMag(const float* x, int n, double f, double fs)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1));   // Hann
        re += x[i] * w * std::cos(2 * kPi * f * i / fs);
        im -= x[i] * w * std::sin(2 * kPi * f * i / fs);
    }
    return std::sqrt(re * re + im * im);
}

struct Measure { double thd, peakDb; };

// sine test with all time based effects and the cabinet off
static Measure measure(AmpParams p, double amp, double seconds = 1.0, double f0 = 220.0, double fs = 48000.0)
{
    const int n = static_cast<int>(fs * seconds);
    std::vector<float> in(n), l, r;
    for (int i = 0; i < n; ++i) in[i] = static_cast<float>(amp * std::sin(2 * kPi * f0 * i / fs));
    p[kCabinet] = 0; p[kSpring] = 0; p[kDelayOn] = 0; p[kVerbOn] = 0; p[kTremDepth] = 0;
    render(p, in, fs, l, r);
    const int start = n / 2, len = n / 2;
    double peak = 0;
    for (int i = start; i < n; ++i) peak = std::max(peak, (double)std::fabs(l[i]));
    const double h1 = goertzelMag(l.data() + start, len, f0, fs);
    double hs = 0;
    for (int k = 2; k <= 10; ++k) { const double h = goertzelMag(l.data() + start, len, f0 * k, fs); hs += h * h; }
    return { 100.0 * std::sqrt(hs) / h1, 20 * std::log10(peak + 1e-12) };
}

// Karplus-Strong "guitar DI": chord strums + single notes, peaks at `peak`
static std::vector<float> makeGuitar(double fs, double peak)
{
    std::vector<float> out(static_cast<size_t>(fs * 8), 0.0f);
    uint32_t seed = 7;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 9) / 4194304.0 - 1.0; };
    auto pluck = [&](double t0, double f, double a, double dur) {
        const int n = static_cast<int>(fs / f);
        std::vector<double> buf(n);
        for (auto& b : buf) b = rnd();
        for (int k = 1; k < n; ++k) buf[k] = 0.5 * (buf[k] + buf[k - 1]);
        const size_t s = static_cast<size_t>(t0 * fs), L = static_cast<size_t>(dur * fs);
        size_t idx = 0;
        for (size_t i = 0; i < L && s + i < out.size(); ++i) {
            const double v = buf[idx];
            buf[idx] = 0.4985 * (v + buf[(idx + 1) % n]);
            out[s + i] += static_cast<float>(a * v * std::min(1.0, i / 30.0));
            idx = (idx + 1) % n;
        }
    };
    auto midi = [](int m) { return 440.0 * std::pow(2.0, (m - 69) / 12.0); };
    const int chord[] = { 40, 47, 50, 56, 59, 64 };
    for (double t : { 0.0, 1.0, 2.0 })
        for (int j = 0; j < 6; ++j) pluck(t + j * 0.012, midi(chord[j]), 0.1, 1.4);
    const int lick[] = { 67, 69, 71, 74, 76, 74, 71, 69, 67, 64 };
    for (int i = 0; i < 10; ++i) pluck(3.2 + i * 0.3, midi(lick[i]), 0.22, 0.9);
    pluck(6.3, midi(76), 0.28, 1.7);
    double pk = 0;
    for (float v : out) pk = std::max(pk, (double)std::fabs(v));
    for (auto& v : out) v = static_cast<float>(v * peak / pk);
    return out;
}

static double rmsDb(const std::vector<float>& x)
{
    double s = 0;
    for (float v : x) s += v * v;
    return 10 * std::log10(s / x.size() + 1e-20);
}

// ---- WAV output (32-bit float mono) ------------------------------------------
static void writeWav(const std::string& path, const std::vector<float>& d, double fs)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t sr = static_cast<uint32_t>(fs), dataSz = static_cast<uint32_t>(d.size() * 4), riff = 36 + dataSz;
    const uint16_t fmt = 3, ch = 1, bits = 32, align = 4;
    const uint32_t byteRate = sr * 4, fmtSz = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmtSz, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f);
    std::fwrite(&sr, 4, 1, f); std::fwrite(&byteRate, 4, 1, f); std::fwrite(&align, 2, 1, f);
    std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&dataSz, 4, 1, f);
    std::fwrite(d.data(), 4, d.size(), f);
    std::fclose(f);
}

// most Newton iterations per sample in a buffer of 64, per amp model (6.1: 19, 14, 22, 14; in Eco 27, 20, 32, 21)
static constexpr double kLoadLimit[kNumAmps] = { 15.0, 11.5, 17.5, 12.5, 21.0, 17.0, 17.0, 14.5 }, kLoadLimitEco[kNumAmps] = { 14.0, 10.0, 14.5, 11.5, 18.5, 15.0, 15.0, 13.5 };

int main(int argc, char** argv)
{
    int failures = 0;
    int part = 0, parts = 1, sectionNo = 0;
    const bool cpuOnly = argc > 1 && std::strcmp(argv[1], "--cpu") == 0;
    const bool partial = argc > 2 && std::strcmp(argv[1], "--part") == 0;
    if (partial && (std::sscanf(argv[2], "%d/%d", &part, &parts) != 2 || parts < 1 || part < 0 || part >= parts)) {
        std::printf("usage: --part k/n\n");
        return 2;
    }
    auto mine = [&](int i) { return !cpuOnly && i % parts == part; };   // work item i of a loop
    auto section = [&]() { return mine(sectionNo++); };                 // a whole section
    const double amp = dbToGain(-15.0);   // typical DI peak level of an audio interface

    const int numModels = static_cast<int>(sizeof(kAmpLabels) / sizeof(kAmpLabels[0]));
    for (int model = 0; model < numModels; ++model) {
        if (!mine(model)) continue;
        std::printf("== %s: gain sweep (sine 220 Hz, %.0f dBFS peak in, cab/fx off)\n", kAmpLabels[model], -15.0);
        std::printf("   gain:");
        for (int g = 1; g <= 10; ++g) std::printf("  %5d", g);
        std::printf("\n   THD%%:");
        std::vector<Measure> ms;
        for (int g = 1; g <= 10; ++g) {
            AmpParams p; p[kAmpModel] = model; p[kGain] = g;
            ms.push_back(measure(p, amp));
            std::printf("  %5.1f", ms.back().thd);
        }
        std::printf("\n   peak:");
        for (auto& m : ms) std::printf("  %5.1f", m.peakDb);
        std::printf("\n");
    }

    if (section()) {
        std::printf("\n== Pedals into Blackface gain 4 (THD %%)\n");
        AmpParams p; p[kGain] = 4;
        std::printf("   none            %6.1f\n", measure(p, amp).thd);
        AmpParams t = p; t[kTsOn] = 1;
        std::printf("   Green Screamer  %6.1f\n", measure(t, amp).thd);
        AmpParams bb = p; bb[kBreakerOn] = bb[kOrderBreaker] = 1;
        std::printf("   Velvet Breaker  %6.1f\n", measure(bb, amp).thd);
        AmpParams u = p; u[kOctaveOn] = u[kOrderOctave] = 1;
        std::printf("   Octave Fuzz     %6.1f\n", measure(u, amp).thd);
        AmpParams bo = p; bo[kBoostOn] = 1;
        std::printf("   Pure Boost      %6.1f\n", measure(bo, amp).thd);
        AmpParams h = p; h[kHorseOn] = 1;
        std::printf("   Golden Blend    %6.1f\n", measure(h, amp).thd);
        AmpParams c = p; c[kCompOn] = 1;
        std::printf("   Compressor      %6.1f\n", measure(c, amp).thd);
        AmpParams fz = p; fz[kFuzzOn] = 1;
        std::printf("   Fuzz            %6.1f\n", measure(fz, amp).thd);
        AmpParams w = p; w[kWahOn] = 1;
        std::printf("   Wah (manual)    %6.1f\n", measure(w, amp).thd);
        AmpParams v = p; v[kVibeOn] = 1;
        std::printf("   Vibe            %6.1f\n", measure(v, amp).thd);
        AmpParams ec = p; ec[kEchoOn] = 1;
        std::printf("   Bucket Echo     %6.1f\n", measure(ec, amp).thd);
        AmpParams tr = p; tr[kTrebleOn] = 1; tr[kOrderTreble] = 1;
        std::printf("   London Treble   %6.1f\n", measure(tr, amp).thd);
        AmpParams ra = p; ra[kRadioOn] = 1; ra[kOrderRadio] = 1;
        std::printf("   Radio Boost     %6.1f\n", measure(ra, amp).thd);
    }

    std::printf("\n== Presets with a plucked guitar signal (%.0f dBFS peak in)\n", -15.0);
    const std::vector<float> guitar = makeGuitar(48000.0, amp);
    for (int i = 0; i < kNumPresets; ++i) {
        if (!mine(i)) continue;
        std::vector<float> l, r;
        const AmpParams p = factorySettings(i);
        render(p, guitar, 48000.0, l, r);
        double pk = 0;
        for (size_t k = 0; k < l.size(); ++k) pk = std::max(pk, (double)std::max(std::fabs(l[k]), std::fabs(r[k])));
        const Measure m = measure(p, amp, 0.5);
        const double rms = 10 * std::log10(0.5 * (std::pow(10.0, 0.1 * rmsDb(l)) + std::pow(10.0, 0.1 * rmsDb(r))));
        std::printf("   %-34s rms %6.1f dBFS  peak %6.1f dBFS  THD %5.1f%%\n", kPresets[i].name, rms,
                    20 * std::log10(pk + 1e-12), m.thd);
        // all presets are levelled to the same loudness
        if (std::fabs(rms + 19.1) > 1.0) { std::printf("   ^ level MISMATCH (%.2f dBFS, -19.1 +- 1 expected) FAIL\n", rms); ++failures; }
        if (pk > 1.5) { std::printf("   ^ too loud FAIL\n"); ++failures; }
    }

    // with INTERFACE set the amps get the real voltage of the guitar, here 0.7 V peak, a single
    // coil struck hard. The clean presets must not run into full scale then (see realTrim)
    if (!cpuOnly) std::printf("\n== Presets with the real voltage of a guitar (INTERFACE set)\n");
    double softest = 99, loudest = -99, hottest = 0;
    std::string hotName = "-";
    for (int i = 0; i < kNumPresets; ++i) {
        if (!mine(i)) continue;
        AmpParams p;
        p[kInterface] = 12;
        applyPreset(p, i);
        std::vector<float> x(guitar.begin(), guitar.begin() + 48000 * 6), l, r;
        for (float& v : x) v *= static_cast<float>(0.7 / fullScaleVolts(p[kInterface]) / amp);
        render(p, x, 48000.0, l, r);
        double pk = 0;
        for (size_t k = 0; k < l.size(); ++k) pk = std::max(pk, (double)std::max(std::fabs(l[k]), std::fabs(r[k])));
        const double rms = 10 * std::log10(0.5 * (std::pow(10.0, 0.1 * rmsDb(l)) + std::pow(10.0, 0.1 * rmsDb(r))));
        softest = std::min(softest, rms); loudest = std::max(loudest, rms);
        if (pk > hottest) { hottest = pk; hotName = kPresets[i].name; }
        if (pk > 0.95 || std::fabs(rms + 17.5) > 4.0) {
            std::printf("   %-34s rms %6.1f dBFS  peak %5.2f FAIL\n", kPresets[i].name, rms, pk);
            ++failures;
        }
    }
    if (!cpuOnly) std::printf("   rms %.1f .. %.1f dBFS, highest peak %.2f (%s)\n", softest, loudest, hottest, hotName.c_str());

    // Whoever plays in front of the loudspeakers closes a loop: from there over the open strings back into the
    // pickup. It howls as soon as the gain on this way is larger than the loss through the air, as with a real amp.
    // The most sensitive settings of a real ODS reach full output with about -62 dBFS (12 dBu); a preset may
    // go beyond that by as much as a pedal in front of it adds, no further. In gain for soft signals: 67 dB
    if (!cpuOnly) {
        std::printf("\n== Gain for soft signals (what makes open strings howl)\n");
        constexpr int kPeriod = 4800, kTones = 60, kSettle = 4 * kPeriod, kPeriods = 6;   // tones from 100 Hz on, 100 Hz apart
        std::vector<float> tones(kSettle + kPeriods * kPeriod);
        for (size_t k = 0; k < tones.size(); ++k) {
            double v = 0;
            for (int q = 1; q <= kTones; ++q) v += std::sin(2 * kPi * (100.0 * q * static_cast<double>(k % kPeriod) / 48000.0 + 0.5 * q * q / kTones));
            tones[k] = static_cast<float>(v * 1e-6);   // -120 dBFS each
        }
        double most = -99;
        std::string mostName = "-";
        for (int i = 0; i < kNumPresets; ++i) {
            if (!mine(i)) continue;
            AmpParams p;
            p[kInterface] = 12;
            applyPreset(p, i);
            for (const int off : { kDelayOn, kVerbOn, kEchoOn, kVibeOn, kDoublerOn, kSpring }) p[off] = 0;   // they repeat, they do not amplify
            p[kGate] = -90;
            std::vector<float> l, r;
            render(p, tones, 48000.0, l, r);
            std::vector<double> one(kPeriod, 0.0);
            for (size_t k = kSettle; k < l.size(); ++k) one[k % kPeriod] += 0.5 * (l[k] + r[k]) / kPeriods;
            double gain = -99, at = 0;
            for (int q = 1; q <= kTones; ++q) {
                double re = 0, im = 0;
                for (int k = 0; k < kPeriod; ++k) { const double w = 2 * kPi * 100.0 * q * k / 48000.0; re += one[k] * std::cos(w); im += one[k] * std::sin(w); }
                const double g = 20 * std::log10(2 * std::sqrt(re * re + im * im) / kPeriod / 1e-6 + 1e-12);
                if (g > gain) { gain = g; at = 100.0 * q; }
            }
            if (gain > most) { most = gain; mostName = kPresets[i].name; }
            if (gain > 67.0) { std::printf("   %-34s %5.1f dB at %.0f Hz FAIL\n", kPresets[i].name, gain, at); ++failures; }
        }
        std::printf("   the most: %.1f dB (%s)\n", most, mostName.c_str());
    }

    // ---- silence: noise floor of every preset, independent of the host's buffer size
    if (!cpuOnly) {
        std::printf("\n== Noise floor (no input) and buffer size\n");
        const int N = 48000 * 2;
        std::vector<float> in(N, 0.0f), l(N), r(N);
        auto renderBs = [&](const AmpParams& p, int bs) {
            g_eng.prepare(48000.0);
            g_eng.setParams(p);
            for (int i = 0; i < N; i += bs)
                g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(bs, N - i));
            double s = 0;
            for (int i = 48000; i < N; ++i) s += l[i] * l[i];
            return 10 * std::log10(s / (N - 48000) + 1e-30);
        };
        double worst = -300;
        const char* worstName = "";
        for (int i = 0; i < kNumPresets; ++i) {
            if (!mine(i)) continue;
            const double a = renderBs(factorySettings(i), 64);
            if (a > worst) { worst = a; worstName = kPresets[i].name; }
        }
        bool ok = worst < -70.0;   // hum of the circuit models (no input): a real amp's, not more
        std::printf("   loudest noise floor %.1f dBFS (%s) %s\n", worst, worstName, ok ? "ok" : "FAIL");
        if (!ok) ++failures;

        // the output must not depend on how the host splits its buffers: the
        // same samples, bit for bit, for every preset. As the
        // presets are rendered one after another, this also checks that
        // prepare() leaves nothing of the previous sound behind
        const int M = 24000;   // 0.5 s: two notes
        std::vector<float> gin(guitar.begin(), guitar.begin() + M), ref(M), out(M), rr(M);
        auto renderWith = [&](AmpEngine& e, const AmpParams& p, int bs, std::vector<float>& o) {
            e.setParams(p);   // prepare() builds for these settings
            e.prepare(48000.0);
            e.setParams(p);
            for (int i = 0; i < M; i += bs)
                e.process(gin.data() + i, o.data() + i, rr.data() + i, std::min(bs, M - i));
        };
        auto renderSig = [&](const AmpParams& p, int bs, std::vector<float>& o) { renderWith(g_eng, p, bs, o); };
        std::string memory;   // presets that sound different after another one was played
        double worstDiff = 0;
        const char* diffName = "";
        int diffBs = 0;
        for (int i = 0; i <= kNumPresets + 2; ++i) {
            if (!mine(i)) continue;
            AmpParams p = factorySettings(i < kNumPresets ? i : 0);
            if (i == kNumPresets) {   // and dual amp + transpose + doubler + the 6.0 pedals
                p[kAmpBOn] = 1; p[kAmpBModel] = 2; p[kPitchOn] = 1; p[kPitchShift] = -2; p[kDoublerOn] = 1;
                p[kBoostOn] = 1; p[kBoostFat] = 1; p[kTsOn] = 1; p[kBreakerOn] = 1; p[kEchoOn] = 1; p[kSpeakerDrive] = 7;
                p[kOrderFuzz] = kOnShelf; p[kOrderBreaker] = 5;
            } else if (i == kNumPresets + 1) {   // the Steel in both places
                p[kAmpModel] = 4; p[kAmpBOn] = 1; p[kAmpBModel] = 4; p[kAmpBGain] = 7; p[kLowFilter] = 4; p[kHighFilter] = 1;
            } else if (i == kNumPresets + 2) {   // the Carbon with everything on, next to the Tweed
                p[kAmpModel] = 5; p[kGain] = 7; p[kMidSwitch] = p[kDeepSwitch] = 1; p[kSpring] = 3; p[kSpringSend] = 9; p[kSpeakerDrive] = 5;
                p[kSpringTank] = 2;
                p[kAmpBOn] = 1; p[kAmpBModel] = 1; p[kAmpBGain] = 8;
            }
            renderSig(p, 64, ref);
            {
                const auto fresh = std::make_unique<AmpEngine>();
                renderWith(*fresh, p, 64, out);
                if (std::memcmp(out.data(), ref.data(), sizeof(float) * static_cast<size_t>(M)) != 0) memory += " " + std::to_string(i);
            }
            for (int bs : { 1, 48, 100, 512 }) {
                renderSig(p, bs, out);
                double d = 0;
                for (int k = 0; k < M; ++k) d = std::max(d, (double)std::fabs(out[k] - ref[k]));
                if (d > worstDiff) { worstDiff = d; diffName = i < kNumPresets ? kPresets[i].name : (i == kNumPresets ? "dual amp" : i == kNumPresets + 1 ? "dual Steel" : "Carbon and Tweed"); diffBs = bs; }
            }
        }
        ok = worstDiff < 1e-7;
        if (worstDiff > 0)
            std::printf("   buffer size 1/48/100/512 vs 64: max difference %.1e (%s, %d) %s\n", worstDiff, diffName, diffBs,
                        ok ? "ok" : "FAIL");
        else
            std::printf("   buffer size 1/48/100/512 vs 64: identical for all presets ok\n");
        if (!ok) ++failures;
        std::printf("   after another preset the same as in a new plugin: %s\n", memory.empty() ? "ok" : ("FAIL, preset" + memory).c_str());
        if (!memory.empty()) ++failures;
    }

    // ---- clicks: knob jumps and preset changes with no input
    if (!cpuOnly) {
        std::printf("\n== Clicks (no input)\n");
        const int N = 48000;
        std::vector<float> in(N, 0.0f), l(N), r(N);
        auto peakAfter = [&](const AmpParams& a, const AmpParams& b) {
            g_eng.prepare(48000.0);
            g_eng.setParams(a);
            for (int i = 0; i < N; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            g_eng.setParams(b);
            for (int i = 0; i < N; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            double pk = 0;
            for (float v : l) pk = std::max(pk, (double)std::fabs(v));
            return 20 * std::log10(pk + 1e-12);
        };
        bool ok = true;
        AmpParams a, b;
        for (int m = 0; m < numModels; ++m) {
            if (!mine(m)) continue;
            a = AmpParams(); a[kAmpModel] = static_cast<float>(m); b = a; b[kTubeAge] = 3.0f;
            const double t = peakAfter(a, b);
            std::printf("   %-12s Tube Age 0 -> 3        peak %6.1f dBFS\n", kAmpLabels[m], t);
            ok &= t < -60.0;
        }
        // every continuous control jumped to its maximum, each model at a high gain
        {
            const int Q = 48000 / 5;
            double worstK = -300;
            std::string worstKName;
            for (int m = 0; m < numModels; ++m) {
                for (int id = 0; id < static_cast<int>(kNumInputParams); ++id) {
                    const PType ty = kParamInfo[id].type;
                    if ((ty != PType::Knob && ty != PType::Value) || id == kInput || id == kOutput || isLegacyParam(id)
                        || !mine(id + m))
                        continue;
                    a = AmpParams(); a[kAmpModel] = static_cast<float>(m); a[kGain] = m == 2 ? 8.0f : 7.0f;
                    if (id == kBoostGain) a[kBoostOn] = 1;
                    if (id == kDoublerTime) a[kDoublerOn] = 1;
                    if (id == kEchoTime || id == kEchoRepeats || id == kEchoMix) a[kEchoOn] = 1;
                    if (id == kTrebleBoost) a[kTrebleOn] = a[kOrderTreble] = 1;
                    if (id >= int(kRadioInput) && id <= int(kRadioOutput)) a[kRadioOn] = a[kOrderRadio] = 1;
                    if (id >= int(kBreakerGain) && id <= int(kBreakerVolume)) a[kBreakerOn] = a[kOrderBreaker] = 1;
                    if (id == kOctaveFuzz || id == kOctaveVolume) a[kOctaveOn] = a[kOrderOctave] = 1;
                    if (id == kGain) a[kGain] = kParamInfo[id].def;
                    b = a; b[id] = kParamInfo[id].max;
                    if (b[id] == a[id]) continue;
                    g_eng.setParams(a);
                    g_eng.prepare(48000.0);
                    g_eng.setParams(a);
                    for (int i = 0; i < Q; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
                    g_eng.setParams(b);
                    double pk = 0;
                    for (int i = 0; i < 2 * Q; i += 64) {
                        g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
                        for (int k = i; k < i + 64; ++k) pk = std::max(pk, (double)std::fabs(l[k]));
                    }
                    const double d = 20 * std::log10(pk + 1e-12);
                    if (d > worstK) { worstK = d; worstKName = std::string(kAmpLabels[m]) + " " + kParamInfo[id].name; }
                }
            }
            std::printf("   every control 0 -> max (high gain): loudest %6.1f dBFS (%s)\n", worstK, worstKName.c_str());
            ok &= worstK < -50.0;
        }
        const bool rest = section();
        double t = -300;
        if (rest) {
        a = AmpParams(); a[kAmpModel] = 2; a[kGain] = 5.0f; b = a; b[kGain] = 5.2f;
        t = peakAfter(a, b);
        std::printf("   Gold ODS     Gain 5.0 -> 5.2 (OD on) peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); a[kAmpModel] = 4; a[kGain] = 7; a[kLowFilter] = a[kHighFilter] = 0; b = a; b[kLowFilter] = b[kHighFilter] = 5;
        t = peakAfter(a, b);
        std::printf("   Steel '79    both filters 1 -> 6     peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); b = a; b[kFuzzOn] = 1;
        t = peakAfter(a, b);
        std::printf("   Round Fuzz   switched on            peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); a[kOrderTreble] = 1; b = a; b[kTrebleOn] = 1; b[kTrebleBoost] = 10; b[kTrebleRange] = 2;
        t = peakAfter(a, b);
        std::printf("   London Treble switched on, BOOST 10 peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); a[kOrderRadio] = 1; b = a; b[kRadioOn] = 1; b[kRadioInput] = b[kRadioOutput] = 10;
        t = peakAfter(a, b);
        std::printf("   Radio Boost  switched on at +28 dB  peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); b = a; b[kBoostOn] = 1; b[kBoostGain] = 10; b[kBoostFat] = 1;
        t = peakAfter(a, b);
        std::printf("   Pure Boost   switched on at 10, FAT peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); a[kOrderBreaker] = 1; b = a; b[kBreakerOn] = 1; b[kBreakerGain] = b[kBreakerVolume] = 10;
        t = peakAfter(a, b);
        std::printf("   Velvet Breaker switched on, GAIN 10 peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        a = AmpParams(); a[kOrderOctave] = 1; b = a; b[kOctaveOn] = 1; b[kOctaveFuzz] = b[kOctaveVolume] = 10;
        t = peakAfter(a, b);
        std::printf("   Octave Fuzz  switched on, FUZZ 10   peak %6.1f dBFS\n", t);
        ok &= t < -60.0;
        }
        if (section()) {
        double worst = -300;
        const char* worstName = "";
        g_eng.prepare(48000.0);
        g_eng.setParams(factorySettings(0));
        for (int i = 0; i < N; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
        for (int k = 1; k < kNumPresets; ++k) {
            g_eng.setParams(factorySettings(k));
            for (int i = 0; i < N; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            double pk = 0;
            for (float v : l) pk = std::max(pk, (double)std::fabs(v));
            const double d = 20 * std::log10(pk + 1e-12);
            if (d > worst) { worst = d; worstName = kPresets[k].name; }
        }
        std::printf("   preset changes (all in a row): loudest %.1f dBFS (%s)\n", worst, worstName);
        ok &= worst < -45.0;
        }
        std::printf("   %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- clicks: switches and jumping knobs while a note sounds. A low sine has
    // nothing above 5 kHz as long as the amp stays clean: what shows up there
    // around the switching moment is the click
    if (!cpuOnly) {
        const int N = 48000 * 2, at = 57600;
        std::vector<float> in(N), l(N), r(N);
        for (int i = 0; i < N; ++i) in[i] = static_cast<float>(0.02 * std::sin(2 * kPi * 110.0 * i / 48000.0));
        struct Case { const char* name; int id; float a, b; std::vector<std::pair<int, float>> with; };
        const std::vector<std::pair<int, float>> eqs = { { kEq80, 9.0f }, { kEq800, -9.0f }, { kEq6k, 9.0f } };
        const std::vector<std::pair<int, float>> eqOn = { { kEqOn, 1.0f } }, echo = { { kDelayOn, 1.0f }, { kDelayMix, 6.0f } };
        const std::vector<Case> cases = {
            { "EQ on", kEqOn, 0, 1, eqs },                   { "EQ off", kEqOn, 1, 0, eqs },
            { "EQ 80 Hz -12 -> +12", kEq80, -12, 12, eqOn }, { "EQ 6 kHz -12 -> +12", kEq6k, -12, 12, eqOn },
            { "Bright on", kBright, 0, 1, {} },              { "Bright off", kBright, 1, 0, {} },
            { "Bright on (Brit)", kBright, 0, 1, { { kAmpModel, 3.0f } } },
            { "Mid on (Carbon)", kMidSwitch, 0, 1, { { kAmpModel, 5.0f } } }, { "Mid off (Carbon)", kMidSwitch, 1, 0, { { kAmpModel, 5.0f } } },
            { "Deep on (Carbon)", kDeepSwitch, 0, 1, { { kAmpModel, 5.0f } } }, { "Deep off (Carbon)", kDeepSwitch, 1, 0, { { kAmpModel, 5.0f } } },
            { "Contour 10 -> 0 (Carbon)", kPresence, 10, 0, { { kAmpModel, 5.0f } } },
            { "Spring send 0 -> 10", kSpringSend, 0, 10, { { kSpring, 6.0f } } }, { "Spring send 10 -> 0", kSpringSend, 10, 0, { { kSpring, 6.0f } } },
            { "Springs 2 long -> short", kSpringTank, 0, 2, { { kSpring, 6.0f } } }, { "Springs 3 long -> 2 long", kSpringTank, 1, 0, { { kSpring, 6.0f } } },
            { "Mic position 0 -> 10", kMicPosition, 0, 10, {} }, { "Mic distance 0 -> 10", kMicDistance, 0, 10, {} },
            { "Ping-Pong on", kDelayPingPong, 0, 1, echo },  { "Ping-Pong off", kDelayPingPong, 1, 0, echo },
            { "Cabinet", kCabinet, 1, 3, {} },               { "Cabinet, with room", kCabinet, 3, 7, { { kRoom, 5.0f } } },
            { "Mic type", kMicType, 0, 1, {} },
            { "Quality ECO", kQuality, 0, 2, {} },           { "Amp", kAmpModel, 0, 1, {} },
            { "Reverb on", kVerbOn, 0, 1, { { kVerbMix, 6.0f } } }, { "Tuner (mute)", kTunerOn, 0, 1, { { kTunerMute, 1.0f } } },
            { "Reverb off", kVerbOn, 1, 0, { { kVerbMix, 6.0f } } },
            { "Delay on", kDelayOn, 0, 1, { { kDelayMix, 6.0f } } }, { "Delay off", kDelayOn, 1, 0, { { kDelayMix, 6.0f } } },
            { "Spring reverb 0 -> 8", kSpring, 0, 8, {} },   { "Spring reverb 8 -> 0", kSpring, 8, 0, {} },
            { "Mic 2 on", kMic2On, 0, 1, {} },               { "Mic 2 off", kMic2On, 1, 0, {} },
            { "Mic 2 on, panned", kMic2On, 0, 1, { { kMicPan, -10.0f }, { kMic2Pan, 10.0f } } },
            { "Mic 2 type", kMic2Type, 1, 0, { { kMic2On, 1.0f } } },
            { "Mic 2 position 0 -> 10", kMic2Position, 0, 10, { { kMic2On, 1.0f } } },
            { "Mic 2 level -24 -> 6", kMic2Level, -24, 6, { { kMic2On, 1.0f } } },
            { "Mic 2 pan -10 -> 10", kMic2Pan, -10, 10, { { kMic2On, 1.0f } } },
            { "Mic level 6 -> -24", kMicLevel, 6, -24, {} }, { "Mic pan 0 -> -10", kMicPan, 0, -10, {} },
            { "Room 0 -> 10", kRoom, 0, 10, { { kRoomSize, 2.0f } } }, { "Room 10 -> 0", kRoom, 10, 0, { { kRoomSize, 2.0f } } },
            { "Room large -> small", kRoomSize, 2, 0, { { kRoom, 8.0f } } }, { "Room small -> large", kRoomSize, 0, 2, { { kRoom, 8.0f } } },
            { "Cabinet with room", kCabinet, 1, 3, { { kRoom, 8.0f } } },
            { "Amp A level -12 -> 12", kAmpALevel, -12, 12, { { kAmpBOn, 1.0f }, { kAmpBModel, 0.0f }, { kAmpBGain, 2.0f } } },
        };
        double worst = -300;
        const char* worstName = "";
        int count = 0;
        for (size_t c = 0; c < cases.size(); ++c) {
            if (!mine(static_cast<int>(c))) continue;
            AmpParams p;
            p[kSpring] = 0; p[kMicDistance] = 0;
            for (const auto& w : cases[c].with) p[w.first] = w.second;
            p[cases[c].id] = cases[c].a;
            g_eng.setParams(p);
            g_eng.prepare(48000.0);
            for (int i = 0; i < N; i += 64) {
                if (i == at) { p[cases[c].id] = cases[c].b; g_eng.setParams(p); }
                g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            }
            Biquad hp[4];
            for (auto& b : hp) b.setHighpass(48000.0, 5000.0, 0.707);
            double pk = 0;   // up to the end: a delay repeats a click later
            for (int i = 0; i < N; ++i) {
                double x = l[i];
                for (auto& b : hp) x = b.process(x);
                if (i >= at) pk = std::max(pk, std::fabs(x));
            }
            const double d = 20 * std::log10(pk + 1e-12);
            ++count;
            if (d > worst) { worst = d; worstName = cases[c].name; }
            if (d > -60.0) { std::printf("   %s while a note sounds: click %.1f dBFS FAIL\n", cases[c].name, d); ++failures; }
        }
        std::printf("\n== Clicks while a note sounds: %d controls, loudest %.1f dBFS above 5 kHz (%s)\n", count, worst, worstName);
    }

    // the same for every control there is: it jumps from one end to the other and
    // back. Whatever a new control does wrong shows up here without a test of its own
    if (!cpuOnly) {
        const int N = 60032, at = 24000;
        std::vector<float> in(N), l(N), r(N);
        for (int i = 0; i < N; ++i) in[i] = static_cast<float>(0.02 * std::sin(2 * kPi * 110.0 * i / 48000.0));
        // loudest sample above 5 kHz from a to b
        auto above = [&](int a, int b) {
            double most = 0;
            for (const std::vector<float>* x : { &l, &r }) {
                Biquad hp[4];
                for (auto& q : hp) q.setHighpass(48000.0, 5000.0, 0.707);
                for (int i = 0; i < b; ++i) {
                    double y = (*x)[i];
                    for (auto& q : hp) y = q.process(y);
                    if (i >= a) most = std::max(most, std::fabs(y));
                }
            }
            return 20 * std::log10(most + 1e-12);
        };
        struct Needs { int first, last, on; };   // controls that only do something while this is switched on
        const Needs needs[] = {
            { kTsDrive, kTsLevel, kTsOn }, { kCompSustain, kCompBlend, kCompOn },
            { kHorseGain, kHorseOutput, kHorseOn }, { kDelayTime, kDelayPingPong, kDelayOn }, { kVerbType, kVerbTone, kVerbOn },
            { kEq80, kEq6k, kEqOn }, { kWahMode, kWahReso, kWahOn }, { kFuzzFuzz, kFuzzBias, kFuzzOn }, { kVibeSpeed, kVibeMode, kVibeOn },
            { kPitchShift, kPitchMix, kPitchOn }, { kDoublerTime, kDoublerTime, kDoublerOn }, { kAmpBModel, kAmpBSpread, kAmpBOn },
            { kAmpALevel, kAmpBLevel, kAmpBOn }, { kGuitarPickup, kGuitarVolume, kGuitarOn }, { kBoostGain, kBoostPos, kBoostOn },
            { kEchoTime, kEchoMix, kEchoOn }, { kMic2Type, kMic2Pan, kMic2On }, { kTunerMute, kTunerMute, kTunerOn },
            { kTrebleBoost, kTrebleRange, kTrebleOn }, { kRadioInput, kRadioOutput, kRadioOn },
            { kBreakerGain, kBreakerVolume, kBreakerOn }, { kOctaveFuzz, kOctaveSwitch, kOctaveOn } };   // the size of the room: below
        double worst = -300;
        std::string worstName = "-";
        int count = 0, item = 0;
        std::vector<std::pair<int, int>> controls;   // control, amp
        for (int id = 0; id < static_cast<int>(kNumInputParams); ++id)
            if (!isLegacyParam(id)) controls.push_back({ id, id == kLowFilter || id == kHighFilter ? 4 : (id == kMidSwitch || id == kDeepSwitch ? 5 : 0) });
        for (int m = 1; m < numModels; ++m) controls.push_back({ kGain, m });
        for (const auto& [id, model] : controls) {
            for (int down = 0; down < 2; ++down) {
                if (!mine(item++)) continue;
                const ParamInfo& info = kParamInfo[id];
                AmpParams p;
                p[kSpring] = 0; p[kMicDistance] = 0; p[kGain] = 3; p[kOutput] = -6; p[kDelayMix] = 6;
                for (const Needs& n : needs) if (id >= n.first && id <= n.last) p[n.on] = 1;
                if (id == kTsTone || id == kTsLevel) p[kTsDrive] = 1;                 // these stay clean, so that a click is not hidden
                if (id >= int(kTrebleOn) && id <= int(kRadioOutput)) p[kOrderTreble] = p[kOrderRadio] = 1;   // from the shelf onto the board
                if (id >= int(kBreakerOn) && id <= int(kOctaveSwitch)) p[kOrderBreaker] = p[kOrderOctave] = 1;
                if (id == kBreakerTone || id == kBreakerVolume) p[kBreakerGain] = 1;
                if (id == kOctaveVolume) p[kOctaveFuzz] = 1;
                if (id == kSpringSend || id == kSpringTank) p[kSpring] = 6;
                if (id == kRoomSize) p[kRoom] = 8;
                p[kAmpModel] = static_cast<float>(model);
                p[id] = down ? info.max : info.min;
                g_eng.setParams(p);
                g_eng.prepare(48000.0);
                for (int i = 0; i < N; i += 64) {
                    if (i == at) { p[id] = down ? info.min : info.max; g_eng.setParams(p); }
                    g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(64, N - i));
                }
                const double d = above(at, at + 24000), rest = std::max(above(14400, at - 64), above(at + 26400, N));
                ++count;
                if (d <= rest + 6.0) continue;   // not louder than the note itself with this setting
                const std::string name = std::string(kAmpLabels[model]) + " " + info.name + (down ? " max -> min" : " min -> max");
                if (d > worst) { worst = d; worstName = name; }
                if (d > -60.0) { std::printf("   %s while a note sounds: click %.1f dBFS FAIL\n", name.c_str(), d); ++failures; }
            }
        }
        std::printf("   every control from end to end: %d jumps, loudest click %.1f dBFS above 5 kHz (%s)\n", count, worst, worstName.c_str());
    }

    // ---- turning BIAS of the Round Fuzz slowly: no louder than at rest anywhere on the way
    if (section()) {
        const double fs = 192000.0;
        auto peak = [&](double from, double to) {
            double most = 0;
            for (double level : { 0.05, 0.2, 0.5 }) {
                Fuzz f;
                f.prepare(fs);
                f.set(0.3, 0.5, from, 0);
                f.reset();
                for (int i = 0; i < 288000; ++i) {
                    const double t = i / fs;
                    if (i % 128 == 0) f.set(0.3, 0.5, from + (to - from) * clamp((t - 0.5) / 0.5, 0.0, 1.0), 128);
                    const double y = f.process(level * std::exp(-0.5 * t) * std::sin(2 * kPi * 82.4 * t));
                    if (t > 0.1) most = std::max(most, std::fabs(y));
                }
            }
            return most;
        };
        double rest = 0;
        for (double b : { 0.2, 0.35, 0.5, 0.65, 0.8 }) rest = std::max(rest, peak(b, b));
        const double up = peak(0.2, 0.8), down = peak(0.8, 0.2);
        const bool ok = up < 1.1 * rest && down < 1.1 * rest;
        std::printf("   Round Fuzz, BIAS turned slowly: peak %.2f up, %.2f down, %.2f at rest %s\n", up, down, rest, ok ? "ok" : "CLICK");
        if (!ok) ++failures;

        // how it answers: a dying note is cut off with BIAS at 0, and the volume pot of the guitar cleans it up
        auto play = [&](double level, double bias, double volume, double& thd) {
            Fuzz f;
            f.prepare(fs);
            f.setSource(PedalSource::guitar(0, 3.0, volume));
            f.set(0.7, 0.5, bias, 0);
            f.reset();
            // what the pot leaves of the signal: GuitarInput does that in front of the fuzz
            GuitarInput g;
            g.prepare(fs);
            g.set(0, 3.0, volume, GuitarInput::kRefLoad);
            std::vector<float> y;
            const int warm = 96000, n = 19200;   // 22 periods of 220 Hz
            for (int i = 0; i < warm + n; ++i) {
                const double v = f.process(g.process(level * std::sin(2 * kPi * 220.0 * i / fs)));
                if (i >= warm) y.push_back(static_cast<float>(v));
            }
            const double h1 = goertzelMag(y.data(), n, 220.0, fs);
            double hs = 0;
            for (int k = 2; k <= 10; ++k) { const double h = goertzelMag(y.data(), n, 220.0 * k, fs); hs += h * h; }
            thd = 100 * std::sqrt(hs) / h1;
            return 20 * std::log10(h1 / (0.5 * n));
        };
        double thd[4];
        const double fall5 = play(0.1, 0.5, 1.0, thd[0]) - play(0.005, 0.5, 1.0, thd[1]);
        const double fall0 = play(0.1, 0.0, 1.0, thd[2]) - play(0.005, 0.0, 1.0, thd[2]);
        play(0.1, 0.5, 0.6, thd[3]);
        const bool good = fall0 > fall5 + 10.0 && thd[3] < 0.5 * thd[0];
        std::printf("   Round Fuzz, note 26 dB down: %.1f dB quieter with BIAS 5, %.1f dB with BIAS 0; guitar volume 10 -> 6: THD %.0f -> %.0f %% %s\n",
                    fall5, fall0, thd[0], thd[3], good ? "ok" : "FAIL");
        if (!good) ++failures;
    }

    // ---- delay synced to the host: the first echo comes on the beat at every tempo.
    // A note that is longer than the delay line is halved until it fits
    if (section()) {
        std::printf("\n== Delay sync\n");
        bool ok = true;
        struct Case { const char* note; int sync; double bpm, ms; };
        const Case cases[] = { { "1/2", 1, 120, 1000 }, { "1/2", 1, 60, 2000 }, { "1/2", 1, 50, 2400 }, { "1/2", 1, 40, 1500 }, { "1/2", 1, 21, 60000.0 / 21 / 2 },
                               { "1/4", 2, 90, 60000.0 / 90 }, { "1/4", 2, 25, 2400 }, { "1/8 dotted", 3, 100, 450 }, { "1/8", 4, 100, 300 },
                               { "1/4 triplet", 5, 100, 400 }, { "1/16", 6, 60, 250 } };
        const int N = 48000 * 4, at = 24000;
        std::vector<float> in(N, 0.0f), l(N), r(N);
        for (int i = 0; i < 240; ++i) in[at + i] = static_cast<float>(0.1 * std::sin(2 * kPi * 600.0 * i / 48000.0) * std::sin(kPi * i / 240.0));
        for (const Case& c : cases) {
            AmpParams p;
            p[kSpring] = 0; p[kGain] = 3; p[kDelayOn] = 1; p[kDelayMix] = 10; p[kDelayFeedback] = 0; p[kDelayMod] = 0;
            p[kDelaySync] = static_cast<float>(c.sync);
            g_eng.setParams(p);
            g_eng.setTempo(c.bpm);
            g_eng.prepare(48000.0);
            for (int i = 0; i < N; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            auto loudest = [&](int a, int b) { return static_cast<int>(std::max_element(l.begin() + a, l.begin() + b, [](float x, float y) { return std::fabs(x) < std::fabs(y); }) - l.begin()); };
            const int first = loudest(at, at + 4800), echo = loudest(at + 9600, N);
            const double ms = (echo - first) / 48.0;
            const bool good = std::fabs(ms - c.ms) < 1.0;
            std::printf("   %-11s at %3.0f BPM: echo after %6.1f ms (%6.1f) %s\n", c.note, c.bpm, ms, c.ms, good ? "ok" : "FAIL");
            ok &= good;
        }
        g_eng.setTempo(120.0);

        // MIX moves equally fast at every sample rate: time until 63 % of the way are done
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
            StereoDelay d;
            d.prepare(fs);
            const auto echo = [&](double mix) { d.set(20.0, 0.0, mix, 0.0, 0.5, false); };
            echo(0.0);
            d.snap();
            double l = 0.0, r = 0.0;
            for (int i = 0; i < static_cast<int>(fs); ++i) d.process(1.0, 1.0, l, r);   // constant input: the output shows MIX
            echo(1.0);
            int n = 0;
            for (l = 1.0; l < 2.0 - std::exp(-1.0) && n < static_cast<int>(fs); ++n) d.process(1.0, 1.0, l, r);
            const double ms = 1000.0 * n / fs;
            const bool good = std::fabs(ms - 41.7) < 0.5;
            std::printf("   MIX at %6.0f Hz: %.1f ms %s\n", fs, ms, good ? "ok" : "FAIL");
            ok &= good;
        }
        if (!ok) ++failures;
    }

    // ---- invalid samples at the input, invalid parameters and a broken
    // impulse response: the plugin recovers by itself
    if (section()) {
        std::printf("\n== Invalid input\n");
        const int N = 48000 * 2;
        std::vector<float> in(guitar.begin(), guitar.begin() + N), l(N), r(N), good(N);
        auto run = [&](const std::vector<float>& x) {
            bool ok = true;
            for (int i = 0; i < N; i += 64) g_eng.process(x.data() + i, l.data() + i, r.data() + i, 64);
            for (int i = 0; i < N; ++i) ok &= std::isfinite(l[i]) && std::isfinite(r[i]) && std::fabs(l[i]) <= 1.0f;
            return ok;
        };
        auto lateRms = [&]() { return rmsDb(std::vector<float>(l.begin() + N / 2, l.end())); };
        AmpParams p = factorySettings(findPreset("Golden Lead"));
        g_eng.setParams(p); g_eng.prepare(48000.0);
        run(in);
        const double ref = lateRms();
        const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
        const std::pair<const char*, float> bad[] = { { "NaN", nan }, { "Inf", inf }, { "1e20", 1e20f }, { "+-1000 square", 1000.0f } };
        for (const auto& b : bad) {
            std::vector<float> x(in);
            for (int i = 0; i < (b.second == 1000.0f ? 4800 : 1); ++i) x[1000 + i] = (i / 50) % 2 ? -b.second : b.second;
            g_eng.setParams(p); g_eng.prepare(48000.0);
            const bool finite = run(x);
            const double d = lateRms() - ref;
            const bool ok = finite && std::fabs(d) < 1.0;
            std::printf("   %-14s sample: output %s, one second later %+.2f dB %s\n", b.first, finite ? "finite" : "NaN/Inf!", d, ok ? "ok" : "FAIL");
            if (!ok) ++failures;
        }
        AmpParams q = p;
        q[kGain] = nan; q[kEq80] = inf;
        g_eng.setParams(p); g_eng.prepare(48000.0); g_eng.setParams(q);
        bool ok = run(in) && std::fabs(lateRms() - ref) < 0.1;
        std::printf("   NaN as a parameter: %s\n", ok ? "ignored ok" : "FAIL");
        if (!ok) ++failures;
        // second line of defence: something inside the engine turns invalid
        p[kCabinet] = Cabinet::kUser;
        const float badIr[4] = { 1.0f, nan, 0.5f, 0.0f };
        g_eng.setUserIr(badIr, 4);
        g_eng.setParams(p); g_eng.prepare(48000.0);
        ok = run(in);
        g_eng.setUserIr(nullptr, 0);
        ok &= run(in);
        const double d = lateRms();
        ok &= d > -40.0;
        std::printf("   broken impulse response, then removed: output finite, %.1f dBFS %s\n", d, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- the smoothing of a control must not depend on the buffer size, and
    // neither may anything else while controls move
    if (section()) {
        std::printf("\n== Moving controls and buffer size\n");
        const int N = 48000, every = 3200;   // a multiple of all buffer sizes below and of the control interval
        std::vector<float> in(guitar.begin(), guitar.begin() + N), l(N), r(N), ref;
        double worst = 0;
        for (int bs : { 64, 1, 16, 50, 100, 400 }) {
            AmpParams p = factorySettings(findPreset("Edge of Breakup"));
            p[kEqOn] = 1; p[kDelayOn] = 1;
            g_eng.setParams(p); g_eng.prepare(48000.0);
            for (int k = 0; k < N; k += every) {
                const bool odd = (k / every) & 1;
                p[kOutput] = odd ? -12.0f : 0.0f; p[kGain] = odd ? 3.0f : 6.0f; p[kBright] = odd; p[kEq800] = odd ? 6.0f : -6.0f;
                p[kDelayPingPong] = odd; p[kTsOn] = odd; p[kMicPosition] = odd ? 8.0f : 1.0f;
                p[kMic2On] = odd; p[kMic2Type] = static_cast<float>((k / every) % 3); p[kMic2Pan] = odd ? -7.0f : 7.0f; p[kMicLevel] = odd ? -6.0f : 0.0f;
                g_eng.setParams(p);
                for (int i = k; i < k + every; i += bs)
                    g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(bs, k + every - i));
            }
            if (ref.empty()) { ref = l; continue; }
            for (int i = 0; i < N; ++i) worst = std::max(worst, (double)std::fabs(l[i] - ref[i]));
        }
        std::printf("   buffer size 1/16/50/100/400 vs 64: max difference %.1e %s\n", worst, worst == 0.0 ? "ok" : "FAIL");
        if (worst != 0.0) ++failures;
    }

    // ---- Dual Amp: whether the second amp runs on the helper thread or not, and
    // whether that thread gets to a job in time, must not be heard
    if (section()) {
        std::printf("\n== Dual Amp on two threads\n");
        const int N = 48000, every = 3200;
        std::vector<float> in(guitar.begin(), guitar.begin() + N), l(N), r(N), refL, refR;
        double worst = 0;
        for (int run = 0; run < 4; ++run) {
            const int bs = run < 2 ? 64 : (run == 2 ? 16 : 400);
            AmpParams p;
            p[kAmpBOn] = 1; p[kAmpBModel] = 2; p[kGain] = 6; p[kAmpBGain] = 7;
            g_eng.setHelper(run > 0);
            g_eng.setParams(p); g_eng.prepare(48000.0);
            for (int k = 0; k < N; k += every) {
                const int s = k / every;   // including the spring tank, another amp B and amp B off and on
                p[kSpring] = s % 2 ? 0.0f : 4.0f; p[kTremDepth] = s % 3 ? 0.0f : 5.0f;
                p[kAmpBModel] = s % 6 > 3 ? 1.0f : 2.0f; p[kAmpBOn] = s == 8 ? 0.0f : 1.0f;
                g_eng.setParams(p);
                for (int i = k; i < k + every; i += bs)
                    g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(bs, k + every - i));
            }
            if (refL.empty()) { refL = l; refR = r; continue; }
            for (int i = 0; i < N; ++i)
                worst = std::max(worst, (double)std::max(std::fabs(l[i] - refL[i]), std::fabs(r[i] - refR[i])));
        }
        g_eng.setHelper(true);
        std::printf("   with and without helper thread, buffer size 64/16/400: max difference %.1e %s\n", worst, worst == 0.0 ? "ok" : "FAIL");
        if (worst != 0.0) ++failures;
    }

    // ---- what the most expensive buffer costs. A host does not care for the mean
    // load: one buffer of 64 samples too late is a click. Counted in Newton iterations
    // per sample, which is the same on every computer
    if (section()) {
        std::printf("\n== Load peaks (Newton iterations per sample, most expensive 64-sample buffer)\n");
        bool ok = true;
        const int N = 24000;
        std::vector<float> noise(N), chord(N);
        uint32_t seed = 3;
        for (int i = 0; i < N; ++i) {
            seed = seed * 1664525u + 1013904223u;
            noise[i] = static_cast<float>(1e-3 * ((seed >> 9) / 4194304.0 - 1.0));   // a noisy guitar, -60 dBFS
            // hard attack after 0.1 s of rest
            chord[i] = noise[i] + (i < 4800 ? 0.0f : static_cast<float>(guitar[i - 4800] * dbToGain(-6.0) / dbToGain(-15.0)));
        }
        std::vector<float> l(N), r(N);
        auto load = [&](const AmpParams& p, const std::vector<float>& x) {
            g_eng.setParams(p); g_eng.prepare(48000.0);
            double most = 0;
            long long before = g_eng.circuit().iterations();
            for (int i = 0; i + 64 <= N; i += 64) {
                g_eng.process(x.data() + i, l.data() + i, r.data() + i, 64);
                const long long now = g_eng.circuit().iterations();
                if (i >= 2400) most = std::max(most, double(now - before) / (64.0 * g_eng.oversamplingFactor()));
                before = now;
            }
            return most;
        };
        for (int j = 0; j < 2 * numModels; ++j) {
            const int m = j / 2, g = j & 1 ? 10 : 5;
            AmpParams p; p[kAmpModel] = m; p[kGain] = g;
            const double a = load(p, chord), n = load(p, noise);
            p[kQuality] = 2;
            const double e = load(p, chord);
            const bool good = a < kLoadLimit[m] && n < a && e < kLoadLimitEco[m];
            std::printf("   %-13s gain %2d: attack %5.1f (limit %.1f), noise alone %5.1f, attack in Eco %5.1f (limit %.1f) %s\n",
                        kAmpLabels[m], g, a, kLoadLimit[m], n, e, kLoadLimitEco[m], good ? "ok" : "FAIL");
            ok &= good;
        }
        if (!ok) ++failures;
    }

    // ---- the solver always finds a solution, however hard the amps are driven. With the tubes from
    // 7.0 it once got lost in one stage and pumped the supply up to billions of volts for good
    if (!cpuOnly) std::printf("\n== Solver: gain and pedals at the end, hot guitar\n");
    {
        const int N = 72000;
        std::vector<float> x(N), l(N), r(N);
        long long lost = 0;
        double low = 1e9, high = -1e9;
        int cases = 0;
        for (int k = 0; k < 6 * numModels; ++k) {
            if (!mine(k)) continue;
            const int model = k / 6, q = k % 3, set = k / 3 % 2;   // with one and with all pedals
            for (int i = 0; i < N; ++i) {
                const double t = (i % 16000) / 48000.0, f = 2.0 * kPi * t * (1.0 + 0.5 * (i / 16000));
                x[i] = static_cast<float>(0.45 * std::exp(-3.0 * t) * (std::sin(98 * f) + 0.6 * std::sin(147 * f) + 0.4 * std::sin(247 * f)));
            }
            AmpParams p;
            p[kAmpModel] = static_cast<float>(model); p[kQuality] = static_cast<float>(q);
            p[kGain] = p[kMaster] = p[kSpeakerDrive] = 10; p[kSpring] = 5; p[kBright] = p[kMidSwitch] = p[kDeepSwitch] = 1;
            p[kTsOn] = 1; p[kTsLevel] = 10;
            if (set > 0) {
                p[kSpringSend] = 10; p[kBias] = 0; p[kBoostOn] = 1; p[kBoostGain] = 10; p[kHorseOn] = 1; p[kHorseOutput] = 10;
                p[kFuzzOn] = 1; p[kFuzzFuzz] = 10; p[kWahOn] = 1; p[kWahMode] = 1;
            }
            g_eng.setParams(p); g_eng.prepare(48000.0); g_eng.setParams(p);
            const long long before = g_eng.circuit().newtonFailures();
            for (int i = 0; i < N; i += 32) {
                g_eng.process(x.data() + i, l.data() + i, r.data() + i, 32);
                for (int node = 0; node < 4; ++node) {
                    low = std::min(low, g_eng.circuit().bPlus(node));
                    high = std::max(high, g_eng.circuit().bPlus(node));
                }
            }
            const long long n = g_eng.circuit().newtonFailures() - before;
            if (n > 0) std::printf("   %s, %s, quality %s: %lld samples without a solution\n", kAmpLabels[model], set ? "all pedals" : "screamer", kQualityLabels[q], n);
            lost += n;
            ++cases;
        }
        if (cases > 0) {
            const bool good = lost == 0 && low > 100.0 && high < 650.0;
            std::printf("   %d cases: %lld samples without a solution, supply voltages %.0f .. %.0f V %s\n", cases, lost, low, high, good ? "ok" : "FAIL");
            if (!good) ++failures;
        }
    }

    // ---- stability: noise bursts, silence, extreme settings, all sample rates, all models
    if (!cpuOnly) std::printf("\n== Stability (all knobs max, every effect on)\n");
    int stabNo = 0;
    const double rates[] = { 44100, 48000, 88200, 96000, 192000 };
    for (double fs : rates) {
        for (int model = 0; model < numModels; ++model) {
            if (!mine(stabNo++)) continue;
            const int n = static_cast<int>(fs * 3);
            std::vector<float> in(n, 0.0f), l, r;
            uint32_t seed = 1;
            for (int i = 0; i < n / 3; ++i) { seed = seed * 1664525u + 1013904223u; in[i] = ((seed >> 9) / 4194304.0f - 1.0f) * 1.5f; }
            AmpParams p;
            for (int k = 0; k < static_cast<int>(kNumInputParams); ++k)
                if (kParamInfo[k].type != PType::Enum && !isOrderParam(k)) p[k] = kParamInfo[k].max;
            if (stabNo / kNumAmps % 2) setPedalOrder(p, { kPedalTreble, kPedalRadio, kPedalFuzz, kPedalWah, kPedalScreamer, kPedalHorse, kPedalBoost, kPedalEcho });
            p[kAmpModel] = model; p[kVerbDecay] = 10; p[kDelayFeedback] = 10; p[kGate] = -90;
            p[kTunerOn] = 0;
            p[kQuality] = (model & 1) ? 1.0f : 0.0f;   // both oversampling qualities
            p[kWahMode] = 1;
            render(p, in, fs, l, r);
            bool ok = true; double peak = 0;
            for (int i = 0; i < n; ++i) {
                if (!std::isfinite(l[i]) || !std::isfinite(r[i])) { ok = false; break; }
                peak = std::max(peak, (double)std::max(std::fabs(l[i]), std::fabs(r[i])));
            }
            const bool good = ok && peak <= 20.0 && peak >= 0.01;
            std::printf("   %6.0f Hz %-14s x%d  %s  peak %5.2f %s\n", fs, kAmpLabels[model], g_eng.oversamplingFactor(),
                        ok ? "finite" : "NaN/Inf!", peak, good ? "ok" : peak < 0.01 ? "silent: FAIL" : "FAIL");
            if (!good) ++failures;
        }
    }

    // ---- automation stress: random parameter changes every block, incl. model/cab/mic/reverb switching
    if (section()) {
        const double fs = 48000;
        g_eng.prepare(fs);
        AmpParams p;
        uint32_t seed = 12345;
        auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
        std::vector<float> in(guitar), l(in.size()), r(in.size());
        bool ok = true; double peak = 0;
        for (size_t i = 0; i < in.size(); i += 64) {
            for (int k = 0; k < 4; ++k) {
                const int id = static_cast<int>(rnd() * kNumInputParams) % kNumInputParams;
                const ParamInfo& pi = kParamInfo[id];
                float v = static_cast<float>(pi.min + rnd() * (pi.max - pi.min));
                if (pi.type == PType::Enum || pi.type == PType::Toggle) v = std::round(v);
                p[id] = v;
            }
            p[kInput] = 0; p[kOutput] = 0;
            g_eng.setParams(p);
            const int n = static_cast<int>(std::min<size_t>(64, in.size() - i));
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, n);
            for (int k = 0; k < n; ++k) {
                ok &= std::isfinite(l[i + k]) && std::isfinite(r[i + k]);
                peak = std::max(peak, (double)std::fabs(l[i + k]));
            }
        }
        std::printf("\n== Automation stress: %s, peak %.2f\n", ok ? "finite" : "NaN/Inf!", peak);
        if (!ok || peak > 20.0) ++failures;
    }

    // ---- sample rate change keeps the sound (re-prepare)
    if (section()) {
        AmpParams p = factorySettings(findPreset("Edge of Breakup"));
        std::vector<float> l, r;
        render(p, guitar, 48000.0, l, r);
        const double a = rmsDb(l);
        g_eng.prepare(96000.0);   // simulate a host switching rates, then back
        render(p, guitar, 48000.0, l, r);
        const double b = rmsDb(l);
        std::printf("\n== Re-prepare: rms %.2f vs %.2f dB -> %s\n", a, b, std::fabs(a - b) < 0.1 ? "ok" : "MISMATCH");
        if (std::fabs(a - b) >= 0.1) ++failures;
    }

    // ---- tuner accuracy (sine and plucked strings, several sample rates)
    if (section()) {
        std::printf("\n== Tuner\n");
        const double notes[] = { 41.203, 82.407, 110.0, 146.832, 196.0, 246.942, 329.628, 440.0, 987.767, 1318.51 };
        for (double fs : { 44100.0, 48000.0, 96000.0 }) {
            double worst = 0.0;
            bool found = true;
            for (double f : notes) {
                for (int kind = 0; kind < 2; ++kind) {
                    const int n = static_cast<int>(fs * 1.2);
                    std::vector<float> in(n), l(n), r(n);
                    if (kind == 0) {
                        for (int i = 0; i < n; ++i) in[i] = static_cast<float>(0.05 * std::sin(2 * kPi * f * i / fs));
                    } else {
                        // harmonically rich string-like tone with a strong 2nd harmonic
                        for (int i = 0; i < n; ++i) {
                            const double t = i / fs, env = std::exp(-1.5 * t);
                            in[i] = static_cast<float>(0.08 * env * (0.6 * std::sin(2 * kPi * f * t) + 0.8 * std::sin(4 * kPi * f * t + 0.3)
                                                       + 0.3 * std::sin(6 * kPi * f * t + 1.1) + 0.2 * std::sin(8 * kPi * f * t)));
                        }
                    }
                    g_eng.prepare(fs);
                    AmpParams p; p[kTunerOn] = 1;
                    g_eng.setParams(p);
                    for (int i = 0; i < n; i += 128) g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(128, n - i));
                    const double got = g_eng.tunerFrequency();
                    if (got <= 0.0) { found = false; std::printf("   %6.0f Hz: no pitch for %.1f Hz\n", fs, f); continue; }
                    const double cents = 1200.0 * std::log2(got / f);
                    worst = std::max(worst, std::fabs(cents));
                    double outPk = 0; for (int i = n / 2; i < n; ++i) outPk = std::max(outPk, (double)std::fabs(l[i]));
                    if (outPk > 1e-6) { std::printf("   output not muted while tuning\n"); ++failures; }
                }
            }
            std::printf("   %6.0f Hz: E1..E6 sine + strings, worst error %.2f cents %s\n", fs, worst,
                        (found && worst < 1.0) ? "ok" : "FAIL");
            if (!found || worst >= 1.0) ++failures;
        }
    }

    // ---- user IR: capture the built-in cabinet as a WAV file, load it back as "User IR"
    // and compare. Checks the WAV reader, the resampler, normalisation and the convolver.
    if (section()) {
        std::printf("\n== User IR\n");
        // own responses are scaled to the mean energy of the first six cabinets, so that nothing jumps. The bright
        // dome of the 1x15 has more energy at the same loudness: it is looked at by itself
        {
            double mean = 0, big = 0;
            int n = 0;
            for (int type = 1; type < Cabinet::kNumTypes; ++type) {
                if (type == Cabinet::kUser) continue;
                Cabinet cab;
                cab.prepare(48000.0);
                cab.setType(type);
                cab.setMic(0, Cabinet::kDynamic, 0.3, 0.0);
                cab.snapMic();
                cab.reset();
                double e = 0, L, R;
                for (int i = 0; i < 9600; ++i) { cab.process(i == 0 ? 1.0 : 0.0, L, R); e += L * L; }
                const double db = 10 * std::log10(e / referenceCabEnergy(48000.0));
                if (type == Cabinet::k1x15) { big = db; continue; }
                mean += db;
                ++n;
            }
            mean /= n;
            const bool good = n == 6 && std::fabs(mean) < 0.3 && std::fabs(big) < 3.0;
            std::printf("   %d cabinets against the energy of own responses: %+.2f dB in the mean, the 1x15 %+.2f dB %s\n", n, mean, big, good ? "ok" : "FAIL");
            if (!good) ++failures;
        }
        for (double irRate : { 48000.0, 44100.0, 96000.0 }) {
            // the built-in cabinet's response at 48 kHz, stored at irRate (band-limited resampling)
            Cabinet cab;
            cab.prepare(48000.0);
            cab.setType(Cabinet::k1x12);
            cab.setMic(0, Cabinet::kDynamic, 0.3, 0.0);
            cab.snapMic();
            cab.reset();
            std::vector<float> ir(static_cast<size_t>(0.2 * 48000.0));
            for (size_t i = 0; i < ir.size(); ++i) {
                double L, R;
                cab.process(i == 0 ? 1.0 : 0.0, L, R);
                ir[i] = static_cast<float>(0.25 * L);   // arbitrary level: the loader normalises
            }
            if (irRate != 48000.0)
                ir = resampleIr(ir, 48000.0, irRate, 1 << 20);
            writeWav("bluesglow_test_ir.wav", ir, irRate);

            std::vector<float> raw; double rawRate = 0; std::string err;
            if (!bf::readWav("bluesglow_test_ir.wav", raw, rawRate, err)) {
                std::printf("   readWav failed: %s\n", err.c_str()); ++failures; continue;
            }
            const std::vector<float> h = prepareIr(raw, rawRate, 48000.0);

            AmpParams p = factorySettings(findPreset("Edge of Breakup"));
            p[kMicType] = 0; p[kMicPosition] = 3; p[kMicDistance] = 0; p[kSpring] = 0;
            p[kCabinet] = Cabinet::k1x12;
            std::vector<float> ref, refR, got, gotR;
            render(p, guitar, 48000.0, ref, refR);
            p[kCabinet] = Cabinet::kUser;
            g_eng.prepare(48000.0);
            g_eng.setUserIr(h.data(), static_cast<int>(h.size()));
            g_eng.setParams(p);
            got.assign(guitar.size(), 0.0f); gotR.assign(guitar.size(), 0.0f);
            for (size_t i = 0; i < guitar.size(); i += 256) {
                const int n = static_cast<int>(std::min<size_t>(256, guitar.size() - i));
                g_eng.process(guitar.data() + i, got.data() + i, gotR.data() + i, n);
            }
            // level, then the rest: best alignment (the loader removes leading silence), at the same level
            const double lvl = rmsDb(got) - rmsDb(ref), back = std::pow(10.0, -0.05 * lvl);
            double best = 1e9;
            for (int lag = -40; lag <= 40; ++lag) {
                double e = 0, s = 0;
                for (size_t i = 48000; i + 48 < guitar.size(); ++i) {
                    const double d = ref[i] - back * got[static_cast<size_t>(static_cast<long>(i) - lag)];
                    e += d * d; s += ref[i] * ref[i];
                }
                best = std::min(best, 10 * std::log10(e / s + 1e-20));
            }
            std::printf("   IR at %6.0f Hz (%zu taps): level %+5.2f dB, residual %6.1f dB %s\n", irRate, h.size(), lvl, best,
                        (std::fabs(lvl) < 1.0 && best < -40.0) ? "ok" : "FAIL");
            if (std::fabs(lvl) >= 1.0 || best >= -40.0) ++failures;
        }
        std::remove("bluesglow_test_ir.wav");

        // partitioned convolution against a direct convolution (lengths around the block size, 1 s)
        {
            static IrConvolver conv;
            uint32_t seed = 11;
            auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 9) / 4194304.0 - 1.0; };
            double worst = -300.0;
            for (int len : { 1, 100, 128, 129, 256, 1000, 4097, 48000 }) {
                std::vector<float> h(len), x(60000);
                for (int i = 0; i < len; ++i) h[i] = static_cast<float>(rnd() * std::exp(-4.0 * i / len));
                for (float& v : x) v = static_cast<float>(rnd());
                conv.install(h.data(), len);
                while (!conv.flip()) {}
                double e = 0, s = 0;
                for (int n = 0; n < static_cast<int>(x.size()); ++n) {
                    const double y = conv.process(x[n]);
                    if (n % 97 == 0 || n > 59000) {   // spot checks of the exact sum
                        double ref = 0;
                        for (int k = 0; k < len && k <= n; ++k) ref += static_cast<double>(h[k]) * x[n - k];
                        e += (y - ref) * (y - ref); s += ref * ref;
                    }
                }
                worst = std::max(worst, 10 * std::log10(e / s + 1e-30));
            }
            std::printf("   partitioned convolution (1 .. 48000 taps, zero latency): error %.1f dB %s\n", worst,
                        worst < -100.0 ? "ok" : "FAIL");
            if (worst >= -100.0) ++failures;
        }

        // PCM formats (16/24/32 bit, stereo, WAVE_FORMAT_EXTENSIBLE) and broken files
        {
            bool ok = true;
            for (int bits : { 16, 24, 32 }) {
                for (int ext = 0; ext < 2; ++ext) {
                    const int ch = 2, frames = 500, bps = bits / 8;
                    std::vector<uint8_t> f;
                    auto put = [&](uint32_t v, int n) { for (int k = 0; k < n; ++k) f.push_back(static_cast<uint8_t>(v >> (8 * k))); };
                    const uint32_t fmtLen = ext ? 40 : 16, dataLen = frames * ch * bps;
                    f.insert(f.end(), { 'R', 'I', 'F', 'F' }); put(4 + 8 + fmtLen + 8 + 6 + 8 + dataLen, 4);
                    f.insert(f.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }); put(fmtLen, 4);
                    put(ext ? 0xFFFE : 1, 2); put(ch, 2); put(44100, 4); put(44100 * ch * bps, 4); put(ch * bps, 2); put(bits, 2);
                    if (ext) { put(22, 2); put(bits, 2); put(3, 4); put(1, 2); for (int k = 0; k < 14; ++k) f.push_back(0); }
                    f.insert(f.end(), { 'L', 'I', 'S', 'T' }); put(6, 4); for (int k = 0; k < 6; ++k) f.push_back('x');   // unknown chunk
                    f.insert(f.end(), { 'd', 'a', 't', 'a' }); put(dataLen, 4);
                    for (int i = 0; i < frames; ++i) {
                        const double v = std::sin(i * 0.05) * 0.9;
                        for (int c = 0; c < ch; ++c) {
                            const double x = c == 0 ? v : -0.5;   // second channel must be ignored
                            const int64_t q = static_cast<int64_t>(std::llround(x * ((1LL << (bits - 1)) - 1)));
                            put(static_cast<uint32_t>(q), bps);
                        }
                    }
                    FILE* fp = std::fopen("bluesglow_test_pcm.wav", "wb");
                    std::fwrite(f.data(), 1, f.size(), fp);
                    std::fclose(fp);
                    std::vector<float> d; double rate = 0; std::string err;
                    const bool r = bf::readWav("bluesglow_test_pcm.wav", d, rate, err);
                    double maxErr = 0;
                    if (r && d.size() == static_cast<size_t>(frames))
                        for (int i = 0; i < frames; ++i) maxErr = std::max(maxErr, std::fabs(d[i] - std::sin(i * 0.05) * 0.9));
                    else
                        maxErr = 1;
                    if (!r || rate != 44100.0 || maxErr > 1e-4) {
                        std::printf("   %d bit%s WAV: read error (%s, max err %g)\n", bits, ext ? " extensible" : "", err.c_str(), maxErr);
                        ok = false;
                    }
                }
            }
            // garbage and truncated files are rejected, never crash
            FILE* fp = std::fopen("bluesglow_test_pcm.wav", "wb");
            static const char broken[] = "RIFF\x10\0\0\0WAVEfmt \x99\x99\x99\x99";   // ends inside the format block
            std::fwrite(broken, 1, sizeof(broken) - 1, fp);
            std::fclose(fp);
            std::vector<float> d; double rate = 0; std::string err;
            if (bf::readWav("bluesglow_test_pcm.wav", d, rate, err)) ok = false;
            if (bf::readWav("/nonexistent/file.wav", d, rate, err)) ok = false;
            // the message in the interface: usable or not, and why
            const std::vector<float> silence(500, 0.0f), click { 0.0f, 1.0f, -0.5f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
            err.clear();
            ok &= !checkIr("bluesglow_test_pcm.wav", 48000.0, err) && !err.empty();
            writeWav("bluesglow_test_pcm.wav", silence, 48000.0);
            err.clear();
            ok &= !checkIr("bluesglow_test_pcm.wav", 48000.0, err) && !err.empty();
            writeWav("bluesglow_test_pcm.wav", click, 48000.0);
            ok &= checkIr("bluesglow_test_pcm.wav", 48000.0, err) && checkIr("bluesglow_test_pcm.wav", 44100.0, err);
            std::remove("bluesglow_test_pcm.wav");
            err.clear();
            ok &= !checkIr("bluesglow_test_pcm.wav", 48000.0, err) && !err.empty();
            std::printf("   WAV reader (16/24/32 bit PCM, extensible, broken files): %s\n", ok ? "ok" : "FAIL");
            if (!ok) ++failures;
        }

        // loading while playing must not click: largest sample step stays in the normal range
        {
            g_eng.prepare(48000.0);
            AmpParams p; p[kCabinet] = Cabinet::kUser;
            g_eng.setParams(p);
            std::vector<float> h1(1500), h2(900);
            for (size_t i = 0; i < h1.size(); ++i) h1[i] = static_cast<float>(std::exp(-double(i) / 200.0) * std::sin(double(i) * 0.3));
            for (size_t i = 0; i < h2.size(); ++i) h2[i] = static_cast<float>(std::exp(-double(i) / 90.0) * std::cos(double(i) * 0.11));
            const std::vector<float> a = prepareIr(h1, 48000.0, 48000.0), b = prepareIr(h2, 48000.0, 48000.0);
            std::vector<float> l(guitar.size()), r(guitar.size());
            double maxStep = 0, maxStepNormal = 0;
            for (size_t i = 0; i < guitar.size(); i += 64) {
                if (i == 64 * 300) g_eng.setUserIr(a.data(), static_cast<int>(a.size()));
                if (i == 64 * 2200) g_eng.setUserIr(b.data(), static_cast<int>(b.size()));
                if (i == 64 * 4000) g_eng.setUserIr(nullptr, 0);
                const int n = static_cast<int>(std::min<size_t>(64, guitar.size() - i));
                g_eng.process(guitar.data() + i, l.data() + i, r.data() + i, n);
            }
            for (size_t i = 1; i < l.size(); ++i) {
                const double st = std::fabs(l[i] - l[i - 1]);
                const bool nearSwitch = (i > 64 * 300 && i < 64 * 300 + 2000) || (i > 64 * 2200 && i < 64 * 2200 + 2000)
                                     || (i > 64 * 4000 && i < 64 * 4000 + 2000);
                if (nearSwitch) maxStep = std::max(maxStep, st);
                else maxStepNormal = std::max(maxStepNormal, st);
            }
            const bool ok = maxStep <= maxStepNormal * 1.2;
            std::printf("   switching IRs while playing: max step %.3f (elsewhere %.3f) %s\n", maxStep, maxStepNormal, ok ? "ok" : "CLICK");
            if (!ok) ++failures;
        }
    }

    // ---- v5: guitar pickup / cable / volume model
    if (section()) {
        std::printf("\n== Guitar input (pickup, cable, volume)\n");
        bool ok = true;
        // digital filter against the analog ratio H_tgt / H_ref
        auto analog = [](int pick, double cableM, double vol, double load, double f) {
            const PickupValues pu = pickupValues(pick);
            auto D = [&](double a, double c, double rl) {
                const std::complex<double> s(0.0, 2 * kPi * f);
                const double rb = a * pu.pot, rt = (1 - a) * pu.pot;
                const std::complex<double> Y = 1.0 / rb + 1.0 / rl + s * c, Z = pu.r + s * pu.l;
                return (1.0 + rt * Y) * (1.0 + Z * s * pu.cp) + Z * Y;
            };
            const double a = std::max(1e-3, GuitarInput::taper(vol));
            return std::abs(D(1.0, GuitarInput::kRefCableM * GuitarInput::kCablePfPerM * 1e-12, GuitarInput::kRefLoad)
                            / D(a, cableM * GuitarInput::kCablePfPerM * 1e-12, load));
        };
        GuitarInput gi;
        gi.prepare(48000.0);
        double worst = 0;
        for (int pick : { 0, 1 })
            for (double cab : { 0.5, 5.0, 10.0 })
                for (double vol : { 1.0, 0.6 })
                    for (double load : { 1e6, 100e3 }) {
                        gi.set(pick, cab, vol, load);
                        for (double f : { 100.0, 1000.0, 3000.0, 6000.0 })
                            worst = std::max(worst, std::fabs(20 * std::log10(gi.magnitude(f) / analog(pick, cab, vol, load, f))));
                    }
        std::printf("   digital vs analog (up to 6 kHz): worst %.2f dB %s\n", worst, worst < 1.25 ? "ok" : "FAIL");
        ok &= worst < 1.25;
        gi.set(0, 10.0, 1.0, 1e6);
        const double long6 = 20 * std::log10(gi.magnitude(6000.0)), long3 = 20 * std::log10(gi.magnitude(3000.0));
        gi.set(0, 5.0, 0.5, 1e6);
        const double vol1k = 20 * std::log10(gi.magnitude(1000.0)), vol5k = 20 * std::log10(gi.magnitude(5000.0));
        const bool dir = long3 > 2.0 && long6 < -6.0 && vol1k < -10.0 && vol5k < vol1k - 1.0;
        std::printf("   10 m cable: 3 kHz %+.1f dB, 6 kHz %+.1f dB; volume 5: 1 kHz %+.1f dB, 5 kHz %+.1f dB %s\n",
                    long3, long6, vol1k, vol5k, dir ? "ok" : "FAIL");
        ok &= dir;
        // in the engine: at the reference settings the model is the identity
        // (rendered twice: the very first prepare() of an engine settles from
        // a cold supply and differs slightly during the first second)
        std::vector<float> l0, r0, l1, r1;
        AmpParams p;
        g_eng.setParams(p);
        render(p, guitar, 48000.0, l0, r0);
        render(p, guitar, 48000.0, l0, r0);
        AmpParams q = p; q[kGuitarOn] = 1; q[kGuitarCable] = 2; q[kGuitarVolume] = 10;
        g_eng.setParams(q);
        render(q, guitar, 48000.0, l1, r1);
        double d = 0;
        for (size_t i = 0; i < l0.size(); ++i) d = std::max(d, (double)std::fabs(l0[i] - l1[i]));
        std::printf("   on at 2 m / volume 10: max difference to off %.1e %s\n", d, d < 1e-6 ? "ok" : "FAIL");
        ok &= d < 1e-6;
        // a fuzz at the guitar, volume rolled back: finite, quieter, cleaner
        q = p; q[kGuitarOn] = 1; q[kFuzzOn] = 1; q[kGuitarVolume] = 10;
        g_eng.setParams(q);
        render(q, guitar, 48000.0, l1, r1);
        const double full = rmsDb(l1);
        bool fin = true;
        for (float v : l1) fin &= std::isfinite(v);
        q[kGuitarVolume] = 6;
        g_eng.setParams(q);
        render(q, guitar, 48000.0, l1, r1);
        for (float v : l1) fin &= std::isfinite(v);
        const double back = rmsDb(l1);
        std::printf("   fuzz at the guitar: volume 10 %.1f dBFS, volume 6 %.1f dBFS %s\n", full, back, fin && back < full - 1.0 ? "ok" : "FAIL");
        ok &= fin && back < full - 1.0;
        if (!ok) ++failures;
    }

    // ---- v5: transpose, doubler, dual amp
    if (!cpuOnly) {
        std::printf("\n== Transpose / Doubler / Dual amp\n");
        bool ok = true;
        const bool rest = section();
        for (int st : { -12, -5, -2, 3, 7, 12 }) {
            if (!rest) break;
            PitchShifter ps;
            ps.prepare(48000.0);
            ps.setRatio(std::pow(2.0, st / 12.0));
            const int n = 36000;
            std::vector<float> y(n);
            double ein = 0, eout = 0;
            for (int i = 0; i < n; ++i) {
                const double x = 0.5 * std::sin(2 * kPi * 196.0 * i / 48000.0);
                y[i] = static_cast<float>(ps.process(x));
                if (i >= 12000) { ein += x * x; eout += double(y[i]) * y[i]; }
            }
            const double f = 196.0 * std::pow(2.0, st / 12.0);
            const double on = goertzelMag(y.data() + 12000, n - 12000, f, 48000.0);
            const double off1 = goertzelMag(y.data() + 12000, n - 12000, f * 0.94, 48000.0);
            const double off2 = goertzelMag(y.data() + 12000, n - 12000, f * 1.06, 48000.0);
            const double lvl = 10 * std::log10(eout / ein);
            const bool good = on > 20 * std::max(off1, off2) && std::fabs(lvl) < 1.0 && ps.averageDelayMs() < 16.0;
            std::printf("   transpose %+3d st: target %6.1f Hz %s, level %+.2f dB, mean delay %.1f ms\n", st, f,
                        good ? "ok" : "FAIL", lvl, ps.averageDelayMs());
            ok &= good;
        }
        std::vector<float> l0, r0, l1, r1;
        AmpParams p;
        if (rest) {
        g_eng.setParams(p);
        render(p, guitar, 48000.0, l0, r0);
        AmpParams q = p; q[kPitchOn] = 1; q[kPitchShift] = 0;   // 0 semitones: no shifter, no delay
        g_eng.setParams(q);
        render(q, guitar, 48000.0, l1, r1);
        double d = 0;
        for (size_t i = 0; i < l0.size(); ++i) d = std::max(d, (double)std::fabs(l0[i] - l1[i]));
        std::printf("   transpose on at 0 st is bypassed: max difference %.1e %s\n", d, d == 0 ? "ok" : "FAIL");
        ok &= d == 0;
        q = p; q[kDoublerOn] = 1;
        g_eng.setParams(q);
        render(q, guitar, 48000.0, l1, r1);
        double c = 0, a2 = 0, b2 = 0;
        for (size_t i = 4800; i < l1.size(); ++i) { c += l1[i] * r1[i]; a2 += l1[i] * l1[i]; b2 += r1[i] * r1[i]; }
        const double corr = c / std::sqrt(a2 * b2), dl = rmsDb(l1) - rmsDb(l0), dr = rmsDb(r1) - rmsDb(r0);
        const bool dgood = corr < 0.6 && std::fabs(dl) < 1.5 && std::fabs(dr) < 1.5;
        std::printf("   doubler: L/R correlation %.2f, L %+.1f dB, R %+.1f dB %s\n", corr, dl, dr, dgood ? "ok" : "FAIL");
        ok &= dgood;
        }
        const std::vector<float> clip(guitar.begin() + 96000, guitar.begin() + 211200);   // 2.4 s: a chord and the lick
        g_eng.setParams(p);
        render(p, clip, 48000.0, l0, r0);
        // dual amp: blend 0 = amp A alone, blend 10 = amp B alone (same as a single amp of that model)
        for (int mb = 0; mb < numModels; ++mb) {
            if (!mine(mb)) continue;
            AmpParams s1 = p; s1[kAmpModel] = mb;
            std::vector<float> ls, rs;
            g_eng.setParams(s1);   // settle at the right operating point (see render)
            render(s1, clip, 48000.0, ls, rs);
            AmpParams dp = p; dp[kAmpBOn] = 1; dp[kAmpBModel] = mb; dp[kAmpBGain] = p[kGain]; dp[kAmpBSpread] = 0;
            dp[kAmpBBlend] = 0;
            g_eng.setParams(dp);
            render(dp, clip, 48000.0, l1, r1);
            double ea = 0, ra = 0;
            for (size_t i = 4800; i < l1.size(); ++i) { ea += (l1[i] - l0[i]) * (l1[i] - l0[i]); ra += l0[i] * l0[i]; }
            dp[kAmpBBlend] = 10;
            g_eng.setParams(dp);
            render(dp, clip, 48000.0, l1, r1);
            double eb = 0, rb = 0;
            for (size_t i = 4800; i < l1.size(); ++i) { eb += (l1[i] - ls[i]) * (l1[i] - ls[i]); rb += ls[i] * ls[i]; }
            const double da = 10 * std::log10(ea / ra + 1e-30), db = 10 * std::log10(eb / rb + 1e-30);
            std::printf("   dual amp, B = %-13s blend 0 vs amp A: %6.1f dB, blend 10 vs single amp: %6.1f dB %s\n",
                        kAmpLabels[mb], da, db, da < -60 && db < -60 ? "ok" : "FAIL");
            ok &= da < -60 && db < -60;
        }
        if (!ok) ++failures;
    }

    // ---- v6.2: cabinets, two microphones, level of each amp
    if (section()) {
        std::printf("\n== Cabinets and two microphones\n");
        bool ok = true;
        const std::vector<float> clip(guitar.begin(), guitar.begin() + 48000);
        std::vector<float> l, r;
        auto level = [&](const AmpParams& p, double& left, double& right) {
            g_eng.setParams(p);
            render(p, clip, 48000.0, l, r);
            left = rmsDb(l); right = rmsDb(r);
            return 10 * std::log10(0.5 * (std::pow(10.0, 0.1 * left) + std::pow(10.0, 0.1 * right)));
        };
        AmpParams p;
        p[kSpring] = 0;
        double a, b;
        double lo = 99, hi = -99;
        for (int c : { 1, 2, 3, 4, 6, 7, 8 }) {
            AmpParams q = p; q[kCabinet] = static_cast<float>(c);
            const double v = level(q, a, b);
            lo = std::fmin(lo, v); hi = std::fmax(hi, v);
        }
        bool good = hi - lo < 1.5;
        ok &= good;
        std::printf("   the seven cabinets are equally loud within %.1f dB %s\n", hi - lo, good ? "ok" : "FAIL");
        const double one = level(p, a, b);
        double jump = 0;
        for (int type : { 0, 1, 2 })
            for (float pan : { 0.0f, 10.0f }) {
                AmpParams q = p;
                q[kMic2On] = 1; q[kMic2Type] = static_cast<float>(type); q[kMicPan] = -pan; q[kMic2Pan] = pan;
                jump = std::fmax(jump, std::fabs(level(q, a, b) - one));
            }
        good = jump < 1.5;
        ok &= good;
        std::printf("   second mic on: loudness changes by %.1f dB at most %s\n", jump, good ? "ok" : "FAIL");
        AmpParams q = p;
        q[kMicDistance] = 0; q[kMicPan] = -10;
        level(q, a, b);
        good = a - b > 60;
        q[kMicPan] = 10;
        level(q, a, b);
        good &= b - a > 60;
        ok &= good;
        std::printf("   pan: fully left and right %s\n", good ? "ok" : "FAIL");
        // the settings of a mic that is off, and the levels of a single amp, change nothing
        level(p, a, b);
        const std::vector<float> ref = l;
        q = p;
        q[kMic2Type] = 2; q[kMic2Position] = 9; q[kMic2Distance] = 7; q[kMic2Level] = 6; q[kMic2Pan] = -8;
        q[kAmpALevel] = 9; q[kAmpBLevel] = -9;
        level(q, a, b);
        good = l == ref;
        ok &= good;
        std::printf("   mic 2 off, single amp: their settings change nothing %s\n", good ? "ok" : "FAIL");
        // dual amp: the levels act on their own amp
        q = p;
        q[kAmpBOn] = 1; q[kAmpBModel] = 1; q[kAmpBSpread] = 10;
        double a0, b0, a1, b1, a2, b2;
        level(q, a0, b0);
        q[kAmpALevel] = 6; level(q, a1, b1);
        q[kAmpALevel] = 0; q[kAmpBLevel] = -6; level(q, a2, b2);
        good = std::fabs(a1 - a0 - 6) < 0.3 && std::fabs(b1 - b0) < 0.3 && std::fabs(a2 - a0) < 0.3 && std::fabs(b2 - b0 + 6) < 0.3;
        ok &= good;
        std::printf("   dual amp: level A +6 dB: left %+.1f, right %+.1f; level B -6 dB: left %+.1f, right %+.1f %s\n",
                    a1 - a0, b1 - b0, a2 - a0, b2 - b0, good ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- v8: loudspeakers and microphones calculated from physics
    if (section()) {
        std::printf("\n== Calculated loudspeakers and microphones\n");
        using R = CabinetResponses;
        using cplx = std::complex<double>;
        bool ok = true;
        auto check = [&](bool good) { ok &= good; return good ? "ok" : "FAIL"; };
        static SpeakerMics mics;   // large
        const double fs = 48000.0;
        mics.prepare(fs);
        for (int k = 0; k < 2; ++k) { mics.setMic(k, 0, 0.0, 0.0); mics.setHeard(k, true); }

        // power in thirds of an octave of a sampled response, 100 Hz - 8 kHz
        std::vector<double> bands;
        for (double f = 100.0; f < 8200.0; f *= std::pow(2.0, 1.0 / 3.0)) bands.push_back(f);
        auto thirds = [&](const std::vector<double>& h, double rate) {
            std::vector<double> out;
            for (double f : bands) {
                double sum = 0;
                for (int q = 0; q < 9; ++q) {   // nine lines per band
                    const double g = f * std::pow(2.0, (q - 4) / 27.0);
                    cplx z = 0, w = std::polar(1.0, -2 * kPi * g / rate), t = 1;
                    for (double v : h) { z += v * t; t *= w; }
                    sum += std::norm(z) / 9;
                }
                out.push_back(10 * std::log10(sum));
            }
            return out;
        };
        auto response = [&](SpeakerMics& m, int k, int length) {
            m.reset();
            std::vector<double> h(static_cast<size_t>(length));
            for (int i = 0; i < length; ++i) { double o[2]; m.process(i == 0 ? 1.0 : 0.0, o); h[static_cast<size_t>(i)] = o[k]; }
            return h;
        };

        // between the places of the grid: blended against calculated for this very place
        {
            const double df = 20.0;
            const int bins = 500;
            double worst = 0, sum = 0;
            int count = 0;
            for (int c = 0; c < R::kCabs; ++c) {
                const R::Source source(c, df, bins);
                mics.setCabinet(c);
                for (int type = 0; type < 3; ++type) {
                    const R::Microphone capsule(type, fs, df, bins);
                    for (double pos : { 0.3125, 0.6875 }) for (double dist : { 0.0625, 0.1875, 0.3125, 0.4375, 0.5625, 0.6875, 0.8125, 0.9375 }) {
                        std::vector<cplx> p, u;
                        source.field(R::positionMeters(c, pos), R::distanceMeters(dist), p, u);
                        mics.setMic(0, type, pos, dist);
                        const std::vector<double> got = thirds(response(mics, 0, 1200), fs);
                        std::vector<double> want;
                        double mean = 0;
                        for (size_t b = 0; b < bands.size(); ++b) {
                            double e = 0; int n = 0;
                            for (int k = 1; k < bins; ++k)
                                if (std::fabs(std::log2(k * df / bands[b])) < 1.0 / 6.0) { e += std::norm(capsule(k, p[static_cast<size_t>(k)], u[static_cast<size_t>(k)])); ++n; }
                            want.push_back(10 * std::log10(e / n));
                            mean += (got[b] - want[b]) / static_cast<double>(bands.size());
                        }
                        for (size_t b = 0; b < bands.size() && bands[b] < 5500; ++b) {
                            const double d = std::fabs(got[b] - want[b] - mean);
                            worst = std::max(worst, d); sum += d * d; ++count;
                        }
                    }
                }
            }
            const double rms = std::sqrt(sum / count);
            std::printf("   between the grid points: thirds of an octave up to 5 kHz off by %.2f dB rms, %.1f dB at most %s\n", rms, worst, check(rms < 0.6 && worst < 3.0));
        }

        // as loud as intended wherever the microphone is
        {
            double off = 0;
            auto loud = [&](const std::vector<double>& h) {
                double e = 0, w = 0;
                for (double f = 40; f < 16000; f *= 1.03) {   // even steps on a log scale: weight times f
                    cplx z = 0, r = std::polar(1.0, -2 * kPi * f / fs), t = 1;
                    for (double v : h) { z += v * t; t *= r; }
                    e += R::weight(f) * f * std::norm(z); w += R::weight(f) * f;
                }
                return 10 * std::log10(e / w);
            };
            for (int c = 0; c < R::kCabs; ++c) {
                mics.setCabinet(c);
                for (int type = 0; type < 3; ++type)
                    for (double pos : { 0.0, 0.3, 0.7, 1.0 }) {
                        const double dist = 0.5 * pos;
                        mics.setMic(0, type, pos, dist);
                        off = std::max(off, std::fabs(loud(response(mics, 0, 1200)) - R::loudness(c, type, pos)));
                    }
            }
            std::printf("   loudness: off by %.2f dB at most %s\n", off, check(off < 0.5));
        }

        // the same sound at every sample rate
        {
            double worst = 0;
            mics.setCabinet(3); mics.setMic(0, 1, 0.4, 0.3);
            const std::vector<double> ref = thirds(response(mics, 0, 1200), fs);
            for (double rate : { 44100.0, 88200.0, 96000.0, 192000.0 }) {
                static SpeakerMics other;
                other.prepare(rate);
                other.setCabinet(3); other.setMic(0, 1, 0.4, 0.3); other.setHeard(0, true);
                const std::vector<double> got = thirds(response(other, 0, static_cast<int>(0.025 * rate)), rate);
                for (size_t b = 0; b < bands.size(); ++b) worst = std::max(worst, std::fabs(got[b] - ref[b]));
            }
            std::printf("   sample rates 44.1 - 192 kHz: at most %.2f dB apart, 100 Hz - 8 kHz %s\n", worst, check(worst < 0.5));
        }

        // what is known from real microphones in front of real speakers
        {
            auto tilt = [&](const std::vector<double>& t, double lo, double hi) {   // mean level lo .. hi against 400 .. 1000 Hz
                double a = 0, b = 0; int na = 0, nb = 0;
                for (size_t i = 0; i < bands.size(); ++i) {
                    if (bands[i] > 400 && bands[i] < 1000) { b += t[i]; ++nb; }
                    if (bands[i] >= lo && bands[i] <= hi) { a += t[i]; ++na; }
                }
                return a / na - b / nb;
            };
            auto at = [&](int c, int type, double pos, double dist) {
                mics.setCabinet(c); mics.setMic(0, type, pos, dist);
                return thirds(response(mics, 0, 1200), fs);
            };
            double edge = 99, prox = 99, eight = 99;
            for (int c = 0; c < R::kCabs; ++c) {
                double effect[3];
                for (int type = 0; type < 3; ++type) {
                    edge = std::min(edge, tilt(at(c, type, 0.2, 0.24), 2500, 5200) - tilt(at(c, type, 0.9, 0.24), 2500, 5200));   // 4.5 cm away: a real 1x12 has 5.5 dB
                    effect[type] = tilt(at(c, type, 0.3, 0.0), 95, 210) - tilt(at(c, type, 0.3, 1.0), 95, 210);
                    prox = std::min(prox, effect[type]);
                }
                eight = std::min(eight, effect[1] - effect[0]);
            }
            std::printf("   darker at the edge of the cone: by %.1f dB at least (2.5 - 5 kHz) %s\n", edge, check(edge > 3.0));
            std::printf("   proximity effect: %.1f dB more bass at 2 cm than at 60 cm at least, with the ribbon %.1f dB more of it than with the dynamic %s\n", prox, eight, check(prox > 2.0 && eight > 1.0));
        }

        // dynamic microphones in front of real speakers (docs/speaker.md): 2 - 3.2, 4 - 5 and 6.3 - 8 kHz against 400 - 1000 Hz, mean of
        // two models of microphones or of four speakers, at three or four places. The Creamback and the G12-65 were in another
        // cabinet, a 4x12, whose other speakers change the sound up to 900 Hz: against 1 - 1.6 kHz. The places of the Gold are not known
        {
            struct Real { const char* name; int cab; double z; int places; double x[4], tone[4][3], lo = 400, hi = 1000; };
            static const Real real[] = {
                { "1x12 Open Back", 0, 0.045, 4, { 0.020, 0.045, 0.075, 0.100 }, { { -0.9, -4.0, -8.8 }, { -1.2, -5.5, -13.6 }, { -2.4, -6.1, -17.3 }, { -4.4, -11.4, -15.4 } } },
                { "4x10 Tweed", 2, 0.035, 3, { 0.051, 0.064, 0.076 }, { { 0.8, -2.1, -14.4 }, { 0.0, -3.3, -17.1 }, { -1.1, -4.8, -18.1 } } },
                { "4x12 Closed", 5, 0.035, 4, { 0.025, 0.038, 0.051, 0.064 }, { { 1.5, 1.9, -11.6 }, { 0.7, 0.4, -14.5 }, { -0.3, -1.1, -17.2 }, { -1.4, -2.7, -20.0 } } },
                { "2x12 Open Back", 1, 0.050, 1, { 0.045 }, { { 1.5, -0.5, -15.7 } }, 950, 1700 },
                { "1x12 Closed", 3, 0.030, 4, { 0.0127, 0.0254, 0.0381, 0.0508 }, { { 1.5, 3.5, -11.8 }, { 1.1, 3.1, -12.7 }, { 0.5, 2.7, -13.6 }, { -0.1, 2.4, -15.2 } }, 950, 1700 },
                { "2x12 Oval Back", 4, 0.030, 4, { 0.0127, 0.0254, 0.0381, 0.0508 }, { { 3.7, 1.8, -12.4 }, { 3.3, 1.1, -13.2 }, { 2.6, 0.6, -13.8 }, { 1.9, 0.3, -14.5 } }, 950, 1700 },
            };
            for (const Real& c : real) {
                double off = 0, most = 0, mean[3] = {};
                mics.setCabinet(c.cab);
                for (int i = 0; i < c.places; ++i) {
                    mics.setMic(0, 0, c.x[i] / R::design(c.cab).reach, std::log(c.z / 0.02) / std::log(30.0));
                    const std::vector<double> t = thirds(response(mics, 0, 1200), fs);
                    for (int b = 0; b < 3; ++b) {
                        static const double range[3][2] = { { 1900, 3300 }, { 3900, 5200 }, { 6200, 8200 } };
                        double sum = 0, ref = 0; int n = 0, m = 0;
                        for (size_t q = 0; q < bands.size(); ++q) {
                            if (bands[q] > c.lo && bands[q] < c.hi) { ref += t[q]; ++m; }
                            if (bands[q] > range[b][0] && bands[q] < range[b][1]) { sum += t[q]; ++n; }
                        }
                        const double d = sum / n - ref / m - c.tone[i][b];
                        off += d * d / (3 * c.places);
                        mean[b] += d / c.places;
                    }
                }
                for (double d : mean) most = std::max(most, std::fabs(d));
                // 1x12 open, 4x10 and 4x12 up to 9.1 were 5.6, 5.3 and 2.7 dB away, the other three up to 13.1 1.4, 3.5 and 1.8 dB.
                // With a third microphone (M201) in the mean of 1x12 closed, 6.3 - 8 kHz would be 2.7 dB off: docs/speaker.md
                std::printf("   %-14s against the real one: %.1f dB rms, mean of the places %.1f dB at most %s\n",
                            c.name, std::sqrt(off), most, check(std::sqrt(off) < 2.0 && most < 2.2));
            }
        }

        // BODY: 5.5 dB less bass at the left end than at the right one, with every microphone; nothing else changes, and a knob that is turned does not crackle
        {
            Cabinet cab;
            cab.prepare(fs);
            const double notes[] = { 82.4, 1500.0, 4000.0 };
            constexpr int kAll = 3;
            auto levels = [&](int c, int type, double dist, double body, double* out) {
                cab.setType(R::circuitCab(c)); cab.setMic(0, type, 0.35, dist); cab.setMix(1, 0, 0, 0);
                cab.setBody(body); cab.reset(); cab.snapMic();
                cplx z[kAll], r[kAll], t[kAll];
                for (int n = 0; n < kAll; ++n) { z[n] = 0; t[n] = 1; r[n] = std::polar(1.0, -2 * kPi * notes[n] / fs); }
                for (int i = 0; i < 2400; ++i) {
                    double a, b;
                    cab.process(i == 0, a, b);
                    for (int n = 0; n < kAll; ++n) { z[n] += a * t[n]; t[n] *= r[n]; }
                }
                for (int n = 0; n < kAll; ++n) out[n] = 20 * std::log10(std::abs(z[n]));
            };
            double least = 99, most = 0, top = 0;
            for (int c = 0; c < R::kCabs; ++c)
                for (int type = 0; type < 3; ++type)
                    for (double dist : { 0.0, 0.2, 0.5 }) {
                        double full[kAll], lean[kAll];
                        levels(c, type, dist, 1.0, full); levels(c, type, dist, 0.0, lean);
                        least = std::min(least, full[0] - lean[0]); most = std::max(most, full[0] - lean[0]);
                        for (int n = 1; n < kAll; ++n) top = std::max(top, std::fabs(full[n] - lean[n]));
                    }
            std::printf("   BODY: at 0 the bass has %.1f - %.1f dB less at 82 Hz than at 10, above 1.5 kHz %.2f dB %s\n",
                        least, most, top, check(least > 4.5 && most < 7.0 && top < 0.1));

            cab.setMic(0, 0, 0.35, 0.2); cab.reset();
            Biquad hp[6];
            for (auto& q : hp) q.setHighpass(fs, 1000.0, 0.707);
            double peak = 0, tone = 0;
            for (int i = 0; i < 24000; ++i) {
                if (i % 32 == 0) cab.setBody(0.5 + 0.5 * std::cos(2 * kPi * i / 2880.0), 32);
                double y, r;
                cab.process(std::sin(2 * kPi * 110.0 * i / fs), y, r);
                const double low = std::fabs(y);
                for (auto& q : hp) y = q.process(y);
                if (i > 4800) { peak = std::max(peak, std::fabs(y)); tone = std::max(tone, low); }
            }
            const double noise = 20 * std::log10(peak / tone);
            std::printf("   BODY turned from end to end in 30 ms: %.0f dB noise above 1 kHz under a tone %s\n", noise, check(noise < -80));
        }

        // two microphones must not sound hollow. As long as the cone moves as a whole (up to 1.6 kHz)
        // no pair may cancel. Around 2 kHz its centre and its rim move against each other, so there
        // only pairs up to half the way apart are held to that
        {
            double deepest = 99, closer = 99;
            int all = 0, holes = 0;
            for (int c = 0; c < R::kCabs; ++c) {
                mics.setCabinet(c);
                std::vector<std::vector<double>> h;
                for (int n = 0; n < 18; ++n) {   // three types, three positions, 2 and 11 cm
                    mics.setMic(0, n / 6, 0.5 * (n / 2 % 3), 0.5 * (n % 2));
                    h.push_back(response(mics, 0, 1200));
                }
                std::vector<std::vector<double>> one;
                for (const auto& x : h) one.push_back(thirds(x, fs));
                for (size_t a = 0; a < h.size(); ++a)
                    for (size_t b = a + 1; b < h.size(); ++b) {
                        std::vector<double> both(h[a]);
                        for (size_t i = 0; i < both.size(); ++i) both[i] += h[b][i];
                        const std::vector<double> t = thirds(both, fs);
                        for (size_t i = 0; i < bands.size() && bands[i] < 5500; ++i) {
                            const double gain = t[i] - std::max(one[a][i], one[b][i]);
                            ++all;
                            if (gain < -3.0) ++holes;
                            if (bands[i] < 1700) deepest = std::min(deepest, gain);
                            if (bands[i] < 2100 && std::abs(static_cast<int>(a / 2 % 3) - static_cast<int>(b / 2 % 3)) < 2) closer = std::min(closer, gain);
                        }
                    }
            }
            const double share = 100.0 * holes / all;
            std::printf("   two microphones: at worst %+.1f dB against the louder one up to 1.6 kHz, %+.1f dB up to 2 kHz unless centre and edge; up to 5 kHz %.1f %% of the thirds lose more than 3 dB %s\n",
                        deepest, closer, share, check(deepest > -3.0 && closer > -3.0 && share < 2.0));
        }

        // the partitions, a microphone that starts in the middle of a block, and moving ones
        {
            static SpeakerMics a, b;
            for (SpeakerMics* m : { &a, &b }) {
                m->prepare(fs);
                m->setCabinet(1);
                m->setMic(0, 0, 0.2, 0.1); m->setMic(1, 1, 0.7, 0.4);
                m->setHeard(0, true);
                m->reset();
            }
            a.setHeard(1, true);
            uint32_t seed = 5;
            double late = 0, loudest = 0;
            for (int i = 0; i < 6000; ++i) {
                seed = seed * 1664525u + 1013904223u;
                const double x = (seed >> 9) / 4194304.0 - 1.0;
                if (i == 3000 + 37) b.setHeard(1, true);
                double oa[2], ob[2];
                a.process(x, oa); b.process(x, ob);
                if (i >= 3037) { late = std::max(late, std::fabs(oa[1] - ob[1])); loudest = std::max(loudest, std::fabs(oa[1])); }
                late = std::max(late, std::fabs(oa[0] - ob[0]));
            }
            std::printf("   a microphone switched on in the middle of a block is there at once: differs by %.1e of %.1f %s\n", late, loudest, check(late < 1e-5 * loudest));

            // a tone of 700 Hz while both ends of the travel are visited: nothing above 3 kHz
            a.reset();
            Biquad hp[6];
            for (auto& q : hp) q.setHighpass(fs, 3000.0, 0.707);
            double peak = 0, tone = 0;
            for (int i = 0; i < 24000; ++i) {
                if (i % 32 == 0) { const double s = 0.5 - 0.5 * std::cos(2 * kPi * i / 5760.0); a.setMic(0, 0, s, 1.0 - s); }
                double o[2];
                a.process(std::sin(2 * kPi * 700.0 * i / fs), o);
                double y = o[0];
                for (auto& q : hp) y = q.process(y);
                if (i > 2400) { peak = std::max(peak, std::fabs(y)); tone = std::max(tone, std::fabs(o[0])); }
            }
            const double noise = 20 * std::log10(peak / tone);
            std::printf("   a microphone moves from end to end in 60 ms: %.0f dB noise above 3 kHz under a tone %s\n", noise, check(noise < -80));
        }

        if (!ok) ++failures;
    }

    // ---- v8.1: the room around the amp
    if (section()) {
        std::printf("\n== Room\n");
        using R = RoomResponses;
        using cplx = std::complex<double>;
        bool ok = true;
        auto check = [&](bool good) { ok &= good; return good ? "ok" : "FAIL"; };
        const double fs = 48000.0;
        auto octave = [&](const std::vector<float>& h, double f) {   // band-pass of one octave
            Biquad lo[2], hi[2];
            for (Biquad& q : lo) q.setHighpass(fs, f / std::sqrt(2.0), 0.707);
            for (Biquad& q : hi) q.setLowpass(fs, std::min(f * std::sqrt(2.0), 0.45 * fs), 0.707);
            std::vector<double> y(h.begin(), h.end());
            for (double& v : y) { for (Biquad& q : lo) v = q.process(v); for (Biquad& q : hi) v = q.process(v); }
            return y;
        };

        // what a cabinet sends out: an open one little to the sides in the bass, but a lot to the back, a
        // closed one the bass all around and nearly no treble to the back
        {
            const double df = 20.0;
            const int bins = 250;
            auto level = [&](int cab, double angle, double from, double to) {
                const CabinetResponses::Source source(cab, df, bins);
                std::vector<cplx> p;
                source.farField(angle, 0.25, p);
                double e = 0;
                for (int k = static_cast<int>(from / df); k <= static_cast<int>(to / df); ++k) e += std::norm(p[static_cast<size_t>(k)]);
                return 10 * std::log10(e);
            };
            double d[2][4];   // [open, closed]: bass at the side and behind, treble at the side and behind
            for (int c = 0; c < 2; ++c) {
                const int cab = c ? 3 : 0;
                const double bass = level(cab, 0, 80, 200), treble = level(cab, 0, 1500, 4000);
                d[c][0] = level(cab, kPi / 2, 80, 200) - bass; d[c][1] = level(cab, kPi, 80, 200) - bass;
                d[c][2] = level(cab, kPi / 2, 1500, 4000) - treble; d[c][3] = level(cab, kPi, 1500, 4000) - treble;
            }
            const bool good = d[0][0] < -8 && d[0][1] > -3 && d[1][0] > -5 && d[1][1] > -5 && d[0][2] < -10 && d[1][2] < -10 && d[1][3] < d[0][3] - 5 && d[0][3] < -6;
            std::printf("   sound of the cabinets against the front, bass side/back and treble side/back: open %.0f/%.0f, %.0f/%.0f dB, closed %.0f/%.0f, %.0f/%.0f dB %s\n",
                        d[0][0], d[0][1], d[0][2], d[0][3], d[1][0], d[1][1], d[1][2], d[1][3], check(good));
        }

        static RoomMics mics;   // large
        mics.prepare(fs);
        double before[3] = {};
        for (int size = 0; size < kNumRoomSizes; ++size) {
            std::vector<float> h[2];
            R::samples(size == 1 ? R::kUser : size, size, fs, h);   // two cabinets and the user IR
            // fades as fast as the materials say, from the first reflections on
            double worst = 0, mid = 0;
            for (double f : { 250.0, 500.0, 1000.0, 2000.0, 4000.0 }) {
                double t = 0;
                for (int side = 0; side < 2; ++side) {
                    std::vector<double> y = octave(h[side], f);
                    double sum = 0;
                    for (size_t i = y.size(); i-- > 0;) { sum += y[i] * y[i]; y[i] = sum; }
                    size_t a = 0, b = 0;
                    while (y[a] > y[0] * std::pow(10, -0.5)) ++a;
                    while (y[b] > y[0] * std::pow(10, -2.5)) ++b;
                    t += 0.5 * 3.0 * static_cast<double>(b - a) / fs;
                }
                worst = std::max(worst, std::fabs(t / R::reverbTime(R::design(size), f) - 1.0));
                if (f == 1000.0) mid = t;
            }
            const bool longer = size == 0 || mid > 1.3 * before[size - 1];
            before[size] = mid;
            // the images hand over to the noise without a step: energy around that moment, corrected for the decay
            auto energy = [&](double from, double to) {
                double e = 0;
                for (int i = static_cast<int>(from * fs); i < static_cast<int>(to * fs); ++i) e += h[0][static_cast<size_t>(i)] * h[0][static_cast<size_t>(i)] + h[1][static_cast<size_t>(i)] * h[1][static_cast<size_t>(i)];
                return 10 * std::log10(e);
            };
            const double step = energy(0.060, 0.090) - energy(0.020, 0.050) + 60.0 * 0.040 / mid;
            // two microphones hear something different, but in the bass
            double same = 0;
            for (double f : { 500.0, 1000.0, 2000.0, 4000.0 }) {
                const std::vector<double> l = octave(h[0], f), r = octave(h[1], f);
                double lr = 0, ll = 0, rr = 0;
                for (size_t i = 0; i < l.size(); ++i) { lr += l[i] * r[i]; ll += l[i] * l[i]; rr += r[i] * r[i]; }
                same = std::max(same, std::fabs(lr / std::sqrt(ll * rr)));
            }
            std::printf("   %-6s  60 dB in %.2f s (off by %.0f %% at most), step between images and noise %+.1f dB, left and right alike %.2f %s\n",
                        kRoomSizeLabels[size], mid, 100 * worst, step, same, check(worst < 0.2 && longer && std::fabs(step) < 2.5 && same < 0.5));

            // the player: the convolution in blocks gives this response, nothing is missing at its start
            mics.setRoom(size == 1 ? R::kUser : size, size);
            mics.reset();
            const int at = 1000;
            double e = 0, all = 0, lost = 0;
            for (int i = 0; i < 60000; ++i) {
                double y[2], want[2] = {};
                mics.process(i == at || i == at + 777 ? 1.0 : 0.0, y[0], y[1]);
                for (int c = 0; c < 2; ++c) {
                    for (int d : { at, at + 777 })
                        if (i - d >= 128 && i - d < static_cast<int>(h[c].size())) want[c] += h[c][static_cast<size_t>(i - d)];
                    e += (y[c] - want[c]) * (y[c] - want[c]);
                    all += want[c] * want[c];
                }
            }
            for (int i = 0; i < 128; ++i) lost += h[0][static_cast<size_t>(i)] * h[0][static_cast<size_t>(i)];
            std::printf("           convolution off by %.0f dB, cut off at the start %.0f dB %s\n", 10 * std::log10(e / all), 10 * std::log10(lost / all + 1e-30),
                        check(e < 1e-11 * all && lost < 1e-5 * all));
        }
        for (double rate : { 44100.0, 96000.0 }) {   // the first sound needs longer than the player at all rates
            double lost = 0, all = 0;
            for (int size = 0; size < kNumRoomSizes; ++size) {
                std::vector<float> h[2];
                R::samples(4, size, rate, h);
                for (size_t i = 0; i < h[0].size(); ++i) { const double v = h[0][i] * h[0][i]; all += v; if (i < 128) lost += v; }
            }
            std::printf("   %.0f Hz: cut off at the start %.0f dB %s\n", rate, 10 * std::log10(lost / all + 1e-30), check(lost < 1e-5 * all));
        }

        // in the engine: ROOM changes the space, not the loudness. The buffer size of the host does not matter.
        // A few notes would only show what their partials meet in the room: strokes of noise, as broad as a guitar
        // (measured in octaves from 125 Hz: -7 -1 0 -4 -9 -13 -28 dB). Treble gets lost in a room, so it must be no brighter
        double off = 0, wide = 0;
        std::vector<float> strokes(static_cast<size_t>(2.4 * fs));
        {
            uint32_t seed = 4711;
            OnePole hp, lp, lp2;
            hp.setHighpass(fs, 90.0); lp.setLowpass(fs, 700.0); lp2.setLowpass(fs, 1200.0);
            for (size_t i = 0; i < strokes.size(); ++i) {
                seed = seed * 1664525u + 1013904223u;
                const double t = std::fmod(static_cast<double>(i) / fs, 0.6);
                strokes[i] = static_cast<float>(0.25 * std::exp(-4.0 * t) * lp2.process(lp.process(hp.process(static_cast<double>(seed >> 8) / 8388608.0 - 1.0))));
            }
        }
        for (int cab = 1; cab < Cabinet::kNumTypes; ++cab) {
            double reference = 0;
            for (int step = 0; step < 4; ++step) {
                AmpParams q;
                q[kSpring] = 0; q[kGain] = 3; q[kMicDistance] = 0; q[kCabinet] = static_cast<float>(cab); q[kRoom] = step == 3 ? 10.0f : 5.0f * step; q[kRoomSize] = static_cast<float>(cab % 3);
                std::vector<float> l, r;
                render(q, strokes, fs, l, r);
                double e = 0, side = 0;
                Biquad k[4];   // K weighting: as loud as one hears it
                for (int c = 0; c < 2; ++c) { k[c].setHighShelf(fs, 1680.0, 0.7, 4.0); k[2 + c].setHighpass(fs, 38.0, 0.5); }
                for (size_t i = 0; i < l.size(); ++i) {
                    const double x = k[2].process(k[0].process(l[i])), y = k[3].process(k[1].process(r[i]));
                    e += 0.5 * (x * x + y * y);
                    side += 0.5 * (x - y) * (x - y);
                }
                const double db = 10 * std::log10(e);
                if (step == 0) reference = db;
                else off = std::max(off, std::fabs(db - reference));
                if (step == 3) wide = std::max(wide, side / e);
                if (step == 0 && side != 0) check(false);
            }
        }
        std::printf("   ROOM 0 .. 10 in all cabinets: loudness changes by %.1f dB at most, stereo part up to %.0f %% %s\n", off, 100 * wide, check(off < 1.5 && wide > 0.3 && wide < 0.6));
        {
            std::vector<float> l[2], r[2];
            for (int k = 0; k < 2; ++k) {
                AmpParams q;
                q[kRoom] = 6; q[kAmpBOn] = 1; q[kAmpBModel] = 0;
                g_eng.setParams(q);
                g_eng.prepare(fs);
                const int n = 60000;
                l[k].assign(static_cast<size_t>(n), 0.0f); r[k] = l[k];
                uint32_t seed = 7;
                for (int i = 0; i < n;) {
                    seed = seed * 1664525u + 1013904223u;
                    int len = k ? 1 + static_cast<int>((seed >> 8) % 400) : 64;
                    for (int stop : { 19200, 38400, n }) if (i < stop && i + len > stop) len = stop - i;
                    if (i == 19200) q[kRoomSize] = 2;
                    if (i == 38400) q[kRoom] = 0;
                    g_eng.setParams(q);
                    g_eng.process(guitar.data() + i, l[k].data() + i, r[k].data() + i, len);
                    i += len;
                }
            }
            std::printf("   other buffer sizes, room changed and switched off while playing, two amps: %s\n", check(l[0] == l[1] && r[0] == r[1]));
        }
        if (!ok) ++failures;
    }

    // ---- Gold: the gain knob rises evenly and does not end in noise
    if (section()) {
        std::printf("\n== Gold ODS: gain knob\n");
        bool ok = true;
        const int N = 48000;
        std::vector<float> tone(N), noise(N), l, r;
        uint32_t seed = 3;
        for (int i = 0; i < N; ++i) {
            seed = seed * 1664525u + 1013904223u;
            tone[i] = static_cast<float>(3e-6 * std::sin(2 * kPi * 500.0 * i / 48000.0));
            noise[i] = static_cast<float>(dbToGain(-70.0) * ((seed >> 9) / 4194304.0 - 1.0));
        }
        const std::vector<float> play(guitar.begin(), guitar.begin() + N);
        auto level = [&](float gain, const std::vector<float>& x) {
            AmpParams p; p[kAmpModel] = 2; p[kSpring] = 0; p[kGain] = gain;
            g_eng.setParams(p);
            render(p, x, 48000.0, l, r);
            return rmsDb(std::vector<float>(l.begin() + N / 2, l.end()));
        };
        double prev = level(5, tone);
        std::printf("   small signal, dB per step from 5 to 10:");
        for (int g = 6; g <= 10; ++g) {
            const double now = level(static_cast<float>(g), tone), step = now - prev;
            std::printf(" %.1f", step);
            ok &= step > 1.5 && step < 8.0;
            prev = now;
        }
        const double loud = level(10, play), quiet = level(10, noise);
        ok &= loud - quiet > 6.0;
        std::printf("; at 10, noise of -70 dBFS stays %.1f dB below playing\n", loud - quiet);
        // from the clean into the overdrive channel (between 5 and 5.4): no jump in level, neither with playing nor with quiet notes
        std::printf("   from 4.8 to 5.6, dB per 0.1: ");
        double before[2] = { level(4.8f, tone), level(4.8f, play) }, least = 0.0, most = 0.0;
        for (int k = 1; k <= 8; ++k) {
            const float g = 4.8f + 0.1f * static_cast<float>(k);
            const double now[2] = { level(g, tone), level(g, play) };
            std::printf(" %+.1f/%+.1f", now[0] - before[0], now[1] - before[1]);
            for (int i = 0; i < 2; ++i) {
                least = std::min(least, now[i] - before[i]);
                most = std::max(most, now[i] - before[i]);
                before[i] = now[i];
            }
        }
        ok &= least > -1.0 && most < 1.5;
        std::printf(" %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- clean boost, the two overdrives, doubler
    if (section()) {
        std::printf("\n== Pure Boost / Green Screamer / Velvet Breaker / Doubler\n");
        bool ok = true;
        const double fsp = 192000.0;
        struct Tone { double gainDb, thd; };
        auto tone = [&](auto& pedal, double f, double a) {
            const int warm = 19200, n = 19200;
            std::vector<float> y(n);
            for (int i = 0; i < warm + n; ++i) {
                const double v = pedal.process(a * std::sin(2 * kPi * f * i / fsp));
                if (i >= warm) y[i - warm] = static_cast<float>(v);
            }
            const double h1 = goertzelMag(y.data(), n, f, fsp);
            double hs = 0;
            for (int k = 2; k <= 8; ++k) { const double h = goertzelMag(y.data(), n, f * k, fsp); hs += h * h; }
            return Tone { 20 * std::log10(h1 / (0.25 * n * a)), 100 * std::sqrt(hs) / h1 };
        };
        // the volume pot behind two stages that always work at full gain: it only sets the level, and FAT bridges a resistor
        for (double knob : { 0.06, 0.5, 1.0 }) {
            PureBoost pb; pb.prepare(fsp); pb.set(knob, 0.0, 0); pb.reset();
            const double want = PureBoost::kGainDb + 20 * std::log10(knob);
            double dev = 0;
            for (double f : { 80.0, 1000.0, 5000.0 }) dev = std::max(dev, std::fabs(tone(pb, f, 0.02).gainDb - want));
            const double thd = tone(pb, 1000.0, 0.2).thd;   // a strong single coil
            const bool good = dev < 1.2 && thd > 0.3 && thd < 4.0;
            std::printf("   boost %4.1f: %+5.1f dB, off by %.2f dB (80 Hz .. 5 kHz), THD at 0.2 V %.2f %% %s\n", 10 * knob, want, dev, thd, good ? "ok" : "FAIL");
            ok &= good;
        }
        {
            PureBoost pb; pb.prepare(fsp); pb.set(1.0, 1.0, 0); pb.reset();
            const double lo = tone(pb, 300.0, 0.005).gainDb, hi = tone(pb, 6000.0, 0.005).gainDb;
            const bool fat = std::fabs(lo - PureBoost::kFatDb) < 1.0 && hi < lo - 4.0;
            std::printf("   FAT: 300 Hz %+.1f dB, 6 kHz %+.1f dB %s\n", lo, hi, fat ? "ok" : "FAIL");
            ok &= fat;
            TubeScreamer ts; ts.prepare(fsp); ts.set(0.4, 0.5, 0.7, 0);
            SoftBreaker bb; bb.prepare(fsp); bb.set(0.4, 0.5, 0.7, 0);
            // the Breaker keeps the lows that the Screamer cuts, and distorts less
            const double humpTs = tone(ts, 1000.0, 0.002).gainDb - tone(ts, 100.0, 0.002).gainDb;
            const double humpBb = tone(bb, 1000.0, 0.002).gainDb - tone(bb, 100.0, 0.002).gainDb;
            const double thTs = tone(ts, 440.0, 0.1).thd, thBb = tone(bb, 440.0, 0.1).thd;
            const bool good = humpBb < humpTs - 3.0 && thBb < thTs;
            std::printf("   1 kHz over 100 Hz: Screamer %.1f dB, Breaker %.1f dB; THD at 0.1 V: %.1f %% and %.1f %% %s\n",
                        humpTs, humpBb, thTs, thBb, good ? "ok" : "FAIL");
            ok &= good;
        }
        // doubler: response of left, right and mono at a frozen moment
        double dip[3] = { 0, 0, 0 };
        for (double ms : { 5.0, 12.0, 20.0, 40.0 }) {
            Doubler d; d.prepare(48000.0); d.setTime(ms); d.snap();
            for (int i = 0; i < 48000; ++i) { double a = 0, b = 0; d.process(a, b); }
            const int n = 3000;
            std::vector<double> L(n), R(n);
            for (int i = 0; i < n; ++i) { L[i] = R[i] = i == 0 ? 1.0 : 0.0; d.process(L[i], R[i]); }
            for (double f = 80.0; f < 6000.0; f *= 1.002) {
                std::complex<double> hl, hr;
                const std::complex<double> w = std::polar(1.0, -2 * kPi * f / 48000.0);
                for (int i = n - 1; i >= 0; --i) { hl = hl * w + L[i]; hr = hr * w + R[i]; }
                dip[0] = std::min(dip[0], 20 * std::log10(std::abs(hl)));
                dip[1] = std::min(dip[1], 20 * std::log10(std::abs(hr)));
                dip[2] = std::min(dip[2], 20 * std::log10(std::abs(0.5 * (hl + hr))));
            }
        }
        const bool dg = dip[0] > -3.5 && dip[1] > -3.5 && dip[2] > -13.0;
        std::printf("   doubler 5 .. 40 ms: deepest dip left %.1f dB, right %.1f dB, mono %.1f dB %s\n", dip[0], dip[1], dip[2], dg ? "ok" : "FAIL");
        ok &= dg;
        // switching while a note sounds: no step in the waveform beyond the normal slope
        {
            const int N = 24000;
            std::vector<float> in(N), l(N), r(N);
            for (int i = 0; i < N; ++i) in[i] = static_cast<float>(0.1 * std::sin(2 * kPi * 196.0 * i / 48000.0));
            struct Sw { const char* name; int id; float from, to; };
            const Sw sw[] = { { "Boost on", kBoostOn, 0, 1 }, { "Boost PRE -> POST", kBoostPos, 0, 1 }, { "Boost POST -> PRE", kBoostPos, 1, 0 }, { "Boost FAT", kBoostFat, 0, 1 },
                              { "Boost FAT off", kBoostFat, 1, 0 }, { "Doubler on", kDoublerOn, 0, 1 }, { "Doubler 5 -> 40 ms", kDoublerTime, 5, 40 },
                              { "Screamer on", kTsOn, 0, 1 }, { "Golden Blend on", kHorseOn, 0, 1 }, { "Round Fuzz on", kFuzzOn, 0, 1 },
                              { "Studio Comp on", kCompOn, 0, 1 }, { "Blues Wah on", kWahOn, 0, 1 }, { "Liquid Vibe on", kVibeOn, 0, 1 },
                              { "Transpose on", kPitchOn, 0, 1 }, { "Screamer off", kTsOn, 1, 0 }, { "Doubler off", kDoublerOn, 1, 0 },
                              { "Doubler on (dual)", kDoublerOn, 0, 1 }, { "Bucket Echo on", kEchoOn, 0, 1 }, { "Bucket Echo off", kEchoOn, 1, 0 },
                              { "London Treble on", kTrebleOn, 0, 1 }, { "London Treble off", kTrebleOn, 1, 0 }, { "Treble RANGE 1 -> 3", kTrebleRange, 0, 2 },
                              { "Treble RANGE 3 -> 1", kTrebleRange, 2, 0 }, { "Radio Boost on", kRadioOn, 0, 1 }, { "Radio Boost off", kRadioOn, 1, 0 },
                              { "Velvet Breaker on", kBreakerOn, 0, 1 }, { "Velvet Breaker off", kBreakerOn, 1, 0 }, { "Octave Fuzz on", kOctaveOn, 0, 1 },
                              { "Octave Fuzz off", kOctaveOn, 1, 0 }, { "Octave on", kOctaveSwitch, 0, 1 }, { "Octave off", kOctaveSwitch, 1, 0 },
                              { "Gate on", kGate, -90, -50 }, { "Gate off", kGate, -50, -90 } };
            for (const Sw& c : sw) {
                AmpParams p; p[kGain] = 2; p[kSpring] = 0; p[kPitchShift] = -2;
                p[kTsOn] = c.id == kBoostOn || c.id == kBoostPos || c.id == kBoostFat ? 1.0f : 0.0f;
                if (c.id != kBoostOn) p[kBoostOn] = p[kTsOn];
                if (c.id == kDoublerTime) p[kDoublerOn] = 1;
                if (c.id == kTrebleRange) p[kTrebleOn] = 1;
                if (c.id == kTrebleOn || c.id == kTrebleRange) p[kOrderTreble] = 1;
                if (c.id == kRadioOn) p[kOrderRadio] = 1;
                if (c.id == kBreakerOn) p[kOrderBreaker] = 1;
                if (c.id == kOctaveOn || c.id == kOctaveSwitch) p[kOrderOctave] = 1;
                if (c.id == kOctaveSwitch) p[kOctaveOn] = 1;
                if (std::strstr(c.name, "dual")) { p[kAmpBOn] = 1; p[kAmpBGain] = 2; p[kAmpBModel] = 0; }
                double worst = 0;
                // the boost changes places: at four moments of the wave (a period is 245 samples)
                for (int when = 11968; when <= (c.id == kBoostPos ? 12160 : 11968); when += 64) {
                    p[c.id] = c.from;
                    g_eng.setParams(p); g_eng.prepare(48000.0); g_eng.setParams(p);
                    for (int i = 0; i < N; i += 64) {
                        if (i == when) { p[c.id] = c.to; g_eng.setParams(p); }
                        g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
                    }
                    double at = 0, normal = 0;
                    for (int i = 7000; i < N; ++i) {
                        const double st = std::max(std::fabs(l[i] - l[i - 1]), std::fabs(r[i] - r[i - 1]));
                        if (i >= when && i < when + 4800) at = std::max(at, st);
                        else normal = std::max(normal, st);
                    }
                    worst = std::max(worst, at / normal);
                }
                const bool good = worst < 1.5;
                std::printf("   %-20s while playing: largest step %.2f x normal %s\n", c.name, worst, good ? "ok" : "FAIL (click)");
                ok &= good;
            }
        }
        if (!ok) ++failures;
    }

    // ---- v6: Bucket Echo (analog delay in front of the amp)
    if (section()) {
        std::printf("\n== Bucket Echo\n");
        bool ok = true;
        static BucketEcho e;
        // settled wet signal for a sine; returns the amplitude at each of `freqs`
        auto wet = [&](double fsp, double ms, double f, double a, std::initializer_list<double> freqs) {
            const int warm = static_cast<int>(fsp * (0.0011 * ms + 0.2)), n = static_cast<int>(fsp * 0.2);
            std::vector<float> y(n);
            e.prepare(fsp); e.set(ms, 0.0, 0.5, 0);
            for (int i = 0; i < warm + n; ++i) {
                e.process(a * std::sin(2 * kPi * f * i / fsp));
                if (i >= warm) y[i - warm] = static_cast<float>(e.wet());
            }
            std::vector<double> r;
            for (double g : freqs) r.push_back(goertzelMag(y.data(), n, g, fsp) / (0.25 * n));
            return r;
        };
        auto db = [](double x) { return 20 * std::log10(x + 1e-12); };
        // what the steps of the chip take away; compressor and expander double it
        auto steps = [&](double f, double ms) {
            const double x = kPi * f * 0.001 * (ms - 0.31) / (ms > BucketEcho::kOneChipMs ? BucketEcho::kBuckets : BucketEcho::kBuckets / 2);
            return 2.0 * db(std::sin(x) / x);
        };
        for (double fsp : { 88200.0, 192000.0, 384000.0 }) {
            double worst = 0;
            for (double ms : { 40.0, 130.0, 600.0 }) {   // time of a pulse of 1.5 ms (a click makes the filters ring)
                e.prepare(fsp); e.set(ms, 0.0, 0.5, 0);
                double pk = 0; int at = 0;
                const int len = static_cast<int>(1.5e-3 * fsp);
                for (int i = 0; i < static_cast<int>(fsp * 0.7); ++i) {
                    e.process(i < len ? 0.05 * (0.5 - 0.5 * std::cos(2 * kPi * (i + 0.5) / len)) : 0.0);
                    if (std::fabs(e.wet()) > pk) { pk = std::fabs(e.wet()); at = i; }
                }
                worst = std::max(worst, std::fabs((at - 0.5 * len) / fsp * 1000.0 - ms));
            }
            // the chip: darker at long times, its clock image at the right place, nothing else
            const double f = 2000.0, clock = 4096.0 / (0.001 * (600.0 - 0.32));
            const std::vector<double> s = wet(fsp, 40.0, f, 0.05, { f }), l = wet(fsp, 600.0, f, 0.05, { f, clock - f, 1234.0 });
            const double img = db(l[1] / l[0]), rest = db(l[2] / l[0]), dark = db(l[0] / s[0]);
            const bool good = worst < 0.2 && std::fabs(dark - steps(f, 600.0)) < 0.2 && img < -20.0 && img > -40.0 && rest < -80.0;
            std::printf("   %6.0f Hz: time off by %.2f ms; 600 ms: 2 kHz %+.1f dB against 40 ms, clock image %.1f dB, rest %.1f dB %s\n",
                        fsp, worst, dark, img, rest, good ? "ok" : "FAIL");
            ok &= good;
        }
        {
            const std::vector<double> q = wet(192000.0, 130.0, 440.0, 0.1, { 440.0, 880.0, 1320.0 }), h = wet(192000.0, 130.0, 440.0, 3.0, { 440.0, 880.0, 1320.0 });
            const double thQ = 100 * std::hypot(q[1], q[2]) / q[0], thH = 100 * std::hypot(h[1], h[2]) / h[0];
            const double first = db(q[0] / 0.1 / BucketEcho::mixGain(0.5));
            const bool good = std::fabs(first) < 1.5 && thQ < 1.5 && thH > 3.0 && thH < 15.0;
            std::printf("   first repeat %+.1f dB; THD %.2f %% at 0.1 V, %.1f %% at 3 V (chip limit) %s\n", first, thQ, thH, good ? "ok" : "FAIL");
            ok &= good;
        }
        // the three filters against ngspice (tests/spice/echo_filters.cir). Compressor and expander double what they do
        {
            const double f[] = { 100, 200, 500, 1000, 1500, 2000, 3000, 4000 }, spice[] = { -0.61, -0.33, 0.47, 3.05, 5.82, 3.37, -10.17, -21.40 };
            double off = 0;
            std::printf("   wet at 2 mV (dB):");
            for (int k = 0; k < 8; ++k) {
                const double g = db(wet(192000.0, 130.0, f[k], 0.002, { f[k] })[0] / 0.002 / BucketEcho::mixGain(0.5)) - steps(f[k], 130.0);
                std::printf(" %.0f Hz %+.1f,", f[k], g);
                off = std::max(off, std::fabs(g - 2 * spice[k]));
            }
            std::printf(" off by %.1f dB at most %s\n", off, off < 1.0 ? "ok" : "FAIL");
            ok &= off < 1.0;
        }
        // REPEATS: with 4 every tail dies away. From about 4.5 on the original feeds itself, and 10 does so for ever: it
        // must stay within what the chip can hold
        for (double repeats : { 0.4, 1.0 })
        for (double ms : { 40.0, 130.0, 600.0 })
            for (double level : { 0.05, 3.0 }) {
                const double fsp = 96000.0;
                e.prepare(fsp); e.set(ms, repeats, 1.0, 0);
                uint32_t seed = 1;
                double pk[3] = { 0, 0, 0 };
                for (int i = 0; i < static_cast<int>(fsp * 36); ++i) {
                    seed = seed * 1664525u + 1013904223u;
                    e.process(i < fsp ? level * ((seed >> 9) / 4194304.0 - 1.0) : 0.0);
                    const int k = static_cast<int>(i / fsp) / 12;
                    pk[k] = std::max(pk[k], std::fabs(e.wet()));
                }
                const bool good = repeats < 0.5 ? pk[0] < 3.0 && pk[1] < 0.02 * pk[0] && pk[2] <= pk[1] : pk[0] < 12.0 && pk[2] < 1.1 * pk[1] && pk[2] > 0.5 * pk[1];
                std::printf("   repeats %2.0f, %3.0f ms, %.2f V: peak per 12 s %.4f %.4f %.4f V %s\n", 10 * repeats, ms, level, pk[0], pk[1], pk[2], good ? "ok" : "FAIL");
                ok &= good;
            }
        // turning TIME bends the pitch of what is in the chain: 260 -> 130 ms = up to an octave
        {
            const double fsp = 192000.0;
            e.prepare(fsp); e.set(260.0, 0.0, 0.5, 0);
            int cross = 0, i = 0;
            double last = 0, first = 0, end = 0;
            for (; i < static_cast<int>(fsp * 0.7); ++i) {
                if (i == static_cast<int>(fsp * 0.4)) e.set(130.0, 0.0, 0.5, 0);
                e.process(0.1 * std::sin(2 * kPi * 300.0 * i / fsp));
                const double y = e.wet();
                // while the notes played before the turn come out (glide over after ~0.2 s)
                if (i > fsp * 0.48 && i < fsp * 0.52 && last <= 0 && y > 0) { if (!cross) first = i; else end = i; ++cross; }
                last = y;
            }
            const double hz = (cross - 1) * fsp / (end - first);
            const bool good = hz > 420.0 && hz < 610.0;
            std::printf("   TIME 260 -> 130 ms: 300 Hz comes out at %.0f Hz on the way %s\n", hz, good ? "ok" : "FAIL");
            ok &= good;
        }
        if (!ok) ++failures;
    }

    // ---- v6: noise gate with two stages
    if (section()) {
        std::printf("\n== Noise gate\n");
        const double fs = 48000.0;
        const int N = static_cast<int>(3 * fs);
        uint32_t seed = 11;
        auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 9) / 4194304.0 - 1.0; };
        std::vector<float> noise(N), chord(N), play(N), l, r, l0, r0;
        const int onset = static_cast<int>(0.6 * fs), mute = static_cast<int>(1.5 * fs);
        for (int i = 0; i < N; ++i) {   // hum and hiss; a chord from 0.6 s, muted at 1.5 s
            noise[i] = static_cast<float>(3e-4 * std::sin(2 * kPi * 50 * i / fs) + 6e-4 * rnd());
            double v = 0;
            if (i >= onset) {
                const double t = (i - onset) / fs;
                for (double f : { 110.0, 164.8, 277.2 })
                    for (int h = 1; h < 7; ++h) v += std::sin(2 * kPi * f * h * t) / h;
                v *= 0.06 * std::exp(-1.5 * t) * (i < mute ? 1.0 : std::exp(-(i - mute) / (0.004 * fs)));
            }
            chord[i] = static_cast<float>(v);
            play[i] = noise[i] + chord[i];
        }
        auto level = [&](const std::vector<float>& x, double t0, double t1) {
            return rmsDb(std::vector<float>(x.begin() + static_cast<int>(t0 * fs), x.begin() + static_cast<int>(t1 * fs)));
        };
        bool ok = true;

        // LEARN: noise alone never opens the gate again, soft notes do; a
        // decaying note closes it exactly once
        AmpParams learn;
        render(learn, noise, fs, l, r);
        const double thr = NoiseGate::learnedThreshold(g_eng.inputNoiseDb());
        {
            NoiseGate g; g.prepare(fs); g.set(thr, 200.0);
            int opened = 0, closed = 0; bool was = true;
            for (int k = 0; k < 10; ++k)
                for (float x : noise) { const bool o = g.detect(x); opened += o && !was; was = o; }
            const bool quiet = opened == 0 && !was;
            for (int i = 0; i < static_cast<int>(6 * fs); ++i) {   // low E at -30 dBFS, dying away
                const bool o = g.detect(noise[i % N] + 0.032 * std::exp(-1.2 * i / fs) * std::sin(2 * kPi * 82.4 * i / fs));
                opened += o && !was; closed += !o && was; was = o;
            }
            const bool good = quiet && opened == 1 && closed == 1;
            std::printf("   noise %.1f dB -> threshold %.1f dB; 30 s of noise: %s; soft low E: opens %d x, closes %d x %s\n",
                        g_eng.inputNoiseDb(), thr, quiet ? "stays shut" : "OPENS", opened, closed, good ? "ok" : "FAIL");
            ok &= good;
        }
        // RELEASE is the time down to -60 dB, for both stages
        for (double rel : { 20.0, 200.0, 1000.0 }) {
            NoiseGate g; g.prepare(fs); g.set(thr, rel);
            int n = 0;
            while (g.ampGain(false) > 1e-3) ++n;
            const double ms = 1000.0 * n / fs;
            std::printf("   release %4.0f ms: -60 dB after %6.1f ms %s\n", rel, ms, std::fabs(ms - rel) < 1.0 ? "ok" : "FAIL");
            ok &= std::fabs(ms - rel) < 1.0;
        }
        // every amp: untouched while playing, attack kept, silent in the pause, no click
        for (int m = 0; m < numModels; ++m) {
            AmpParams p; p[kAmpModel] = m; p[kGain] = 8; p[kSpring] = 0;
            render(p, play, fs, l0, r0);
            p[kGate] = static_cast<float>(thr);
            render(p, play, fs, l, r);
            const double same = level(l, 0.8, 1.5) - level(l0, 0.8, 1.5);
            const double attack = level(l, 0.6, 0.62) - level(l0, 0.6, 0.62);
            const double pause = level(l0, 2.5, 3.0) - level(l, 2.5, 3.0);
            double at = 0, normal = 0;
            for (int i = static_cast<int>(0.4 * fs); i < N; ++i) {
                normal = std::max(normal, (double)std::fabs(l0[i] - l0[i - 1]));
                at = std::max(at, (double)std::fabs(l[i] - l[i - 1]));
            }
            const bool good = std::fabs(same) < 0.1 && attack > -1.0 && pause > 30.0 && at < 1.5 * normal;
            std::printf("   %-14s playing %+.2f dB, first 20 ms %+.2f dB, pause %.0f dB quieter, largest step %.2f x %s\n",
                        kAmpLabels[m], same, attack, pause, at / normal, good ? "ok" : "FAIL");
            ok &= good;
        }
        // reverb, delay and Bucket Echo ring on after the gate has closed, as they
        // do without gate and without noise (the noise would cover the tail)
        struct Tail { const char* name; int on; };
        for (const Tail& t : { Tail { "spring reverb", -1 }, Tail { "delay", kDelayOn }, Tail { "Bucket Echo", kEchoOn } }) {
            AmpParams p; p[kGain] = 3; p[kSpring] = t.on < 0 ? 6.0f : 0.0f;
            p[kDelayTime] = 380; p[kEchoTime] = 400; p[kEchoRepeats] = 3; p[kEchoMix] = 7;
            if (t.on >= 0) p[t.on] = 1;
            render(p, chord, fs, l0, r0);
            p[kGate] = static_cast<float>(thr);
            render(p, play, fs, l, r);
            if (t.on >= 0) p[t.on] = 0; else p[kSpring] = 0;
            std::vector<float> dry, dr;
            render(p, play, fs, dry, dr);
            const double diff = level(l, 1.8, 2.1) - level(l0, 1.8, 2.1), over = level(l, 1.8, 2.1) - level(dry, 1.8, 2.1);
            const bool good = std::fabs(diff) < 1.0 && over > 10.0;
            std::printf("   %-14s 0.3 s after muting: %+.1f dB against no gate and no noise, %.0f dB above the closed amp %s\n", t.name, diff, over, good ? "ok" : "FAIL");
            ok &= good;
        }
        if (!ok) ++failures;
    }

    // ---- the list of the presets: unique names, every preset exactly once, search and filter
    if (section()) {
        std::printf("\n== Preset list\n");
        bool ok = true;
        std::vector<PresetItem> items;
        for (int i = 0; i < kNumPresets; ++i) {
            items.push_back({ i, kPresets[i].folder, kPresets[i].name, static_cast<int>(kPresets[i].params[kAmpModel] + 0.5f), false });
            for (int k = 0; k < i; ++k) ok &= std::strcmp(kPresets[i].name, kPresets[k].name) != 0;
            const std::string f = kPresets[i].folder;
            ok &= f.empty() || (f.front() != '/' && f.back() != '/' && f.find("//") == std::string::npos);
        }
        items.push_back({ kNumPresets, kUserFolder, "Mine", 1, true });
        const std::vector<PresetItem> order = inOrder(items);
        std::vector<int> seen(items.size(), 0);
        for (const PresetItem& it : order) ++seen[static_cast<size_t>(it.index)];
        ok &= order.size() == items.size() && order.front().index == 0 && order.back().index == kNumPresets;
        for (int v : seen) ok &= v == 1;
        // presets of one folder follow each other
        std::vector<std::string> folders;
        for (const PresetItem& it : order) {
            if (!folders.empty() && folders.back() == it.folder) continue;
            ok &= std::find(folders.begin(), folders.end(), it.folder) == folders.end();
            folders.push_back(it.folder);
        }
        // names of 6.2.0 and before still lead to their preset, unknown ones to none
        for (const RenamedPreset& r : kRenamedPresets) ok &= findPresetExact(r.name) >= 0;
        ok &= std::strcmp(kPresets[std::max(0, findPreset("Glassy Twin Clean"))].name, "Glassy Stage Clean") == 0;
        ok &= findPreset("No Such Preset") == -1 && findPreset("") == -1;
        // no two folders look like the same style in the filter
        const std::vector<std::string> styles = presetStyles(order);
        ok &= styles.size() == folders.size() - 2;   // without the default preset and the own ones
        // search and filter
        const auto find = [&](PresetQuery q, const std::vector<int>& stars = {}) { return findPresets(order, stars, kAmpLabels, kNumAmps, q); };
        const auto query = [](const char* text, PresetQuery::Show show = PresetQuery::All, int amp = -1, const char* style = "") {
            PresetQuery q;
            q.text = text;
            q.show = show;
            q.amp = amp;
            q.style = style;
            return q;
        };
        ok &= find(query("")).size() == items.size() && find(query("  ")).size() == items.size() && query(" ").everything() && !query("a").everything();
        ok &= find(query("mINE")) == std::vector<int>({ kNumPresets }) && find(query("", PresetQuery::Mine)) == std::vector<int>({ kNumPresets });
        ok &= find(query("", PresetQuery::Factory)).size() == static_cast<size_t>(kNumPresets);
        size_t perAmp = 0, perStyle = 0;
        for (int a = 0; a < kNumAmps; ++a) {
            const size_t n = find(query("", PresetQuery::Factory, a)).size();
            ok &= n > 0;
            perAmp += n;
        }
        for (const std::string& s : styles) perStyle += find(query("", PresetQuery::All, -1, s.c_str())).size();
        ok &= perAmp == static_cast<size_t>(kNumPresets) && perStyle == static_cast<size_t>(kNumPresets) - 1;
        ok &= find(query("65 blackface", PresetQuery::Factory)).size() >= find(query("", PresetQuery::Factory, 0)).size() && find(query("no such thing")).empty();
        // the favourites in the order in which they were added, those that fit
        ok &= find(query("", PresetQuery::Favourites), { 7, 3, kNumPresets }) == std::vector<int>({ 7, 3, kNumPresets });
        ok &= find(query(kPresets[3].name, PresetQuery::Favourites), { 7, 3 }) == std::vector<int>({ 3 }) && find(query("", PresetQuery::Favourites)).empty();
        // the arrows: round and round, and on from the same place after a star was taken away
        size_t place = 0;
        ok &= stepInList({ 7, 3, 9 }, 3, 1, place) == 9 && stepInList({ 7, 3, 9 }, 9, 1, place) == 7 && stepInList({ 7, 3, 9 }, 7, -1, place) == 9;
        ok &= stepInList({ 7, 3, 9 }, 7, 1, place) == 3 && stepInList({ 7, 9 }, 3, 1, place) == 9;   // now at 9, the last one
        ok &= stepInList({ 7 }, 9, 1, place) == 7 && stepInList({}, 7, 1, place) == -1;
        place = 1;
        ok &= stepInList({ 7, 9 }, 3, -1, place) == 7;
        std::printf("   %d factory presets, %zu styles, all in the list once: %s\n", kNumPresets, styles.size(), ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- user presets: save / list / load round trip in a temporary folder
    if (section()) {
        std::printf("\n== User presets\n");
        const fs::path dir = fs::temp_directory_path() / "bluesglow_preset_test";
        std::error_code ec;
        fs::remove_all(dir, ec);
#ifdef _WIN32
        _putenv_s("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str());
#else
        setenv("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str(), 1);
#endif
        bool ok = true;
        AmpParams p = factorySettings(findPreset("Golden Lead"));
        p[kWahOn] = 1; p[kWahPedal] = 7.25f; p[kEq800] = -3.5f; p[kDelayTime] = 512.5f; p[kAmpModel] = 3;
        p[kInput] = 6.0f;   // global: must not be stored
        fs::path file;
        std::string err;
        const std::string name = "Gr\xC3\xBCn / Blues: \"Test\"";   // umlaut + characters not allowed in file names
        ok &= saveUserPreset(name, p, "/some/ir.wav", file, err);
        ok &= saveUserPreset("Another", AmpParams(), "", file, err);
        ok &= saveUserPreset("Another", p, "", file, err);   // replace
        const std::vector<UserPreset> list = listUserPresets();
        ok &= list.size() == 2;
        if (list.size() == 2) {
            ok &= list[0].name == "Another" && list[1].name == "Gr\xC3\xBCn Blues Test";
            AmpParams q;
            q[kInput] = -3.0f;
            std::string n, ir;
            ok &= loadUserPreset(list[1].file, q, n, ir);
            ok &= ir == "/some/ir.wav" && n == list[1].name;
            for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
                const float want = isGlobalParam(i) ? (i == kInput ? -3.0f : AmpParams()[i]) : p[i];
                if (std::fabs(q[i] - want) > 1e-4f) { std::printf("   %s: %g vs %g\n", kParamInfo[i].symbol, q[i], want); ok = false; }
            }
            // files from before 9.0 (up to version 6) and from before 13.0 (version 7) are on older scales of the knobs,
            // whatever else they say: the pots are open as far as they were
            for (const char* version : { "version=6\nengine=1\n", "version=5\ncircuit=2\n", "", "version=7\n", "version=8\nengine=2\ncircuit=3\n" }) {
                const fs::path at = dir / "Old.bfpreset";
                std::FILE* f = openPath(at, true);
                ok &= f != nullptr;
                if (!f) break;
                std::fprintf(f, "# Bluesglow preset\nname=Old\n%samp_model=2\nvolume=6\ntreble=5\nbass=5\n", version);
                std::fclose(f);
                const bool now = std::strstr(version, "=8"), seven = std::strstr(version, "=7");
                const double bass = potShare(0.1 * q[kBass], kTaperA);
                ok &= loadUserPreset(at, q, n, ir);
                const bool good = !onOldScales(q) && std::fabs(q[kGain] - (now || seven ? 6.0f : 6.5f)) < 1e-4f && q[kTreble] == (now || seven ? 5.0f : 3.5f)
                    && (now ? q[kBass] == 5.0f : std::fabs(potShare(0.1 * q[kBass], kTaperA) - scales2::share(seven ? 0.5 : 0.6, 3.5)) < 0.01);
                if (!good) std::printf("   version '%.9s': gain %g, treble %g, bass %g (%g)\n", version, q[kGain], q[kTreble], q[kBass], bass);
                ok &= good;
                ok &= deleteUserPreset(at);
            }
            // saved from a project on the old scales: what it plays, on the new ones
            AmpParams was = AmpParams();
            setScales(was, 1);
            was[kGain] = 5.0f;
            ok &= saveUserPreset("From an old project", was, "", file, err) && loadUserPreset(file, q, n, ir) && !onOldScales(q)
                && std::fabs(potShare(0.1 * q[kGain], kTaperJ) / scales2::share(0.1 * scales::matchedGain(0, 5.0, was[kMaster]), 3.8) - 1.0) < 0.05;
            ok &= deleteUserPreset(file);
            ok &= deleteUserPreset(list[0].file);
            ok &= listUserPresets().size() == 1;
        }
        // "new" or "replaces" next to the name: what saving would really do
        {
            const size_t before = listUserPresets().size();
            ok &= !userPresetFileExists("Slow Blues") && saveUserPreset("Slow Blues", p, "", file, err) && userPresetFileExists(" Slow  Blues. ");
            const bool replaces = userPresetFileExists("slow blues");
            ok &= saveUserPreset("slow blues", p, "", file, err);
            const size_t added = listUserPresets().size() - before;
            const bool said = replaces ? added == 1 : added == 2;
            std::printf("   \"slow blues\" after \"Slow Blues\": %s, %d file(s): %s\n", replaces ? "replaces" : "new", static_cast<int>(added), said ? "ok" : "FAIL");
            ok &= said;
#ifdef _WIN32
            ok &= replaces;
#endif
        }
        double v = 0;
        ok &= parseNumber("-12.5", v) && v == -12.5 && parseNumber("3,25", v) && v == 3.25 && !parseNumber("abc", v) && !parseNumber("", v);
        ok &= formatNumber(-0.5) == "-0.5" && formatNumber(380) == "380" && formatNumber(7.25) == "7.25";
        ok &= sanitizePresetName("  ..a/b..  ") == "..ab" && sanitizePresetName(std::string(60, 'x')).size() == 40;
        fs::remove_all(dir, ec);
        std::printf("   save / replace / list / load / delete, umlauts, locale independent numbers: %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- favourites and the INTERFACE of the last project
    if (section()) {
        std::printf("\n== User settings\n");
        const fs::path dir = fs::temp_directory_path() / "bluesglow_settings_test" / utf8ToPath("Gr\xC3\xBCn");
        std::error_code ec;
        fs::remove_all(dir.parent_path(), ec);
#ifdef _WIN32
        _putenv_s("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str());
#else
        setenv("BLUESGLOW_PRESET_DIR", pathToUtf8(dir).c_str(), 1);
#endif
        using List = std::vector<std::string>;
        std::string err;
        UserSettings a, b;   // two windows
        bool ok = a.read() && a.interfaceLevel() == 0.0f && !a.interfaceAnswered() && a.favourites().empty();
        ok &= a.setFavourite("factory/Roadhouse", true, err) && b.setFavourite("user/Gr\xC3\xBCn = 1", true, err) && b.setInterfaceLevel(12.5f, err);
        ok &= a.setFavourite("factory/Roadhouse", true, err);   // again: once, at the end
        ok &= a.interfaceLevel() == 12.5f && a.favourites() == List({ "user/Gr\xC3\xBCn = 1", "factory/Roadhouse" });
        ok &= a.setFavourite("factory/Road", false, err) && a.setInterfaceLevel(0.0f, err) && b.read() && b.interfaceLevel() == 0.0f && b.interfaceAnswered() && b.favourites().size() == 2;
        ok &= a.setFavourite("user/Gr\xC3\xBCn = 1", false, err) && a.favourites() == List({ "factory/Roadhouse" });
        ok &= listUserPresets().empty();   // the file is no preset
        const auto content = [](const std::string& text) {
            std::FILE* f = openPath(userSettingsFile(), true);
            if (f) { std::fwrite(text.data(), 1, text.size(), f); std::fclose(f); }
            return f != nullptr;
        };
        // lines of a later version survive, damaged ones do no harm
        ok &= content("# mine\r\nfuture=1\r\ninterface_level=8,5\r\nfavourite=factory/A") && a.read() && a.interfaceLevel() == 8.5f && a.favourites() == List({ "factory/A" });
        ok &= a.setInterfaceLevel(13.0f, err);
        std::string text;
        if (std::FILE* f = openPath(userSettingsFile(), false)) {
            for (std::string line; readLine(f, line);) text += line + "|";
            std::fclose(f);
        }
        ok &= text == "# mine|future=1|favourite=factory/A|interface_level=13|";
        for (const char* t : { "interface_level=", "interface_level=nan", "interface_level=1e9", "interface_level=\n=\n\n==" })
            ok &= content(t) && a.read() && a.interfaceLevel() == 0.0f && a.favourites().empty();
        ok &= content("interface_level=99\ninterface_level=77") && a.read() && a.interfaceLevel() == kParamInfo[kInterface].max;
        ok &= content("interface_level=-4") && a.read() && a.interfaceLevel() == 0.0f;
        fs::remove_all(dir.parent_path(), ec);
        std::printf("   favourites in order, two windows, unknown and damaged lines: %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- interface level: the real voltage of the guitar at the amp, gate and meter as before
    if (section()) {
        std::printf("\n== Interface level\n");
        AmpParams p = factorySettings(findPreset("Edge of Breakup")), set = p;
        p[kGate] = set[kGate] = -45;
        set[kInterface] = 12.0f;   // 12 dBu = 4.36 V peak
        std::vector<float> loud = guitar, l0, r0, l, r;
        const double gain = 0.7746 * std::sqrt(2.0) * dbToGain(12.0);
        for (float& x : loud) x = static_cast<float>(x * gain);
        AmpParams q = p;
        q[kGate] = static_cast<float>(p[kGate] + 20.0 * std::log10(gain));
        g_eng.setParams(q);   // prepare() starts with these settings, nothing glides
        render(q, loud, 48000.0, l0, r0);        // the same voltages without the setting
        g_eng.setParams(set);
        render(set, guitar, 48000.0, l, r);
        const double meter = g_eng.inputNoiseDb();
        g_eng.setParams(p);
        render(p, guitar, 48000.0, r0, r);
        double d = 0, e = 0;
        for (size_t i = 0; i < l.size(); ++i) { d += (l[i] - l0[i]) * (l[i] - l0[i]); e += l0[i] * l0[i]; }
        const double diff = 10 * std::log10(d / e + 1e-20);
        AmpParams kept = set;
        applyPreset(kept, findPreset("Bluesglow Default"));
        const bool ok = std::fabs(gain - 4.36) < 0.01 && std::fabs(fullScaleVolts(12.0) - gain) < 1e-9 && fullScaleVolts(0.0) == 1.0
            && diff < -80.0 && meter == g_eng.inputNoiseDb() && kept[kInterface] == 12.0f;
        std::printf("   12 dBu: %.2f V at full scale, difference to a signal of that level %.0f dB, input display %s, presets keep it: %s\n",
                    fullScaleVolts(12.0), diff, meter == g_eng.inputNoiseDb() ? "unchanged" : "CHANGED", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- meters: a window that looks at them five times a second still sees the peak (AUTO sets INPUT by it), then they fall
    if (section()) {
        std::printf("\n== Meters\n");
        AmpParams p = factorySettings(findPreset("Bluesglow Default"));
        p[kInput] = 0.0f;
        g_eng.setParams(p);
        g_eng.reset();
        std::vector<float> in(48000, 0.0f), l(in.size()), r(in.size());
        for (int i = 0; i < 240; ++i) in[static_cast<size_t>(i)] = static_cast<float>(dbToGain(-15.0) * std::sin(2.0 * kPi * i / 48.0));   // 5 ms
        float in200 = 0.0f, out = -120.0f, out200 = 0.0f;
        for (size_t i = 0; i + 64 <= in.size(); i += 64) {
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            if (i < 4800) out = std::fmax(out, g_eng.outputLevelDb());
            if (i == 9600) in200 = g_eng.inputLevelDb();
            if (i == 9600) out200 = g_eng.outputLevelDb();
        }
        const float end = g_eng.inputLevelDb();
        const bool ok = std::fabs(in200 + 15.0f) < 0.1f && out200 > out - 0.1f && end < -30.0f && end > -36.0f;
        std::printf("   note at -15 dBFS: input meter %.2f dB after 0.2 s, %.1f after 1 s; output meter %+.2f dB after 0.2 s: %s\n", in200, end, out200 - out, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- settings of older versions: the knobs had other scales, the engine plays what they stood for
    if (section()) {
        std::printf("\n== Settings from before 9.0 and before 13.0\n");
        bool ok = true;
        for (int m = 0; m < kNumAmps; ++m)
            for (float master : { 0.0f, 3.0f, 5.0f, 7.0f, 10.0f }) {
                double before = -1.0;
                for (int g = 0; g <= 100; ++g) {   // rises all the way, without jumps (steep only where next to nothing gets through), and stays on the knob
                    const double now = scales::matchedGain(m, 0.1 * g, static_cast<double>(master));
                    ok &= now >= before && now <= 10.0 && (g == 0 ? now == 0.0 : now - before < (g > 10 ? 0.35 : 0.75));
                    before = now;
                }
            }
        for (int m : { 4, 5 }) ok &= scales::matchedGain(m, 6.3, 7.0) == 6.3;   // these have not changed
        // the Gold ODS stays in the channel it was in
        ok &= scales::matchedGain(2, 5.0, 7.0) == 5.0 && goldPots(0.5).overdrive == 0.0 && goldPots(0.55).overdrive == 1.0;
        const AmpParams first = factorySettings(0);
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
            if (std::fabs(first[i] - AmpParams()[i]) > 1e-4f) { std::printf("   %s: default %g, preset 0 %g\n", kParamInfo[i].symbol, AmpParams()[i], first[i]); ok = false; }

        // from 9.0 to 12.x: after the conversion every pot is open as far as before, wherever it stood
        double off = 0.0;
        const auto differ = [&](double now, double was) { off = std::max(off, std::fabs(now - was) / std::max(was, 0.01)); };
        for (int m = 0; m < kNumAmps; ++m)
            for (int k = 0; k <= 20; ++k) {
                AmpParams p;
                setScales(p, 2);
                p[kAmpModel] = static_cast<float>(m);
                const float knob = 0.5f * static_cast<float>(k);
                for (int id : { kGain, kTreble, kMiddle, kBass, kMaster, kSpring, kTremSpeed, kTremDepth, kEchoMix, kBoostGain, kGain2 }) p[id] = knob;
                const AmpParams was = p;
                useNewScales(p);
                const double x = 0.1 * knob;
                const scales2::Curves& c = scales2::curves(m);
                if (m != 2) differ(potShare(0.1 * p[kGain], ampPots(m).volume), scales2::share(x, c.volume));
                else ok &= x < 0.5 || p[kGain] == was[kGain];
                differ(potShare(0.1 * p[kTreble], ampPots(m).treble), scales2::share(x, c.treble));
                differ(potShare(0.1 * p[kBass], ampPots(m).bass), scales2::share(x, c.bass));
                differ(masterShare(0.1 * p[kMaster], m), scales2::master(x, m));
                if (x > 0.21) differ(ckt::OptoTremolo::speedHz(0.1 * p[kTremSpeed]), scales2::tremoloHz(x));
                if (k > 0) differ(PureBoost::kGainDb + 20 * std::log10(0.1 * p[kBoostGain]), 24.0 * x);
                ok &= !onOldScales(p);
            }
        std::printf("   pots of all amps, converted from 12.x: open as before, off by %.1f %% at most\n", 100 * off);
        ok &= off < 0.02;
        {   // the BB voice of the Screamer: the Velvet Breaker, in its place
            AmpParams p;
            setScales(p, 2);
            p[kLegacyTsMode] = 1; p[kTsOn] = 1; p[kTsDrive] = 3.3f; p[kTsTone] = 6.6f; p[kTsLevel] = 7.7f;
            p[kOrderScreamer] = 3; p[kOrderFuzz] = 4;
            const PedalOrder was = pedalOrder(p);
            useNewScales(p);
            const PedalOrder is = pedalOrder(p);
            ok &= p[kBreakerOn] == 1 && p[kBreakerGain] == 3.3f && p[kBreakerTone] == 6.6f && p[kBreakerVolume] == 7.7f && p[kTsOn] == 0
                && is.size() == was.size() && is.find(kPedalScreamer) < 0 && is.find(kPedalBreaker) == was.find(kPedalScreamer);
        }

        // which of the two parameters says so depends on the version: 6.3 and before, 7.0 to 8.1, 9.0 to 12.x
        AmpParams old;
        old[kAmpModel] = 2; old[kAmpBModel] = 0; old[kAmpBOn] = 1;
        old[kGain] = 6.0f; old[kAmpBGain] = 5.0f; old[kTreble] = old[kMiddle] = old[kBass] = 5.0f;
        for (int k = 0; k < 4; ++k) {
            AmpParams p = old;
            p[kLegacyEngine] = k >= 2 ? 2.0f : 1.0f;
            p[kLegacyCircuit] = k == 0 || k == 3 ? 2.0f : 1.0f;
            AmpParams q = p, twice = p, kept = p;
            useNewScales(q);
            useNewScales(twice); useNewScales(twice);
            convertScales(kept);
            ok &= onOldScales(p) && !onOldScales(q) && std::fabs(q[kGain] - (k == 3 ? 6.0f : 6.5f)) < 1e-3f && std::fabs(q[kTreble] - (k == 3 ? 5.0f : 3.5f)) < 1e-3f
                && std::fabs(potShare(0.1 * q[kMiddle], kTaperA) - scales2::share(0.5, 3.5)) < 1e-3
                && std::fabs(kept[kAmpBGain] - std::round(10.0f * q[kAmpBGain]) / 10.0f) < 1e-5f;
            for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) ok &= twice[i] == q[i];
            // the engine turns them itself, and the project keeps its values
            std::vector<float> x(guitar.begin(), guitar.begin() + 48000), l, r, l2, r2;
            g_eng.setParams(p);   // prepare() starts with these settings, nothing glides
            render(p, x, 48000.0, l, r);
            ok &= g_eng.param(kGain) == p[kGain] && g_eng.param(kLegacyCircuit) == p[kLegacyCircuit];
            g_eng.setParams(q);
            render(q, x, 48000.0, l2, r2);
            ok &= l == l2 && r == r2;
            applyPreset(p, findPreset("Golden Lead"));   // a preset brings the new scales with it
            for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) ok &= isGlobalParam(i) || p[i] == factorySettings(findPreset("Golden Lead"))[i];
            ok &= !onOldScales(p);
        }
        std::printf("   the knobs are converted, played alike, and presets bring the new scales: %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- A/B compare: the slot that is not playing survives as text, also a damaged one
    if (section()) {
        CompareSlot a, b;
        a.used = true;
        a.params = factorySettings(findPreset("Golden Lead"));
        a.params[kEq800] = -3.5f; a.params[kSpeakerDrive] = 6.25f; a.params[kInput] = 7.0f;
        a.params[kGain] = 4.0f;   // (at its end the scales are the same)
        a.preset = "factory/Golden Lead";
        a.irFile = "/home/me/my = best.wav";
        int active = 0;
        const std::string text = compareText(1, a);
        readCompareText(text, active, b);
        bool ok = active == 1 && b.used && b.preset == a.preset && b.irFile == a.irFile;
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i)
            ok &= std::fabs(b.params[i] - (isGlobalParam(i) ? AmpParams()[i] : a.params[i])) < 1e-4f;
        // up to 8.1 the text does not tell the scales of the knobs
        std::string before9 = text;
        for (const char* mark : { "engine=2\n", "circuit=3\n" }) {
            const size_t at = before9.find(mark);
            if (at == std::string::npos) { ok = false; break; }
            before9.erase(at, std::strlen(mark));
        }
        readCompareText(before9, active, b);
        AmpParams old = a.params;
        setScales(old, 1);
        convertScales(old);
        ok &= !onOldScales(a.params) && b.used && !onOldScales(b.params) && std::fabs(b.params[kGain] - old[kGain]) < 1e-3f && old[kGain] != a.params[kGain];
        for (const char* t : { "", "active=B", "active=B\n\n=\nxyz", "active=B\ngain=\nvolume=abc\n" }) {
            readCompareText(t, active, b);
            ok &= active == 0 && !b.used;
        }
        for (size_t n = 0; n < text.size(); n += 7) {   // cut off anywhere: only valid values
            readCompareText(text.substr(0, n) + "=9e99\n", active, b);
            for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) ok &= b.params[i] >= kParamInfo[i].min && b.params[i] <= kParamInfo[i].max;
        }
        std::printf("\n== A/B compare: stored as text and read back, damaged text: %s\n", ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- SPEAKER DRIVE: close to the same level, and 0 is the linear speaker again
    if (section()) {
        std::printf("\n== Speaker Drive\n");
        bool ok = true;
        double largest = 0;
        for (const char* name : { "Bluesglow Default", "Cranked Vintage", "British Blues - Woman Tone", "Modern Blues - Half-Time Groove", "Texas Lead" }) {
            AmpParams p = factorySettings(findPreset(name));
            std::vector<float> l0, l, r;
            render(p, guitar, 48000.0, l0, r);
            double db[2];
            for (int k = 0; k < 2; ++k) {
                p[kSpeakerDrive] = k ? 10.0f : 5.0f;
                render(p, guitar, 48000.0, l, r);
                db[k] = rmsDb(l) - rmsDb(l0);
            }
            ok &= std::fabs(db[0]) < 1.0 && std::fabs(db[1]) < 4.0 && l != l0;
            largest = std::max(largest, std::fabs(db[0]));
            std::printf("   %-32s level at 5: %+.2f dB, at 10: %+.2f dB\n", name, db[0], db[1]);
        }
        std::printf("   largest change of the level at 5: %.2f dB %s\n", largest, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // ---- the spring tanks: convolution and filters give the response that was calculated from the
    // physics of the springs, at every sample rate, and this response is close to that of real tanks
    if (section()) {
        std::printf("\n== Spring tanks\n");
        bool ok = true;
        // H(f) of a signal from t = 0 on
        auto spectrum = [](const std::vector<double>& h, double fs, double f) {
            std::complex<double> s;
            const std::complex<double> step = std::polar(1.0, -2 * kPi * f / fs);
            std::complex<double> w = 1.0;
            for (size_t i = 0; i < h.size(); ++i) {
                if (i % 1024 == 0) w = std::polar(1.0, -2 * kPi * f * static_cast<double>(i) / fs);
                s += h[i] * w;
                w *= step;
            }
            return s;
        };
        // What was measured at real tanks (docs/amps.md): passage of low notes through the first and the last
        // spring in ms, transition frequency in Hz, decay at 1 kHz in s, power per Hz at 3, 4 and 5 kHz against
        // that around 1 kHz in dB (only known for the first one)
        struct Real { double first, last, fc, decayMin, decayMax, tone[3]; };
        const Real reals[kNumSpringTanks] = { { 29.9, 37.2, 6400.0, 2.0, 2.65, { -1.4, -4.6, -12.3 } }, { 25.2, 31.3, 4300.0, 1.9, 2.6, {} },
                                              { 23.0, 28.2, 4250.0, 1.6, 2.3, {} } };
        // when a tone arrives: group delay of the bending wave on a helix, passage of low notes = 1
        auto stretched = [](double x) {   // x: frequency relative to the transition frequency
            auto law = [](double b) { return b * (1.0 - b * b) / std::sqrt(1.0 + b * b); };
            const double top = 0.485868271;
            double a = 0.0, b = top;
            for (int i = 0; i < 60; ++i) { const double c = 0.5 * (a + b); (law(c) < x * law(top) ? a : b) = c; }
            return 2e-5 / (law(a + 1e-5) - law(a - 1e-5));
        };
        // a guitar for all three: 1/f noise through the driver stage
        std::vector<double> noise(4 * 48000);
        {
            ckt::ReverbDriverBlock d;
            d.build(ckt::ReverbDriverBlock::Config(), 1.0 / 48000.0);
            d.initDC(400.0);
            uint32_t seed = 1;
            double pole[3] = {};
            for (double& v : noise) {
                seed = seed * 1664525u + 1013904223u;
                const double w = static_cast<double>(seed) / 4294967296.0 - 0.5;
                pole[0] = 0.99765 * pole[0] + 0.0990460 * w; pole[1] = 0.96300 * pole[1] + 0.2965164 * w; pole[2] = 0.57000 * pole[2] + 1.0526913 * w;
                v = d.process(0.2 * (pole[0] + pole[1] + pole[2] + 0.1848 * w), 400.0);
            }
        }
        double loud[kNumSpringTanks] = {};
        for (int t = 0; t < kNumSpringTanks; ++t) {
            const std::vector<double> calc = SpringTankSet::response(t, 12000.0, 0.0);
            double worst = 0.0;
            for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
                SpringReverb s;
                s.setTank(t);
                s.prepare(fs);
                std::vector<double> h(static_cast<size_t>(3.0 * fs));
                for (size_t i = 0; i < h.size(); ++i) h[i] = s.processDriven(i == 0 ? 1.0 : 0.0);
                Biquad low;   // the coupling behind the tank is not part of it
                low.setHighpass(fs, 180.0, 0.707);
                for (double f : { 200.0, 440.0, 1000.0, 2000.0, 3000.0, 3900.0 }) {
                    const std::complex<double> z = std::polar(1.0, -2 * kPi * f / fs);
                    const std::complex<double> hp = (low.b0 + z * (low.b1 + z * low.b2)) / (1.0 + z * (low.a1 + z * low.a2));
                    const std::complex<double> want = spectrum(calc, 12000.0, f) * hp;
                    worst = std::max(worst, std::abs(spectrum(h, fs, f) - want) / std::abs(want));
                }
            }
            const Real& real = reals[t];
            // the first echo is a chirp: when the bands arrive, and how fast the tank decays
            auto band = [&](double f, double width) {
                Biquad a, b;
                a.setHighpass(12000.0, f / width, 0.707);
                b.setLowpass(12000.0, f * width, 0.707);
                std::vector<double> e(calc.size());
                for (size_t i = 0; i < calc.size(); ++i) { const double v = b.process(a.process(calc[i])); e[i] = v * v; }
                return e;
            };
            auto arrival = [&](double f) {   // loudest moment of the first passage
                const std::vector<double> e = band(f, 1.1);
                const int from = static_cast<int>(0.020 * 12000), to = static_cast<int>((f < 2000 ? 0.055 : 0.085) * 12000);
                int at = from;
                for (int i = from; i < to; ++i) if (e[i] > e[at]) at = i;
                return at / 12.0;
            };
            const std::vector<double> e = band(1000.0, 1.4);
            double sum = 0.0;
            std::vector<double> rest(e.size());
            for (size_t i = e.size(); i-- > 0;) rest[i] = sum += e[i];
            size_t t5 = 0, t35 = 0;
            while (rest[t5] > sum * 0.316) ++t5;
            while (rest[t35] > sum * 0.001) ++t35;
            const double decay = static_cast<double>(t35 - t5) / 12000.0 * 60.0 / 25.0;
            bool good = worst < 0.02 && decay > real.decayMin && decay < real.decayMax;
            double arrives[4] = {};
            for (int k = 0; k < 4; ++k) {
                const double f = std::vector<double> { 600.0, 1500.0, 2400.0, 3000.0 }[k], x = stretched(f / real.fc);
                arrives[k] = arrival(f);
                good &= arrives[k] > real.first * x - 1.5 && arrives[k] < real.last * x + 1.5;   // one of the springs
            }
            // tone, third octaves
            auto perHz = [&](double f) {
                double p = 0.0;
                for (int k = 0; k < 40; ++k) p += std::norm(spectrum(calc, 12000.0, f * std::pow(2.0, (k - 19.5) / 120.0)));
                return 10 * std::log10(p / 40);
            };
            const double mid = (perHz(700.0) + perHz(1000.0) + perHz(1500.0)) / 3.0, tone[3] = { perHz(3000.0) - mid, perHz(4000.0) - mid, perHz(5000.0) - mid };
            if (real.tone[0] < 0.0) for (int k = 0; k < 3; ++k) good &= std::fabs(tone[k] - real.tone[k]) < 2.5;
            SpringReverb s;
            s.setTank(t);
            s.prepare(48000.0);
            for (double v : noise) { const double y = s.processDriven(v); loud[t] += y * y; }
            const double level = 10 * std::log10(loud[t] / loud[0]);
            good &= std::fabs(level) < 1.0;
            std::printf("   %-8s first echo at 600 Hz %.1f, 1.5 kHz %.1f, 2.4 kHz %.1f, 3 kHz %.1f ms, decay %.2f s, 3 / 4 / 5 kHz %.1f / %.1f / %.1f dB, level %+.1f dB, deviation of the engine %.2f %% %s\n",
                        kSpringTankLabels[t], arrives[0], arrives[1], arrives[2], arrives[3], decay, tone[0], tone[1], tone[2], level, 100 * worst, good ? "ok" : "FAIL");
            ok &= good;
        }
        // to another tank and back before the springs have fallen silent: rings on as if nothing had happened
        SpringReverb a, b;
        a.prepare(48000.0);
        b.prepare(48000.0);
        double differs = 0.0, rings = 0.0;
        for (int i = 0; i < 24000; ++i) {
            if (i == 4800) b.setTank(kTankThreeShort);
            if (i == 4896) b.setTank(kTankTwoLong);
            const double x = i < 2400 ? std::sin(0.1 * i) : 0.0, u = a.processDriven(x), v = b.processDriven(x);
            if (i < 9600) continue;
            differs = std::max(differs, std::fabs(u - v));
            rings = std::max(rings, std::fabs(u));
        }
        const bool back = rings > 0.0 && differs < 1e-3 * rings;
        std::printf("   to another tank and back within 2 ms: %s\n", back ? "ok" : "FAIL");
        if (!ok || !back) ++failures;
    }

    // ---- quality switching while playing stays click-free and keeps the level
    if (section()) {
        AmpParams p = factorySettings(findPreset("Edge of Breakup"));
        std::vector<float> l, r;
        render(p, guitar, 48000.0, l, r);
        const double a = rmsDb(l);
        p[kQuality] = 1;
        render(p, guitar, 48000.0, l, r);
        const double b = rmsDb(l);
        std::printf("\n== Quality High: rms %.2f vs %.2f dB (x%d) -> %s\n", a, b, g_eng.oversamplingFactor(),
                    std::fabs(a - b) < 0.3 ? "ok" : "MISMATCH");
        if (std::fabs(a - b) >= 0.3 || g_eng.oversamplingFactor() != 8) ++failures;
        p[kQuality] = 2;
        render(p, guitar, 48000.0, l, r);
        const double c = rmsDb(l);
        std::printf("== Quality Eco: rms %.2f vs %.2f dB (x%d) -> %s\n", a, c, g_eng.oversamplingFactor(),
                    std::fabs(a - c) < 0.3 ? "ok" : "MISMATCH");
        if (std::fabs(a - c) >= 0.3 || g_eng.oversamplingFactor() != 2) ++failures;
    }

    // ---- sleep: silence costs nothing, tails ring out, no attack is lost.
    // The reference hears a tone of -126 dBFS at the end of the audio band in the
    // pauses: too soft to matter, but enough to keep it awake
    auto sleepInput = [&](double pause, bool awake, double noise) {
        const int a = 24000, b = a + static_cast<int>(pause * 48000.0) + 13;   // wakes within a control interval
        std::vector<float> x(static_cast<size_t>(b + 24000));
        uint32_t seed = 99;
        for (int i = 0; i < static_cast<int>(x.size()); ++i) {
            if (i < a) x[i] = guitar[i] * static_cast<float>(std::min(1.0, (a - i) / 480.0));
            else if (i >= b) x[i] = guitar[i - b];
            else if (awake) x[i] = i & 1 ? 5e-7f : -5e-7f;
            seed = seed * 1664525u + 1013904223u;
            x[i] += static_cast<float>(noise * ((seed >> 9) / 4194304.0 - 1.0));
        }
        return x;
    };
    auto sleepLevel = [](const std::vector<float>& x, int a, int b) {
        double q = 0;
        for (int i = a; i < b; ++i) q += x[i] * x[i];
        return 10 * std::log10(q / (b - a) + 1e-30);
    };
    // with the parameters known before prepare() the circuits are settled from the
    // first sample on, whatever ran before: only then two renders can be compared
    auto freshRender = [&](const AmpParams& p, const std::vector<float>& x, std::vector<float>& l, std::vector<float>& r) {
        g_eng.setParams(p);
        render(p, x, 48000.0, l, r);
    };
    for (int m = 0; m < numModels; ++m) {
        if (!mine(m)) continue;
        AmpParams p; p[kAmpModel] = static_cast<float>(m); p[kGain] = 4; p[kSpring] = 0; p[kGate] = -90;
        p[kDelayOn] = p[kVerbOn] = 0;
        const double pause = 6.0;
        const std::vector<float> in = sleepInput(pause, false, 0.0);
        const int N = static_cast<int>(in.size()), b = N - 24000;
        std::vector<float> l0, r0, l(in.size()), r(in.size());
        freshRender(p, sleepInput(pause, true, 0.0), l0, r0);
        const bool refAwake = !g_eng.ampAsleep();
        g_eng.setParams(p);
        g_eng.prepare(48000.0);
        g_eng.setParams(p);
        double play = 0, sleep = 0;
        std::vector<double> pauses;   // time of each block of the last half second
        bool asleep = false;
        for (int i = 0; i < N; i += 64) {
            const auto t0 = std::chrono::steady_clock::now();
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(64, N - i));
            const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            if (i < 24000) play += sec / 0.5;
            if (i >= b - 24000 && i < b - 64) { pauses.push_back(sec); asleep = g_eng.asleep(); }
        }
        // the clock also runs while the computer is busy with another program. That hits single blocks: the four
        // slowest of 375 do not count. An amp that is not asleep is slow in all of them
        std::sort(pauses.begin(), pauses.end());
        for (size_t i = 0; i + 4 < pauses.size(); ++i) sleep += pauses[i] / 0.5;
        double tail = 0, out = 0, step = 0, step0 = 0;
        for (int i = 24000; i < b; ++i) tail = std::max(tail, (double)std::fabs(l[i] - l0[i]));
        for (int i = b - 24000; i < b; ++i) out = std::max(out, (double)std::fabs(l[i]));
        for (int i = b - 48; i < b + 240; ++i) {
            step = std::max(step, (double)std::fabs(l[i] - l[i - 1]));
            step0 = std::max(step0, (double)std::fabs(l0[i] - l0[i - 1]));
        }
        const double attack = sleepLevel(l, b, b + 960) - sleepLevel(l0, b, b + 960), chord = sleepLevel(l, b, N) - sleepLevel(l0, b, N);
        const bool good = refAwake && asleep && out == 0.0 && tail < dbToGain(-70.0) && std::fabs(attack) < 0.2 && std::fabs(chord) < 0.2
                          && step < 1.2 * step0 && sleep < 0.1 * play;
        std::printf("\n== Sleep, %s: %s, load %.2f %% (playing %.1f %%), pause differs by %.0f dBFS, attack %+.2f dB, chord %+.2f dB, step x%.2f %s\n",
                    kAmpLabels[m], asleep ? "asleep" : "awake", 100 * sleep, 100 * play, 20 * std::log10(tail + 1e-12), attack, chord,
                    step / step0, good ? "ok" : "FAIL");
        if (!good) ++failures;
    }
    {   // every kind of tail is played to its end
        struct Tail { const char* name; int on; double pause; };
        const Tail tails[] = { { "spring reverb", -1, 6 }, { "delay", kDelayOn, 9 }, { "hall", kVerbOn, 9 }, { "Bucket Echo", kEchoOn, 9 }, { "user IR of 1 s", kCabinet, 6 } };
        for (const Tail& t : tails) {
            if (!section()) continue;
            AmpParams p; p[kGain] = 3; p[kSpring] = t.on < 0 ? 8.0f : 0.0f; p[kGate] = -90; p[kDelayOn] = p[kVerbOn] = 0;
            p[kDelayTime] = 400; p[kDelayFeedback] = 2; p[kDelayMix] = 6; p[kVerbType] = 1; p[kVerbDecay] = 5; p[kVerbMix] = 6;
            p[kEchoTime] = 400; p[kEchoRepeats] = 2; p[kEchoMix] = 7;
            std::vector<float> h;
            if (t.on == kCabinet) {
                h.assign(48000, 0.0f);
                h[0] = 0.5f; h[47000] = 0.4f;   // an echo at its very end
                p[kCabinet] = Cabinet::kUser;
            } else if (t.on >= 0) {
                p[t.on] = 1;
            }
            g_eng.setUserIr(h.empty() ? nullptr : h.data(), static_cast<int>(h.size()));
            std::vector<float> l0, r0, l, r;
            const std::vector<float> in = sleepInput(t.pause, false, 0.0);
            freshRender(p, sleepInput(t.pause, true, 0.0), l0, r0);
            freshRender(p, std::vector<float>(in.begin(), in.end() - 24000 - 64), l, r);
            const bool asleep = g_eng.asleep();
            double d = 0;
            for (size_t i = 0; i < l.size(); ++i) d = std::max(d, (double)std::max(std::fabs(l[i] - l0[i]), std::fabs(r[i] - r0[i])));
            const bool good = asleep && d < dbToGain(-70.0);
            std::printf("\n== Sleep, %s: largest difference to the engine kept awake %.0f dBFS, then %s %s\n", t.name,
                        20 * std::log10(d + 1e-12), asleep ? "asleep" : "awake", good ? "ok" : "FAIL");
            if (!good) ++failures;
            g_eng.setUserIr(nullptr, 0);
        }
    }
    if (section()) {   // falling asleep and waking up do not depend on the buffer size
        AmpParams p = factorySettings(findPreset("Golden Lead"));
        p[kGate] = -70; p[kDelayFeedback] = 1; p[kVerbDecay] = 1;
        const std::vector<float> in = sleepInput(7.0, false, 1e-5);   // noise below the gate
        const int N = static_cast<int>(in.size());
        std::vector<float> l[3], r[3];
        bool ok = true, slept = false;
        double noise = -120;
        const int sizes[] = { 64, 37, 1024 };
        for (int k = 0; k < 3; ++k) {
            l[k].assign(in.size(), 0.0f); r[k].assign(in.size(), 0.0f);
            g_eng.setParams(p);
            g_eng.prepare(48000.0);
            g_eng.setParams(p);
            for (int i = 0; i < N; i += sizes[k]) {
                g_eng.process(in.data() + i, l[k].data() + i, r[k].data() + i, std::min(sizes[k], N - i));
                if (g_eng.asleep()) { slept = true; noise = g_eng.inputNoiseDb(); }
            }
            ok &= l[k] == l[0] && r[k] == r[0];
        }
        const bool good = ok && slept && std::fabs(noise + 100.0) < 6.0;   // LEARN still hears the noise
        std::printf("\n== Sleep behind the gate: %s, noise display %.0f dBFS, buffers of 64/37/1024 %s %s\n", slept ? "asleep" : "awake",
                    noise, ok ? "identical" : "DIFFER", good ? "ok" : "FAIL");
        if (!good) ++failures;
    }
    if (section()) {   // controls while asleep: the amp follows, silently, and sleeps again
        AmpParams p; p[kGain] = 4; p[kGate] = -90; p[kSpring] = 0; p[kDelayOn] = p[kVerbOn] = 0;
        const std::vector<float> zero(4800, 0.0f), note(guitar.begin(), guitar.begin() + 24000);
        std::vector<float> l(24000), r(24000), l0, r0;
        g_eng.setParams(p);
        g_eng.prepare(48000.0);
        g_eng.setParams(p);
        double peak = 0;
        auto rest = [&](int tenths) {
            for (int i = 0; i < tenths; ++i) {
                g_eng.process(zero.data(), l.data(), r.data(), 4800);
                for (int k = 0; k < 4800; ++k) peak = std::max(peak, (double)std::fabs(l[k]));
            }
        };
        rest(60);
        bool ok = g_eng.asleep();
        p[kGain] = 7; p[kBass] = 8; p[kVariac] = 6; p[kSpring] = 4;
        g_eng.setParams(p);
        rest(1);
        ok &= !g_eng.ampAsleep();
        rest(60);
        ok &= g_eng.asleep();
        p[kAmpModel] = 2; p[kDelayOn] = 1;   // another amp
        g_eng.setParams(p);
        rest(80);
        ok &= g_eng.asleep() && peak < dbToGain(-60.0);
        g_eng.process(note.data(), l.data(), r.data(), 24000);
        std::vector<float> x(48000, 0.0f);
        x.insert(x.end(), note.begin(), note.end());
        freshRender(p, x, l0, r0);
        const double d = sleepLevel(l, 0, 24000) - sleepLevel(l0, 48000, 72000);
        const bool good = ok && std::fabs(d) < 0.2;
        std::printf("\n== Sleep and controls: loudest sound without input %.0f dBFS, afterwards %+.2f dB against a fresh start %s\n",
                    20 * std::log10(peak + 1e-12), d, good ? "ok" : "FAIL");
        if (!good) ++failures;
    }
    if (section()) {   // delay and reverb switched off and on again: nothing old comes back
        AmpParams p; p[kGain] = 3; p[kSpring] = 0; p[kDelayOn] = p[kVerbOn] = 1; p[kDelayFeedback] = 3; p[kVerbDecay] = 2; p[kGate] = -60;
        const std::vector<float> in = sleepInput(12.0, false, 1e-5);
        std::vector<float> l(in.size()), r(in.size());
        g_eng.setParams(p);
        g_eng.prepare(48000.0);
        g_eng.setParams(p);
        double after = 0;
        for (int i = 0; i + 48 <= static_cast<int>(in.size()) - 24000; i += 48) {
            const float on = i < 24000 || i > 48000 * 10 ? 1.0f : 0.0f;
            p[kDelayOn] = p[kVerbOn] = on;
            g_eng.setParams(p);
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, 48);
            if (i > 48000 * 10) for (int k = i; k < i + 48; ++k) after = std::max(after, (double)std::fabs(l[k]));
        }
        const double ring = sleepLevel(l, 24000 + 14400, 24000 + 24000);   // rings on when switched off
        const bool good = after < dbToGain(-70.0) && ring > -60.0;
        std::printf("\n== Delay and reverb off and on: tail after switching off %.0f dBFS, after switching on again %.0f dBFS %s\n",
                    ring, 20 * std::log10(after + 1e-12), good ? "ok" : "FAIL");
        if (!good) ++failures;
    }

    // ---- CPU benchmark, everything on (with --part: run it alone, --cpu)
    if (!partial) {
        const double fs = 48000;
        const int n = static_cast<int>(fs * 10);
        std::vector<float> in(n), l(n), r(n);
        for (int i = 0; i < n; ++i) in[i] = guitar[i % guitar.size()];
        std::vector<float> irRaw(24000);   // 0.5 s
        for (size_t i = 0; i < irRaw.size(); ++i) irRaw[i] = static_cast<float>(std::exp(-double(i) / 3000.0) * std::sin(double(i) * 0.2));
        const std::vector<float> h = prepareIr(irRaw, 48000.0, 48000.0);
        for (int run = 1; run < 5; ++run) {
            const int q = run == 2 ? 1 : (run == 3 ? 2 : 0);
            g_eng.prepare(fs);
            AmpParams p = factorySettings(findPreset("Golden Lead"));   // OD stages, delay, hall
            p[kCompOn] = 1; p[kTsOn] = 1; p[kHorseOn] = 1; p[kEqOn] = 1; p[kTremDepth] = 3; p[kSpring] = 3; p[kMicDistance] = 6;
            p[kWahOn] = 1; p[kWahMode] = 1; p[kFuzzOn] = 1; p[kVibeOn] = 1; p[kBoostOn] = 1; p[kEchoOn] = 1; p[kTunerOn] = 1; p[kTunerMute] = 0;
            p[kQuality] = static_cast<float>(q);
            p[kCabinet] = Cabinet::kUser;
            if (run == 4) { p[kAmpBOn] = 1; p[kPitchOn] = 1; p[kPitchShift] = -2; p[kDoublerOn] = 1; }
            g_eng.setUserIr(h.data(), static_cast<int>(h.size()));
            g_eng.setParams(p);
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; i += 64) g_eng.process(in.data() + i, l.data() + i, r.data() + i, std::min(64, n - i));
            const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("\n== CPU %s (everything on, %zu tap IR, tuner): 10 s @48 kHz in %.3f s -> %.2f %% of one core (x%d)",
                        run == 4 ? "dual amp + transpose + doubler" : "single amp",
                        h.size(), sec, 100.0 * sec / 10.0, g_eng.oversamplingFactor());
        }
        std::printf("\n");
    }

    // ---- optional: render a DI file through all presets
    if (argc > 1 && !cpuOnly && !partial) {
        std::vector<float> in; double fs = 48000;
        std::string err;
        if (!bf::readWav(argv[1], in, fs, err)) { std::printf("cannot read %s: %s\n", argv[1], err.c_str()); return 1; }
        for (int i = 0; i < kNumPresets; ++i) {
            std::vector<float> l, r;
            render(factorySettings(i), in, fs, l, r);
            std::string name = std::string("render_") + std::to_string(i) + ".wav";
            writeWav(name, l, fs);
            std::printf("wrote %s (%s)\n", name.c_str(), kPresets[i].name);
        }
    }

    std::printf("\n%s\n", failures ? "FAILED" : "ALL OK");
    return failures ? 1 : 0;
}
