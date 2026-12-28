// Bluesglow – the free order of the pedals, and the shelf for those that are not on the board
//
//   pedal_order_test            all checks
//   pedal_order_test sound      a part of them: sound, any, moving
//   pedal_order_test --cpu      only the load, with wah and compressor behind the others
#include "AmpEngine.hpp"
#include "Presets.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <string>
#include <vector>

using namespace bf;

static AmpEngine g_eng;
static int g_failures = 0;
static const char* const kNames[kNumPedals] = { "Wah", "Comp", "Fuzz", "Screamer", "Horse", "Boost", "Vibe", "Echo", "Treble", "Radio", "Breaker", "Octave" };

static void check(bool good, const std::string& what)
{
    std::printf("   %-92s %s\n", what.c_str(), good ? "ok" : "FAIL");
    if (!good) ++g_failures;
}
template <class... T> static std::string print(const char* f, T... v)
{
    char b[240];
    std::snprintf(b, sizeof b, f, v...);
    return b;
}
static std::string text(const PedalOrder& o)
{
    std::string s;
    for (int p : o) s += std::string(s.empty() ? "" : " ") + kNames[p];
    return s;
}
static uint32_t g_seed = 1;
static uint32_t dice(uint32_t n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }
template <class List> static PedalOrder board(const List& pedals)
{
    PedalOrder o;
    for (int p : pedals) o.putOn(p, static_cast<int>(o.size()));
    return o;
}
// n of all pedals, in any order
static PedalOrder shuffled(size_t n = kBoardRoom)
{
    std::vector<int> all(kNumPedals);
    std::iota(all.begin(), all.end(), 0);
    for (uint32_t i = kNumPedals - 1; i > 0; --i) std::swap(all[i], all[dice(i + 1)]);
    all.resize(n);
    return board(all);
}
static PedalOrder reversed(const PedalOrder& o)
{
    std::vector<int> all(o.begin(), o.end());
    std::reverse(all.begin(), all.end());
    return board(all);
}
// the usual board with one pedal somewhere else; -1: on the shelf
static PedalOrder with(int pedal, int place)
{
    PedalOrder o = pedalOrder(AmpParams());
    o.place(pedal, place);
    return o;
}
constexpr int kLast = kBoardRoom - 1;

// strummed chord and single notes, peak -15 dBFS
static std::vector<float> guitar(double fs, double seconds)
{
    std::vector<float> out(static_cast<size_t>(fs * seconds), 0.0f);
    uint32_t seed = 7;
    const double notes[] = { 82.4, 123.5, 164.8, 207.7, 246.9, 329.6, 440.0, 587.3, 392.0, 196.0 };
    int k = 0;
    for (double t = 0.0; t < seconds; t += k < 6 ? 0.012 : 0.31, ++k) {
        std::vector<double> line(static_cast<size_t>(fs / notes[k % 10]));
        for (double& v : line) { seed = seed * 1664525u + 1013904223u; v = (seed >> 9) / 4194304.0 - 1.0; }
        double last = 0.0;
        for (size_t i = static_cast<size_t>(t * fs), n = 0; i < out.size(); ++i, ++n) {
            double& v = line[n % line.size()];
            out[i] += static_cast<float>((k < 6 ? 0.4 : 1.0) * v);
            const double x = v;
            v = 0.4985 * (v + last);
            last = x;
        }
    }
    float peak = 0.0f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    for (float& v : out) v *= 0.178f / peak;
    return out;
}

static std::vector<float> render(const AmpParams& p, const std::vector<float>& in, double fs = 48000.0, int block = 64)
{
    std::vector<float> l(in.size()), r(in.size());
    g_eng.setParams(p);
    g_eng.prepare(fs);
    for (size_t i = 0; i < in.size(); i += static_cast<size_t>(block))
        g_eng.process(in.data() + i, l.data() + i, r.data() + i, static_cast<int>(std::min(static_cast<size_t>(block), in.size() - i)));
    l.insert(l.end(), r.begin(), r.end());
    return l;
}
static double level(const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    double s = 0.0;
    if (!to) to = x.size();
    for (size_t i = from; i < to; ++i) s += static_cast<double>(x[i]) * static_cast<double>(x[i]);
    return 10.0 * std::log10(s / static_cast<double>(to - from) + 1e-20);
}
static std::vector<double> bands(const std::vector<float>& x, double fs)
{
    std::vector<double> out;
    for (double f = 88.0; f < 7000.0; f *= 1.4142) {
        Biquad a, b;
        a.setLowpass(fs, 1.19 * f, 0.7);
        b.setHighpass(fs, 0.84 * f, 0.7);
        double s = 0.0;
        for (float v : x) { const double y = b.process(a.process(v)); s += y * y; }
        out.push_back(10.0 * std::log10(s / static_cast<double>(x.size()) + 1e-20));
    }
    return out;
}
static double furthest(const std::vector<double>& a, const std::vector<double>& b)
{
    double d = 0.0;
    for (size_t i = 0; i < a.size(); ++i) d = std::max(d, std::fabs(a[i] - b[i]));
    return d;
}
static AmpParams plain()
{
    AmpParams p;
    p[kGain] = 2; p[kSpring] = 0;
    return p;
}

// ---------------------------------------------------------------- the table and its rules
static void rules()
{
    std::printf("== Order out of the settings\n");
    AmpParams p;
    check(text(pedalOrder(p)) == "Wah Comp Boost Fuzz Screamer Horse Vibe Echo", "as delivered: " + text(pedalOrder(p)));
    p[kBoostPos] = 1;   // a project from before 11.0 always says which of the two
    check(text(pedalOrder(p)) == "Wah Comp Fuzz Screamer Horse Boost Vibe Echo", "an older project with the boost on Post: " + text(pedalOrder(p)));
    bool alone = true;
    for (int place = 1; place < 16; ++place) {   // by the host, without the window: its place counts at once
        AmpParams q;
        q[kOrderBoost] = static_cast<float>(place);
        const PedalOrder a = pedalOrder(q);
        q[kBoostPos] = 1;
        size_t at = 0;
        while (a[at] != kPedalBoost) ++at;
        size_t before = 0;
        for (int k = 0; k < kNumPedals; ++k)
            if (k != kPedalBoost && (q[kPedalPlaces[k].orderParam] < q[kOrderBoost] || (q[kPedalPlaces[k].orderParam] == q[kOrderBoost] && k < kPedalBoost))) ++before;
        alone = alone && at == before && a == pedalOrder(q);
    }
    check(alone, "a place of its own counts, whatever Pre / Post says");
    p = AmpParams();
    p[kOrderBoost] = kOnShelf;
    check(text(pedalOrder(p)) == "Wah Comp Fuzz Screamer Horse Vibe Echo" && pedalOrder(p).find(kPedalBoost) < 0, "the last place is the shelf: " + text(pedalOrder(p)));

    bool all = true;
    int n = 0;
    const auto comesBack = [&](const PedalOrder& o) {
        AmpParams q;
        q[kBoostPos] = static_cast<float>(n % 2);
        setPedalOrder(q, o);
        all = all && pedalOrder(q) == o;
        ++n;
    };
    std::array<int, kBoardRoom> eight;
    std::iota(eight.begin(), eight.end(), 0);
    do comesBack(board(eight)); while (std::next_permutation(eight.begin(), eight.end()));   // all 40320
    check(all && n == 40320, print("each of the %d orders of eight pedals comes back from its settings", n));
    for (int i = 0; i < 20000; ++i) comesBack(shuffled(dice(kBoardRoom + 1)));
    check(all, "so do 20000 boards by chance with none to eight of the ten");

    bool valid = true;
    for (int i = 0; i < 20000; ++i) {
        AmpParams q;
        for (const PedalPlace& t : kPedalPlaces) q[t.orderParam] = 1.0f + 0.25f * static_cast<float>(dice(61));
        q[kBoostPos] = static_cast<float>(dice(2));
        if (dice(2)) q[kOrderBoost] = 0;
        const PedalOrder a = pedalOrder(q);
        if (boostInFront(q) && a.find(kPedalBoost) >= 0) {   // right in front of the first drive pedal
            const size_t at = static_cast<size_t>(a.find(kPedalBoost));
            bool before = false;
            for (size_t k = 0; k < at; ++k) before = before || kPedalPlaces[a[k]].drive();
            bool drives = false;   // the only ones may be among those that do not fit
            for (int pedal : a) drives = drives || kPedalPlaces[pedal].drive();
            valid = valid && !before && (!drives || (at + 1 < a.size() && kPedalPlaces[a[at + 1]].drive()));
        }
        int wanted = 0, seen = 0;
        float last = 0.0f;
        for (int k = 0; k < kNumPedals; ++k) wanted += !onShelf(q, k);
        for (int pedal : a) last = std::max(last, placeValue(q, pedal));
        for (size_t k = 0; k < static_cast<size_t>(kNumPedals); ++k) seen |= 1 << a[k];
        valid = valid && seen == (1 << kNumPedals) - 1 && static_cast<int>(a.size()) == std::min(wanted, kBoardRoom);
        for (const int* k = a.shelf(); k != a.shelfEnd(); ++k) valid = valid && (onShelf(q, *k) || placeValue(q, *k) >= last);
    }
    check(valid, "any values give an order with each pedal once, also with two on the same place. Of more than eight the last ones stay on the shelf");

    {   // what the window does with them
        PedalOrder o = pedalOrder(AmpParams());
        o.place(kPedalTreble, 5);
        bool good = text(o) == "Wah Comp Boost Fuzz Screamer Treble Vibe Echo" && o.find(kPedalHorse) < 0;
        o.place(kPedalTreble, 0);
        good = good && text(o) == "Treble Wah Comp Boost Fuzz Screamer Vibe Echo";
        o.place(kPedalVibe, -1);
        good = good && text(o) == "Treble Wah Comp Boost Fuzz Screamer Echo" && o.usualPlace(kPedalRadio) == 1 && o.usualPlace(kPedalVibe) == 6 && o.usualPlace(kPedalHorse) == 6;
        o.place(kPedalRadio, 7);
        good = good && text(o) == "Treble Wah Comp Boost Fuzz Screamer Echo Radio" && text(o.usual()) == "Treble Radio Wah Comp Boost Fuzz Screamer Echo";
        for (int k = 0; k < kNumPedals; ++k) o.place(k, -1);
        good = good && o.size() == 0 && o.usualPlace(kPedalEcho) == 0 && o == PedalOrder();
        o.place(kPedalEcho, 0);
        check(good && text(o) == "Echo", "from the shelf onto the board, in place of another one, back again, down to an empty board");
    }

    AmpParams q;
    const PedalOrder older { kPedalWah, kPedalComp, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalBoost, kPedalVibe, kPedalEcho };
    bool same = sameOrderOfThoseOn(q, pedalOrder(q), older);
    q[kBoostOn] = q[kWahOn] = q[kVibeOn] = 1;
    same = same && sameOrderOfThoseOn(q, pedalOrder(q), older);
    q[kHorseOn] = 1;
    check(same && !sameOrderOfThoseOn(q, pedalOrder(q), older), "boost in front of the drive pedals or behind them: the same as long as none of those is on");
}

// ---------------------------------------------------------------- sound
static void sound()
{
    std::printf("\n== Sound\n");
    const std::vector<float> in = guitar(48000.0, 1.6);
    {   // boost: Pre is the same as its own place in front of the fuzz
        AmpParams a = plain();
        a[kBoostOn] = 1; a[kFuzzOn] = 1; a[kTsOn] = 1; a[kBoostPos] = 0;
        AmpParams b = a;
        setPedalOrder(b, pedalOrder(a));
        check(render(a, in) == render(b, in), "boost on Pre and moved there by hand: identical to the last bit");
    }
    // wah and compressor have two circuits, one for each sample rate: the same pedal
    for (int pedal : { kPedalWah, kPedalComp }) {
        AmpParams a = plain();
        a[kPedalPlaces[pedal].onParam] = 1;
        a[kWahPedal] = 7;
        AmpParams b = a;
        setPedalOrder(b, with(pedal, kLast));
        double most = 0.0;
        for (double fs : { 44100.0, 48000.0, 96000.0 }) {
            const std::vector<float> x = guitar(fs, 1.2);
            most = std::max(most, furthest(bands(render(a, x, fs), fs), bands(render(b, x, fs), fs)));
        }
        check(most < 0.6, print("%s in front and behind the others, which are off: at most %.2f dB apart in any half octave", kNames[pedal], most));
    }
    {   // the order is heard
        AmpParams a = plain();
        a[kWahOn] = 1; a[kFuzzOn] = 1; a[kWahPedal] = 5;
        AmpParams b = a;
        setPedalOrder(b, with(kPedalWah, kLast));
        const double d = furthest(bands(render(a, in), 48000.0), bands(render(b, in), 48000.0));
        check(d > 6.0, print("wah in front of the fuzz and behind it: up to %.1f dB apart", d));
    }
    {   // the fuzz feels the guitar only if nothing is between them
        AmpParams a = plain();
        a[kFuzzOn] = 1; a[kGuitarOn] = 1; a[kGuitarVolume] = 6; a[kVibeOn] = 1; a[kVibeIntensity] = 0;
        AmpParams b = a;
        setPedalOrder(b, with(kPedalVibe, 0));
        const double first = level(render(a, in)), behind = level(render(b, in));
        check(std::fabs(first - behind) > 1.0, print("guitar turned down: fuzz right at the guitar %.1f dB, behind the vibe %.1f dB", first, behind));
    }
    // so do both boosters
    for (int pedal : { kPedalTreble, kPedalRadio }) {
        AmpParams a = plain();
        a[kPedalPlaces[pedal].onParam] = 1; a[kGuitarOn] = 1; a[kVibeOn] = 1; a[kVibeIntensity] = 0;
        a[kTrebleBoost] = 3; a[kRadioInput] = 3; a[kRadioOutput] = 3;
        PedalOrder o = with(kPedalVibe, 0);
        o.place(pedal, 1);
        AmpParams b = a;
        setPedalOrder(b, o);
        o.move(1, 0);
        setPedalOrder(a, o);
        const double d = furthest(bands(render(a, in), 48000.0), bands(render(b, in), 48000.0));
        check(d > 1.5, print("%s right at the guitar and behind the vibe: up to %.1f dB apart", kNames[pedal], d));
    }
    {   // on the shelf no pedal is heard, whatever its switch says
        const std::vector<float> without = render(plain(), in);
        bool silent = true, heard = true;
        for (int pedal = 0; pedal < kNumPedals; ++pedal) {
            AmpParams a = plain();
            a[kPedalPlaces[pedal].onParam] = 1;
            for (float pos : { 0.0f, 1.0f }) {
                a[kBoostPos] = pos;
                setPedalOrder(a, with(pedal, -1));
                silent = silent && render(a, in) == without;
            }
            setPedalOrder(a, board(std::vector<int> { pedal }));   // and alone on the board
            heard = heard && render(a, in) != without;
        }
        AmpParams a = plain();
        for (const PedalPlace& t : kPedalPlaces) a[t.onParam] = 1;
        setPedalOrder(a, PedalOrder());
        silent = silent && render(a, in) == without;
        check(silent, "switched on, but on the shelf, one of them or all: identical to the last bit with none at all");
        check(heard, "alone on the board: each one is heard");
        // more than fit
        for (const PedalPlace& t : kPedalPlaces) a[t.orderParam] = 3;
        AmpParams b = a;
        b[kTrebleOn] = b[kRadioOn] = 0;   // the last two of the table
        check(render(a, in) == render(b, in), "ten on the same place: the first eight sound, the others stay on the shelf");
    }
    {   // the boost in "Pre" without a drive pedal on the board: at its own place
        AmpParams a = plain();
        a[kBoostOn] = 1; a[kBoostPos] = 0;
        a[kOrderFuzz] = a[kOrderScreamer] = a[kOrderHorse] = kOnShelf;
        AmpParams b = a;
        setPedalOrder(b, pedalOrder(a));
        check(render(a, in) == render(b, in) && render(a, in) != render(plain(), in), "boost on Pre, all drive pedals on the shelf: it stands on the board and is heard");
    }
    {   // repeats in front of the fuzz go on behind a closed gate
        AmpParams a = plain();
        a[kEchoOn] = 1; a[kEchoTime] = 300; a[kEchoRepeats] = 3; a[kFuzzOn] = 1; a[kGate] = -45;
        setPedalOrder(a, with(kPedalEcho, 0));
        std::vector<float> x(in.begin(), in.begin() + 14400);
        x.resize(48000, 0.0f);
        const std::vector<float> y = render(a, x);
        const double played = level(y, 0, 14400), rest = level(y, 19200, 33600);
        check(rest > played - 25.0, print("echo in front of the fuzz, gate on: played %.1f dB, repeats after the last note %.1f dB", played, rest));
    }
    // at rest: no thump and no noise of their own
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        AmpParams a = plain();
        for (const PedalPlace& t : kPedalPlaces) a[t.onParam] = 1;
        const std::vector<float> none(static_cast<size_t>(0.4 * fs), 0.0f);
        PedalOrder o = pedalPlaces(a);
        if (fs != 48000.0) { o.place(kPedalTreble, 0); o.place(kPedalRadio, 1); }   // in place of wah and compressor
        setPedalOrder(a, o);
        AmpParams b = a;
        setPedalOrder(b, reversed(o));
        const double front = level(render(a, none, fs)), back = level(render(b, none, fs));
        check(back < front + 3.0, print("%6.0f Hz, all on, no input: %.0f dB in the usual order, %.0f dB in the reversed one", fs, front, back));
    }
}

static void anyOrder()
{
    std::printf("\n== Eight of the pedals, all on, 24 boards by chance\n");
    const std::vector<float> in = guitar(48000.0, 0.6);
    double least = 0.0, most = -200.0;
    bool same = true, finite = true;
    for (int i = 0; i < 24; ++i) {
        AmpParams p = plain();
        for (const PedalPlace& t : kPedalPlaces) p[t.onParam] = 1;
        p[kAmpModel] = static_cast<float>(i % kNumAmps);
        p[kQuality] = static_cast<float>(i % 3);
        p[kOctaveSwitch] = static_cast<float>(i / 3 % 2);
        p[kWahMode] = static_cast<float>(i / 2 % 2);
        setPedalOrder(p, shuffled());
        const std::vector<float> a = render(p, in, 48000.0, 64), b = render(p, in, 48000.0, 37);
        same = same && a == b;
        for (float v : a) finite = finite && std::isfinite(v);
        const double l = level(a);
        least = std::min(least, l);
        most = std::max(most, l);
    }
    check(finite && least > -45.0 && most < -3.0, print("levels between %.1f and %.1f dB", least, most));
    check(same, "buffers of 64 and 37 samples: identical");
}

// ---------------------------------------------------------------- moving them while a note sounds
static void moving()
{
    std::printf("\n== Moving a pedal while a note sounds\n");
    constexpr int N = 24000;
    std::vector<float> in(N), l(N), r(N);
    for (int i = 0; i < N; ++i) in[static_cast<size_t>(i)] = static_cast<float>(0.1 * std::sin(2 * kPi * 196.0 * i / 48000.0));
    struct Case { const char* name; int from, to; std::vector<int> on; };
    const Case cases[] = {
        { "wah behind the fuzz", kPedalWah, 4, { kPedalWah, kPedalFuzz } }, { "wah to the end, alone", kPedalWah, 7, { kPedalWah } },
        { "compressor behind the screamer", kPedalComp, 4, { kPedalComp, kPedalScreamer } }, { "vibe to the front", kPedalVibe, 0, { kPedalVibe, kPedalFuzz } },
        { "echo to the front", kPedalEcho, 0, { kPedalEcho, kPedalScreamer } }, { "boost in front of the horse", kPedalBoost, 4, { kPedalBoost, kPedalHorse } },
        { "horse in front of the screamer", kPedalHorse, 3, { kPedalHorse, kPedalScreamer } },
        { "treble booster from the shelf", kPedalTreble, 1, { kPedalTreble } }, { "radio boost for the wah", kPedalRadio, 0, { kPedalRadio, kPedalWah } },
        { "treble booster for the fuzz", kPedalTreble, 3, { kPedalTreble, kPedalFuzz } }, { "vibe onto the shelf", kPedalVibe, -1, { kPedalVibe } },
        { "fuzz onto the shelf", kPedalFuzz, -1, { kPedalFuzz, kPedalEcho } }, { "boost onto the shelf", kPedalBoost, -1, { kPedalBoost, kPedalHorse } },
    };
    for (const Case& c : cases) {
        double worst = 0.0, dip = 0.0, attack = 0.0;
        {   // for comparison: the same note played anew in the new order, with an attack of 6 ms (a fuzz opens with a bang)
            AmpParams p = plain();
            p[kGain] = 2;
            for (int k : c.on) p[kPedalPlaces[k].onParam] = 1;
            setPedalOrder(p, with(c.from, c.to));
            std::vector<float> x = in;
            for (int i = 0; i < N; ++i) x[static_cast<size_t>(i)] *= static_cast<float>(clamp((i - 12000) / 288.0, 0.0, 1.0));
            const std::vector<float> y = render(p, x);
            for (int i = 7000; i < N; ++i) attack = std::max(attack, std::fabs(static_cast<double>(y[static_cast<size_t>(i)] - y[static_cast<size_t>(i - 1)])));
        }
        for (int when = 11968; when <= 12160; when += 64) {   // four moments of the wave
            AmpParams p = plain();
            p[kGain] = 2;
            for (int k : c.on) p[kPedalPlaces[k].onParam] = 1;
            g_eng.setParams(p); g_eng.prepare(48000.0); g_eng.setParams(p);
            for (int i = 0; i < N; i += 64) {
                if (i == when) { setPedalOrder(p, with(c.from, c.to)); g_eng.setParams(p); }
                g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            }
            double at = 0, normal = attack;
            for (int i = 7000; i < N; ++i) {
                const double s = std::fabs(static_cast<double>(l[static_cast<size_t>(i)] - l[static_cast<size_t>(i - 1)]));
                if (i >= when && i < when + 4800) at = std::max(at, s);
                else normal = std::max(normal, s);
            }
            worst = std::max(worst, at / normal);
            int quiet = 0;
            const double usual = level(std::vector<float>(l.begin() + 7000, l.begin() + 11900));
            for (int i = when; i < when + 4800; i += 48)
                quiet += level(std::vector<float>(l.begin() + i, l.begin() + i + 245)) < usual - 20.0;
            dip = std::max(dip, static_cast<double>(quiet));
        }
        check(worst < 1.5 && dip < 25.0, print("%-32s largest step %.2f x normal, silent for %.0f ms", c.name, worst, dip));
    }
    {   // those that are off
        AmpParams p = plain();
        p[kFuzzOn] = 1; p[kHorseOn] = 1; p[kWahOn] = 1;
        const std::vector<float> still = render(p, in);
        g_eng.setParams(p); g_eng.prepare(48000.0);
        for (int i = 0; i < N; i += 64) {
            if (i == 12032) {
                PedalOrder o = pedalPlaces(p);   // Wah Comp Fuzz Screamer Horse Boost Vibe Echo
                o.move(7, 2); o.move(7, 1); o.move(5, 7);
                o.place(kPedalComp, -1); o.place(kPedalRadio, 1); o.place(kPedalTreble, o.find(kPedalEcho));   // Wah stays the first one
                setPedalOrder(p, o);
                g_eng.setParams(p);
            }
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
        }
        check(std::equal(l.begin(), l.end(), still.begin()), "pedals that are off: the sound goes on, identical to the last bit");
    }
    {   // a host that sends the values one after the other, and automation that never rests
        AmpParams p = plain();
        for (const PedalPlace& t : kPedalPlaces) p[t.onParam] = 1;
        g_eng.setParams(p); g_eng.prepare(48000.0);
        bool finite = true;
        for (int i = 0; i < N; i += 64) {
            const int k = i / 64;
            const PedalPlace& t = kPedalPlaces[dice(kNumPedals)];
            if (k > 40 && k < 280) g_eng.setParam(t.orderParam, 1.0f + static_cast<float>(dice(16)));
            if (k == 100 || k == 200) g_eng.setParam(kQuality, k == 100 ? 1.0f : 2.0f);
            if (k == 280) { p[kQuality] = 0; setPedalOrder(p, shuffled()); g_eng.setParams(p); }
            g_eng.process(in.data() + i, l.data() + i, r.data() + i, 64);
            for (int j = i; j < i + 64; ++j) finite = finite && std::isfinite(l[static_cast<size_t>(j)]);
        }
        const std::vector<float> end(l.end() - 3000, l.end()), l2 = render(p, in);
        const double d = level(end) - level(std::vector<float>(l2.begin() + N - 3000, l2.begin() + N));
        check(finite && std::fabs(d) < 1.5, print("a new place with every buffer, changes of QUALITY in between: afterwards %+.2f dB", d));
    }
}

// ---------------------------------------------------------------- load
static void load()
{
    std::printf("\n== Load, all pedals on, 48 kHz, NORMAL\n");
    const std::vector<float> in = guitar(48000.0, 4.0);
    AmpParams a = plain();
    for (const PedalPlace& t : kPedalPlaces) a[t.onParam] = 1;
    AmpParams b = a, none = plain();
    PedalOrder o = pedalPlaces(a);
    o.move(0, 7); o.move(0, 7);   // wah and compressor last
    setPedalOrder(b, o);
    AmpParams c = a;              // the two boosters in place of them
    o.place(kPedalTreble, 6); o.place(kPedalRadio, 7);
    o.move(6, 0); o.move(7, 1);
    setPedalOrder(c, o);
    const auto seconds = [&](const AmpParams& p) {
        double best = 1e9;
        for (int k = 0; k < 3; ++k) {
            const auto t0 = std::chrono::steady_clock::now();
            render(p, in);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return 100.0 * best / 4.0;
    };
    const double x = seconds(none), y = seconds(a), z = seconds(b), w = seconds(c);
    std::printf("   no pedal %.1f %% of one core, eight in the usual order %.1f %%, wah and compressor behind the others %.1f %%, the boosters in place of these two %.1f %%\n",
                x, y, z, w);
}

int main(int argc, char** argv)
{
    const std::string one = argc > 1 ? argv[1] : "";
    if (one == "--cpu") { load(); return 0; }
    if (one.empty() || one == "sound") { rules(); sound(); }
    if (one.empty() || one == "any") anyOrder();
    if (one.empty() || one == "moving") moving();
    std::printf("\n%s\n", g_failures ? "FAILED" : "ALL OK");
    return g_failures ? 1 : 0;
}
