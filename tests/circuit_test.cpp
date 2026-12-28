// Bluesglow – tests of the circuit simulation core (dsp/circuit)
//
//  * table tube models against the exact equations, two tubes at once against one by one
//  * tube models against datasheet operating points
//  * the nodal DK solver on a linear RC filter (analytic reference)
//  * changing between whole samples and small steps (states converted)
//  * aliasing of all amps, and of the pedals' clipping curves (ADAA)
//  * the quick solver against the fully converged solution (all amps)
//  * a 12AX7 gain stage against ngspice (tests/spice, reference data generated
//    by make_refs.py and committed as spice_refs.hpp)
//
// Exit code 0 when everything passes.

// <windows.h> defines these words as macros: a name in the circuit code that
// collides with one must already fail here, not only in the Windows build
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#define IN
#define OUT
#define near
#define far
#define small char

#include "circuit/CircuitAmp.hpp"
#include "circuit/OptoTremolo.hpp"
#include "circuit/DKBlock.hpp"
#include "circuit/Netlist.hpp"
#include "circuit/Tubes.hpp"
#include "Filters.hpp"
#include "Knobs.hpp"
#include "OctaveFuzz.hpp"
#include "PureBoost.hpp"
#include "BoosterPedals.hpp"
#include "DrivePedals.hpp"
#include "FuzzPedal.hpp"
#include "OptoCompressor.hpp"
#include "VibePedal.hpp"
#include "WahPedal.hpp"
#include "spice/spice_refs.hpp"
#undef IN
#undef OUT
#undef near
#undef far
#undef small

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

using namespace bf::ckt;

static int g_fail = 0;
static constexpr int kModels = 8;
static const char* const names[kModels] = { "Blackface", "Tweed", "Gold", "Brit", "Steel", "Carbon", "Texas", "Stack" };

static void check(bool ok, const char* what, double value, double limit)
{
    std::printf("  [%s] %-58s %12.4g  (limit %g)\n", ok ? " ok " : "FAIL", what, value, limit);
    if (!ok) ++g_fail;
}

static double rel(double a, double b, double floor)
{
    return std::abs(a - b) / std::max(std::abs(b), floor);
}

// ---------------------------------------------------------------------------
static void testTables()
{
    std::printf("tube tables vs exact model\n");
    for (const TriodeModel& m : { tubes::k12AX7, tubes::k12AT7, tubes::k12AY7 }) {
        const TriodeLut& L = TriodeLut::get(m);
        double ei = 0.0, ej = 0.0;
        for (double vp = 0.5; vp < 500.0; vp *= 1.013)
            for (double vg = -60.0; vg < 15.0; vg += 0.0371) {
                const TriodeOut a = triode(L, 1.0, vp, vg), b = triodeExact(m, 1.0, vp, vg);
                ei = std::max({ ei, rel(a.ip, b.ip, 1e-6), rel(a.ig, b.ig, 1e-7) });
                ej = std::max({ ej, rel(a.dip_dvpk, b.dip_dvpk, 1e-8), rel(a.dip_dvgk, b.dip_dvgk, 1e-7),
                                rel(a.dig_dvgk, b.dig_dvgk, 1e-7) });
            }
        char s[96];
        std::snprintf(s, sizeof s, "triode mu=%g currents, max rel error", m.mu);
        check(ei < 2e-6, s, ei, 2e-6);
        std::snprintf(s, sizeof s, "triode mu=%g Jacobian, max rel error", m.mu);
        check(ej < 1e-4, s, ej, 1e-4);
    }
    for (const PentodeModel& m : { tubes::k6V6, tubes::k6L6, tubes::kKT66, tubes::kEL34 }) {
        const PentodeLut& L = PentodeLut::get(m);
        double ei = 0.0, ej = 0.0;
        for (double vp = 1.0; vp < 800.0; vp *= 1.03)
            for (double g2 = 100.0; g2 < 450.0; g2 += 37.0)
                for (double vg = -80.0; vg < 15.0; vg += 0.173) {
                    const PentodeOut a = pentode(L, 1.0, vg, g2, vp), b = pentodeExact(m, 1.0, vg, g2, vp);
                    ei = std::max({ ei, rel(a.ip, b.ip, 1e-5), rel(a.ig2, b.ig2, 1e-5), rel(a.ig1, b.ig1, 1e-6) });
                    // how the screen current changes with the plate voltage passes
                    // through zero (the plate takes some of it, but pulls more current out of the
                    // cathode), so it is compared with its counterpart, the plate's own slope
                    for (int r = 0; r < 3; ++r)
                        for (int c = 0; c < 3; ++c)
                            ej = std::max(ej, rel(a.J[r][c], b.J[r][c],
                                                  r == 1 && c == 2 ? std::max(1e-6, std::abs(b.J[2][2])) : 1e-6));
                }
        char s[96];
        std::snprintf(s, sizeof s, "pentode mu=%g currents, max rel error", m.mu);
        check(ei < 2e-6, s, ei, 2e-6);
        std::snprintf(s, sizeof s, "pentode mu=%g Jacobian, max rel error", m.mu);
        check(ej < 1e-4, s, ej, 1e-4);
    }
}

// Two tubes at once must give what each gives alone: all pairs of types, voltages at random, far
// beyond the ends of the tables as well
static void testPairs()
{
    std::printf("two tubes at once vs one by one\n");
    unsigned seed = 1;
    auto random = [&](double lo, double hi) {
        seed = seed * 1664525u + 1013904223u;
        return lo + (hi - lo) * static_cast<double>(seed >> 9) / 8388608.0;
    };
    const auto differs = [](double a, double b) { return std::fabs(a - b) / std::max(std::fabs(b), 1e-9); };
    const TriodeModel tri[] = { tubes::k12AX7, tubes::k12AT7, tubes::k12AY7 };
    double worst = 0.0;
    for (const TriodeModel& a : tri)
        for (const TriodeModel& b : tri)
            for (int n = 0; n < 100000; ++n) {
                const TriodeLut* const L[2] = { &TriodeLut::get(a), &TriodeLut::get(b) };
                const double gain[2] = { random(0.5, 2.0), random(0.5, 2.0) };
                const Vec2 vp = { random(-50.0, 600.0), random(-5.0, 30.0) }, vg = { random(-100.0, 60.0), random(-3.0, 3.0) };
                TriodeOut o[2];
                triodes(*L[0], *L[1], gain, vp, vg, o);
                for (int t = 0; t < 2; ++t) {
                    const TriodeOut e = triode(*L[t], gain[t], vp[t], vg[t]);
                    worst = std::max({ worst, differs(o[t].ip, e.ip), differs(o[t].ig, e.ig), differs(o[t].dip_dvpk, e.dip_dvpk),
                                       differs(o[t].dip_dvgk, e.dip_dvgk), differs(o[t].dig_dvgk, e.dig_dvgk) });
                }
            }
    check(worst < 1e-10, "triodes, max rel difference", worst, 1e-10);
    worst = 0.0;
    for (const PentodeModel& m : { tubes::k6V6, tubes::k6L6, tubes::kKT66, tubes::kEL34 })
        for (int n = 0; n < 300000; ++n) {
            const PentodeLut& L = PentodeLut::get(m);
            const double gain[2] = { random(0.5, 2.0), random(0.5, 2.0) };
            const Vec2 vp = { random(-60.0, 1400.0), random(-5.0, 70.0) }, g2 = { random(-20.0, 500.0), random(300.0, 450.0) },
                       vg = { random(-120.0, 60.0), random(-50.0, 5.0) };
            const PentodeOutOf<TwoTubes> o = pentodes(L, gain, vg, g2, vp);
            for (int t = 0; t < 2; ++t) {
                const PentodeOut e = pentode(L, gain[t], vg[t], g2[t], vp[t]);
                worst = std::max({ worst, differs(o.ip[t], e.ip), differs(o.ig2[t], e.ig2) });
                for (int r = 1; r < 3; ++r)
                    for (int c = 0; c < 3; ++c) worst = std::max(worst, differs(o.J[r][c][t], e.J[r][c]));
            }
        }
    check(worst < 1e-10, "pentodes, max rel difference", worst, 1e-10);
}

// ---------------------------------------------------------------------------
static void testDatasheet()
{
    std::printf("tube models vs datasheet operating points\n");
    struct T { const char* name; TriodeModel m; double vp, vg, ip, gm; };
    const T tri[] = {
        { "12AX7 250 V / -2 V: Ip 1.2 mA", tubes::k12AX7, 250, -2.0, 1.2e-3, 1.6e-3 },
        { "12AT7 250 V / -2 V: Ip 10 mA", tubes::k12AT7, 250, -2.0, 10e-3, 5.5e-3 },
        { "12AY7 250 V / -4 V: Ip 3 mA", tubes::k12AY7, 250, -4.0, 3e-3, 1.75e-3 },
    };
    for (const T& t : tri) {
        const TriodeOut o = triode(TriodeLut::get(t.m), 1.0, t.vp, t.vg);
        const double e = std::max(rel(o.ip, t.ip, 0), rel(o.dip_dvgk, t.gm, 0));
        check(e < 0.15, t.name, e, 0.15);
    }
    struct P { const char* name; PentodeModel m; double vp, vg2, vg, ip, ig2; };
    const P pen[] = {
        { "6V6GT 250/250 V / -12.5 V: Ip 45 mA, Ig2 4.5 mA", tubes::k6V6, 250, 250, -12.5, 45e-3, 4.5e-3 },
        { "6L6GC 250/250 V / -14 V: Ip 72 mA, Ig2 5 mA", tubes::k6L6, 250, 250, -14.0, 72e-3, 5e-3 },
        { "KT66 250/250 V / -15 V: Ip 85 mA, Ig2 6.3 mA", tubes::kKT66, 250, 250, -15.0, 85e-3, 6.3e-3 },
        { "EL34 250/250 V / -12.2 V: Ip 100 mA, Ig2 15 mA", tubes::kEL34, 250, 250, -12.2, 100e-3, 15e-3 },
    };
    for (const P& t : pen) {
        const PentodeOut o = pentode(PentodeLut::get(t.m), 1.0, t.vg, t.vg2, t.vp);
        const double e = std::max(rel(o.ip, t.ip, 0), rel(o.ig2, t.ig2, 0));
        check(e < 0.25, t.name, e, 0.25);
    }
}

// operating points and the points of the data sheet curves that shape
// the sound most: grid at zero, low plate voltage, near cut-off, below the knee
static void testCurves()
{
    std::printf("tube curves vs data sheet curves (rms of the relative deviation)\n");
    struct T { const char* name; TriodeModel m; double vp, vg, ip; };   // read from the published plate characteristics
    static const T tri[] = {
        { "12AX7", tubes::k12AX7, 50, 0, 1.161 }, { "12AX7", tubes::k12AX7, 100, 0, 2.123 },
        { "12AX7", tubes::k12AX7, 150, 0, 3.201 }, { "12AX7", tubes::k12AX7, 50, -0.5, 0.4667 },
        { "12AX7", tubes::k12AX7, 100, -0.5, 1.202 }, { "12AX7", tubes::k12AX7, 150, -0.5, 2.132 },
        { "12AX7", tubes::k12AX7, 200, -0.5, 3.228 }, { "12AX7", tubes::k12AX7, 100, -1, 0.4881 },
        { "12AX7", tubes::k12AX7, 150, -1, 1.191 }, { "12AX7", tubes::k12AX7, 200, -1, 2.115 },
        { "12AX7", tubes::k12AX7, 250, -1, 3.199 }, { "12AX7", tubes::k12AX7, 150, -1.5, 0.4998 },
        { "12AX7", tubes::k12AX7, 200, -1.5, 1.186 }, { "12AX7", tubes::k12AX7, 250, -1.5, 2.096 },
        { "12AX7", tubes::k12AX7, 200, -2, 0.5067 }, { "12AX7", tubes::k12AX7, 250, -2, 1.193 },
        { "12AX7", tubes::k12AX7, 300, -2, 2.067 }, { "12AX7", tubes::k12AX7, 250, -2.5, 0.508 },
        { "12AX7", tubes::k12AX7, 300, -2.5, 1.173 }, { "12AX7", tubes::k12AX7, 300, -3, 0.5197 },
        { "12AT7", tubes::k12AT7, 50, 0, 4.263 }, { "12AT7", tubes::k12AT7, 100, 0, 8.899 },
        { "12AT7", tubes::k12AT7, 200, 0, 20.08 }, { "12AT7", tubes::k12AT7, 300, 0, 33.15 },
        { "12AT7", tubes::k12AT7, 50, -1, 1.061 }, { "12AT7", tubes::k12AT7, 100, -1, 3.686 },
        { "12AT7", tubes::k12AT7, 200, -1, 11.98 }, { "12AT7", tubes::k12AT7, 300, -1, 22.97 },
        { "12AT7", tubes::k12AT7, 200, -2, 5.744 }, { "12AT7", tubes::k12AT7, 300, -2, 15.13 },
        { "12AT7", tubes::k12AT7, 200, -3, 2.559 }, { "12AT7", tubes::k12AT7, 300, -3, 9.711 },
        { "12AT7", tubes::k12AT7, 200, -4, 1.068 }, { "12AT7", tubes::k12AT7, 300, -4, 5.756 },
        { "12AT7", tubes::k12AT7, 300, -5, 3.314 }, { "12AT7", tubes::k12AT7, 300, -6, 1.863 },
        { "12AY7", tubes::k12AY7, 50, 0, 2.188 }, { "12AY7", tubes::k12AY7, 100, 0, 4.489 },
        { "12AY7", tubes::k12AY7, 50, -1, 0.6705 }, { "12AY7", tubes::k12AY7, 100, -1, 2.424 },
        { "12AY7", tubes::k12AY7, 100, -2, 0.8106 }, { "12AY7", tubes::k12AY7, 200, -2, 4.922 },
        { "12AY7", tubes::k12AY7, 200, -3, 2.706 }, { "12AY7", tubes::k12AY7, 200, -4, 1.189 },
        { "12AY7", tubes::k12AY7, 300, -4, 5.385 }, { "12AY7", tubes::k12AY7, 200, -5, 0.3194 },
        { "12AY7", tubes::k12AY7, 300, -5, 3.32 }, { "12AY7", tubes::k12AY7, 300, -6, 1.686 },
        { "12AY7", tubes::k12AY7, 300, -7, 0.6032 }
    };
    struct P { const char* name; PentodeModel m; double vp, vg2, vg, ip; };
    static const P pen[] = {
        { "6V6", tubes::k6V6, 100, 250, 15, 202.4 }, { "6V6", tubes::k6V6, 300, 250, 15, 216.3 },
        { "6V6", tubes::k6V6, 100, 250, 10, 166.9 }, { "6V6", tubes::k6V6, 300, 250, 10, 177.6 },
        { "6V6", tubes::k6V6, 100, 250, 5, 133.6 }, { "6V6", tubes::k6V6, 300, 250, 5, 143.7 },
        { "6V6", tubes::k6V6, 100, 250, 0, 102.9 }, { "6V6", tubes::k6V6, 300, 250, 0, 113 },
        { "6V6", tubes::k6V6, 100, 250, -2.5, 87.39 }, { "6V6", tubes::k6V6, 300, 250, -2.5, 97.37 },
        { "6V6", tubes::k6V6, 100, 250, -5, 72.74 }, { "6V6", tubes::k6V6, 300, 250, -5, 82.44 },
        { "6V6", tubes::k6V6, 100, 250, -7.5, 58.28 }, { "6V6", tubes::k6V6, 300, 250, -7.5, 68.76 },
        { "6V6", tubes::k6V6, 100, 250, -10, 46.9 }, { "6V6", tubes::k6V6, 300, 250, -10, 56.24 },
        { "6V6", tubes::k6V6, 100, 250, -12.5, 36.97 }, { "6V6", tubes::k6V6, 300, 250, -12.5, 45.38 },
        { "6V6", tubes::k6V6, 100, 250, -15, 27.23 }, { "6V6", tubes::k6V6, 300, 250, -15, 35.94 },
        { "6V6", tubes::k6V6, 100, 250, -17.5, 19.4 }, { "6V6", tubes::k6V6, 300, 250, -22.5, 13.33 },
        { "6V6", tubes::k6V6, 300, 250, -25, 8.177 }, { "6L6", tubes::k6L6, 100, 400, 0, 326.2 },
        { "6L6", tubes::k6L6, 300, 400, 0, 354.2 }, { "6L6", tubes::k6L6, 100, 400, -4, 282.7 },
        { "6L6", tubes::k6L6, 300, 400, -4, 309.5 }, { "6L6", tubes::k6L6, 100, 400, -8, 241.2 },
        { "6L6", tubes::k6L6, 300, 400, -8, 263.7 }, { "6L6", tubes::k6L6, 100, 400, -12, 202.6 },
        { "6L6", tubes::k6L6, 300, 400, -12, 223.7 }, { "6L6", tubes::k6L6, 300, 400, -30, 85.86 },
        { "6L6", tubes::k6L6, 300, 400, -35, 60.7 }, { "6L6", tubes::k6L6, 300, 400, -40, 40.32 },
        { "6L6", tubes::k6L6, 100, 350, 0, 271.7 }, { "6L6", tubes::k6L6, 300, 350, 0, 296.5 },
        { "6L6", tubes::k6L6, 100, 300, 0, 223 }, { "6L6", tubes::k6L6, 300, 300, 0, 241.7 },
        { "6L6", tubes::k6L6, 100, 250, 16, 340.9 }, { "6L6", tubes::k6L6, 300, 250, 16, 358.8 },
        { "6L6", tubes::k6L6, 100, 250, 12, 299.6 }, { "6L6", tubes::k6L6, 300, 250, 12, 315 },
        { "6L6", tubes::k6L6, 300, 250, 8, 273.6 }, { "6L6", tubes::k6L6, 300, 250, 4, 230.7 },
        { "6L6", tubes::k6L6, 100, 250, 0, 175.1 }, { "6L6", tubes::k6L6, 300, 250, 0, 189.8 },
        { "6L6", tubes::k6L6, 100, 250, -2, 155 }, { "6L6", tubes::k6L6, 300, 250, -2, 168.7 },
        { "6L6", tubes::k6L6, 100, 250, -4, 134.4 }, { "6L6", tubes::k6L6, 300, 250, -4, 148.8 },
        { "6L6", tubes::k6L6, 100, 250, -6, 116.1 }, { "6L6", tubes::k6L6, 300, 250, -6, 130.5 },
        { "6L6", tubes::k6L6, 100, 250, -8, 100.5 }, { "6L6", tubes::k6L6, 300, 250, -8, 114.9 },
        { "6L6", tubes::k6L6, 100, 250, -10, 86.06 }, { "6L6", tubes::k6L6, 300, 250, -10, 99.61 },
        { "6L6", tubes::k6L6, 100, 250, -12, 71.56 }, { "6L6", tubes::k6L6, 300, 250, -12, 86.61 },
        { "6L6", tubes::k6L6, 100, 250, -14, 60.47 }, { "6L6", tubes::k6L6, 300, 250, -14, 73.22 },
        { "6L6", tubes::k6L6, 100, 250, -16, 49.85 }, { "6L6", tubes::k6L6, 300, 250, -16, 62.42 },
        { "6L6", tubes::k6L6, 100, 250, -20, 31.4 }, { "6L6", tubes::k6L6, 300, 250, -20, 43.05 },
        { "6L6", tubes::k6L6, 100, 250, -22, 23.92 }, { "6L6", tubes::k6L6, 300, 250, -22, 35.12 },
        { "6L6", tubes::k6L6, 300, 250, -24, 28.41 }, { "6L6", tubes::k6L6, 300, 250, -26, 22.11 },
        { "6L6", tubes::k6L6, 300, 250, -28, 17 }, { "6L6", tubes::k6L6, 300, 250, -32, 9.829 },
        { "6L6", tubes::k6L6, 100, 150, 0, 86.38 }, { "6L6", tubes::k6L6, 300, 150, 0, 96.38 },
        { "6L6", tubes::k6L6, 100, 100, 0, 52.5 }, { "6L6", tubes::k6L6, 300, 100, 0, 58.62 },
        { "6L6", tubes::k6L6, 100, 50, 0, 20.79 }, { "6L6", tubes::k6L6, 300, 50, 0, 24.84 },
        { "KT66", tubes::kKT66, 100, 300, 5, 306.7 }, { "KT66", tubes::kKT66, 100, 300, 0, 251 },
        { "KT66", tubes::kKT66, 300, 300, 0, 284.3 }, { "KT66", tubes::kKT66, 100, 300, -5, 201 },
        { "KT66", tubes::kKT66, 300, 300, -5, 227.7 }, { "KT66", tubes::kKT66, 100, 300, -10, 152.3 },
        { "KT66", tubes::kKT66, 300, 300, -10, 171.9 }, { "KT66", tubes::kKT66, 100, 300, -15, 108.5 },
        { "KT66", tubes::kKT66, 300, 300, -15, 135.8 }, { "KT66", tubes::kKT66, 100, 300, -20, 75.75 },
        { "KT66", tubes::kKT66, 300, 300, -20, 96.56 }, { "KT66", tubes::kKT66, 100, 250, 10, 320.9 },
        { "KT66", tubes::kKT66, 100, 250, 5, 262 }, { "KT66", tubes::kKT66, 100, 250, 0, 212.6 },
        { "KT66", tubes::kKT66, 300, 250, 0, 232.5 }, { "KT66", tubes::kKT66, 100, 250, -5, 155.8 },
        { "KT66", tubes::kKT66, 300, 250, -5, 174 }, { "KT66", tubes::kKT66, 100, 250, -10, 111.2 },
        { "KT66", tubes::kKT66, 300, 250, -10, 124 }, { "KT66", tubes::kKT66, 100, 250, -15, 75.62 },
        { "KT66", tubes::kKT66, 300, 250, -15, 91.99 }, { "KT66", tubes::kKT66, 100, 250, -20, 48.07 },
        { "KT66", tubes::kKT66, 300, 250, -20, 63.63 }, { "KT66", tubes::kKT66, 100, 250, -25, 24.94 },
        { "KT66", tubes::kKT66, 300, 250, -25, 41.09 }, { "KT66", tubes::kKT66, 100, 200, 0, 163.6 },
        { "KT66", tubes::kKT66, 300, 200, 0, 169.2 }, { "KT66", tubes::kKT66, 100, 150, 0, 115.7 },
        { "KT66", tubes::kKT66, 300, 150, 0, 118.9 }, { "KT66", tubes::kKT66, 100, 100, 0, 69.39 },
        { "KT66", tubes::kKT66, 300, 100, 0, 72.66 }, { "KT66", tubes::kKT66, 100, 50, 0, 33.26 },
        { "KT66", tubes::kKT66, 300, 50, 0, 34.5 },
        { "EL34", tubes::kEL34, 31, 250, 0, 176 }, { "EL34", tubes::kEL34, 60, 250, 0, 225.5 },
        { "EL34", tubes::kEL34, 101, 250, 0, 250.9 }, { "EL34", tubes::kEL34, 201, 250, 0, 272 },
        { "EL34", tubes::kEL34, 41, 250, -5, 132.1 }, { "EL34", tubes::kEL34, 80, 250, -5, 168.1 },
        { "EL34", tubes::kEL34, 200, 250, -5, 195.8 }, { "EL34", tubes::kEL34, 300, 250, -5, 203.6 },
        { "EL34", tubes::kEL34, 30, 250, -10, 65.9 }, { "EL34", tubes::kEL34, 61, 250, -10, 89.6 },
        { "EL34", tubes::kEL34, 101, 250, -10, 109.4 }, { "EL34", tubes::kEL34, 200, 250, -10, 126.2 },
        { "EL34", tubes::kEL34, 300, 250, -10, 132.7 }, { "EL34", tubes::kEL34, 416, 250, -10, 141.1 },
        { "EL34", tubes::kEL34, 50, 250, -15, 37.6 }, { "EL34", tubes::kEL34, 101, 250, -15, 55.9 },
        { "EL34", tubes::kEL34, 200, 250, -15, 65.9 }, { "EL34", tubes::kEL34, 300, 250, -15, 71.5 },
        { "EL34", tubes::kEL34, 416, 250, -15, 78 }, { "EL34", tubes::kEL34, 121, 250, -20, 25.2 },
        { "EL34", tubes::kEL34, 200, 250, -20, 30.2 }, { "EL34", tubes::kEL34, 300, 250, -20, 32.3 },
        { "EL34", tubes::kEL34, 416, 250, -20, 35.4 }, { "EL34", tubes::kEL34, 43, 360, 0, 329.3 },
        { "EL34", tubes::kEL34, 86, 360, 0, 398 }, { "EL34", tubes::kEL34, 155, 360, 0, 443.3 },
        { "EL34", tubes::kEL34, 209, 360, 0, 460.3 }, { "EL34", tubes::kEL34, 38, 360, -4, 243.5 },
        { "EL34", tubes::kEL34, 80, 360, -4, 313.9 }, { "EL34", tubes::kEL34, 169, 360, -4, 366.2 },
        { "EL34", tubes::kEL34, 230, 360, -4, 382.7 }, { "EL34", tubes::kEL34, 37, 360, -8, 177.3 },
        { "EL34", tubes::kEL34, 98, 360, -8, 251.5 }, { "EL34", tubes::kEL34, 201, 360, -8, 291.4 },
        { "EL34", tubes::kEL34, 356, 360, -8, 314.4 }, { "EL34", tubes::kEL34, 45, 360, -12, 134.4 },
        { "EL34", tubes::kEL34, 87, 360, -12, 172.8 }, { "EL34", tubes::kEL34, 200, 360, -12, 223.5 },
        { "EL34", tubes::kEL34, 398, 360, -12, 249.8 }, { "EL34", tubes::kEL34, 72, 360, -16, 108.9 },
        { "EL34", tubes::kEL34, 160, 360, -16, 158.3 }, { "EL34", tubes::kEL34, 300, 360, -16, 178.7 },
        { "EL34", tubes::kEL34, 500, 360, -16, 195.8 }, { "EL34", tubes::kEL34, 156, 360, -20, 106.2 },
        { "EL34", tubes::kEL34, 300, 360, -20, 122.8 }, { "EL34", tubes::kEL34, 500, 360, -20, 138.5 },
        { "EL34", tubes::kEL34, 156, 360, -24, 67.9 }, { "EL34", tubes::kEL34, 300, 360, -24, 83.6 },
        { "EL34", tubes::kEL34, 500, 360, -24, 92.8 }, { "EL34", tubes::kEL34, 156, 360, -28, 41.1 },
        { "EL34", tubes::kEL34, 300, 360, -28, 50.3 }, { "EL34", tubes::kEL34, 500, 360, -28, 54 },
        { "EL34", tubes::kEL34, 179, 360, -32, 25.9 }, { "EL34", tubes::kEL34, 398, 360, -32, 32.3 }
    };
    // with one operating point fitted instead of the curves (up to 6.3): 18, 17, 33, 13, 15 and 21 percent
    static const struct { const char* name; double limit; } limits[] = {
        { "12AX7", 0.03 }, { "12AT7", 0.15 }, { "12AY7", 0.05 }, { "6V6", 0.05 }, { "6L6", 0.07 }, { "KT66", 0.10 }, { "EL34", 0.10 } };
    for (const auto& l : limits) {
        double sum = 0.0;
        int n = 0;
        const std::string name = l.name;
        for (const T& t : tri)
            if (name == t.name) { sum += std::pow(rel(triode(TriodeLut::get(t.m), 1.0, t.vp, t.vg).ip, t.ip * 1e-3, 0), 2.0); ++n; }
        for (const P& t : pen)
            if (name == t.name) { sum += std::pow(rel(pentode(PentodeLut::get(t.m), 1.0, t.vg, t.vg2, t.vp).ip, t.ip * 1e-3, 0), 2.0); ++n; }
        char s[96];
        std::snprintf(s, sizeof s, "%s: %d points", l.name, n);
        check(n > 5 && std::sqrt(sum / n) < l.limit, s, std::sqrt(sum / n), l.limit);
    }

    // not used for the fit: complete amplifier stages with the ECC83 as measured by Philips (data
    // handbook, January 1970). Supply (V), plate resistor, load, cathode resistor (kohm), current (mA), gain
    static const double stages[][6] = {
        { 200, 47, 150, 1.5, 0.86, 34 }, { 250, 47, 150, 1.2, 1.18, 37.5 }, { 300, 47, 150, 1.0, 1.55, 40 },
        { 350, 47, 150, 0.82, 1.98, 42.5 }, { 400, 47, 150, 0.68, 2.45, 44 }, { 200, 100, 330, 1.8, 0.65, 50 },
        { 250, 100, 330, 1.5, 0.86, 54.5 }, { 300, 100, 330, 1.2, 1.11, 57 }, { 350, 100, 330, 1.0, 1.40, 61 },
        { 400, 100, 330, 0.82, 1.72, 63 }, { 250, 220, 680, 2.7, 0.48, 66.5 }, { 300, 220, 680, 2.2, 0.63, 72 },
        { 350, 220, 680, 1.5, 0.85, 75.5 }, { 400, 220, 680, 1.2, 1.02, 76.5 } };
    double current = 0.0, gain = 0.0;
    const TriodeLut& L = TriodeLut::get(tubes::k12AX7);
    for (const auto& c : stages) {
        double lo = 0.0, hi = c[0] / (c[1] + c[3]);   // mA
        for (int it = 0; it < 60; ++it) {
            const double i = 0.5 * (lo + hi);
            (triode(L, 1.0, c[0] - i * (c[1] + c[3]), -i * c[3]).ip * 1e3 > i ? lo : hi) = i;
        }
        const TriodeOut o = triode(L, 1.0, c[0] - lo * (c[1] + c[3]), -lo * c[3]);
        const double load = 1e3 * c[1] * c[2] / (c[1] + c[2]);
        current = std::max(current, rel(lo, c[4], 0));
        gain = std::max(gain, rel(o.dip_dvgk * load / (1.0 + o.dip_dvpk * load), c[5], 0));
    }
    check(current < 0.06, "14 amplifier stages with 12AX7: plate current", current, 0.06);
    check(gain < 0.08, "14 amplifier stages with 12AX7: gain", gain, 0.08);

    // neither used: the push-pull output stages General Electric gives for the 6V6 and the 6L6-GC. Voltages
    // of plate, screen and grid, peak drive per tube (V), idle and full plate current (mA), load (ohm), power (W).
    // Up to 6.3 the power was 17 percent off (too low: the plates could not swing far enough)
    static const struct { PentodeModel m; double vb, vs, vg, pk, i0, i1, r, w; } pp[] = {
        { tubes::k6V6, 250, 250, -15, 15, 70, 79, 10000, 10 }, { tubes::k6V6, 285, 285, -19, 19, 70, 92, 8000, 14 },
        { tubes::k6L6, 250, 250, -16, 16, 120, 140, 5000, 14.5 }, { tubes::k6L6, 270, 270, -17.5, 17.5, 134, 155, 5000, 17.5 },
        { tubes::k6L6, 360, 270, -22.5, 22.5, 88, 132, 6600, 26.5 }, { tubes::k6L6, 360, 270, -22.5, 22.5, 88, 140, 3800, 18 },
        { tubes::k6L6, 450, 400, -37, 35, 116, 210, 5600, 55 } };
    double err[3] = {};
    for (const auto& c : pp) {
        const PentodeLut& tube = PentodeLut::get(c.m);
        double plate[2] = {}, first = 0.0;   // mean plate current at rest and driven; peak voltage of the fundamental
        for (int on = 0; on < 2; ++on)
            for (int k = 0; k < 256; ++k) {
                const double sn = std::sin(2.0 * bf::kPi * k / 256.0), g = on * c.pk * sn;
                double lo = -c.vb, hi = c.vb, u = 0.0;   // u: what one plate goes down and the other up
                PentodeOut a {}, b {};
                for (int it = 0; it < 50; ++it) {
                    u = 0.5 * (lo + hi);
                    a = pentode(tube, 1.0, c.vg + g, c.vs, c.vb - u);
                    b = pentode(tube, 1.0, c.vg - g, c.vs, c.vb + u);
                    ((a.ip - b.ip) * c.r / 4.0 > u ? lo : hi) = u;
                }
                plate[on] += 1e3 * (a.ip + b.ip) / 256.0;
                first += on * 2.0 * u * sn / 128.0;
            }
        const double e[3] = { rel(plate[0], c.i0, 0), rel(plate[1], c.i1, 0), rel(first * first / 2.0 / c.r, c.w, 0) };
        for (int k = 0; k < 3; ++k) err[k] += e[k] * e[k] / std::size(pp);
    }
    check(std::sqrt(err[0]) < 0.04, "7 push-pull output stages: current at rest", std::sqrt(err[0]), 0.04);
    check(std::sqrt(err[1]) < 0.07, "7 push-pull output stages: current driven", std::sqrt(err[1]), 0.07);
    check(std::sqrt(err[2]) < 0.06, "7 push-pull output stages: power", std::sqrt(err[2]), 0.06);
}

// the iron core with hysteresis: takes energy every cycle and never gives any back, keeps its state between
// signals, and the bass of quiet notes suffers only a little
static void testCore()
{
    std::printf("output transformer core\n");
    CoreValues v;
    CoreMemory m;
    const double phiS = 0.1, invL = 4.0;
    m.setup(v, invL, phiS);
    double least = 1e9, energy = 0.0, slope = 0.0, last = 0.0, lastI = 0.0;
    for (double amp : { 0.0005, 0.005, 0.05, 0.1 }) {
        m.reset();
        energy = last = lastI = 0.0;
        for (int k = 1; k <= 3000; ++k) {
            const double f = amp * phiS * 10.0 * std::sin(2.0 * bf::kPi * k / 1000.0), i = m.current(f - last, slope);
            m.commit(f - last);
            if (k > 1000) energy += 0.5 * (i + lastI) * (f - last);
            last = f;
            lastI = i;
        }
        least = std::min(least, energy / (invL * std::pow(amp * phiS * 10.0, 2.0)));
    }
    check(least > -1e-9, "energy taken per cycle (relative; never negative)", least, 0.0);
    double sum = 0.0;
    for (double w : v.weight) sum += w;
    check(sum < 0.6, "stiffness for tiny signals over that at full level", 1.0 + sum, 1.6);
    m.reset();
    m.commit(0.05 * phiS);
    m.commit(-0.05 * phiS);
    check(std::fabs(m.current(0.0, slope)) > 0.0, "remembers where it came from (A at zero flux)", m.current(0.0, slope), 0.0);
}

// every power amp comes to rest after a burst of noise, at every rate and with the controls at their
// ends. Up to 7.0 the Steel kept oscillating above 20 kHz: inaudible, but at full power
static void testRest()
{
    std::printf("\n== power amps come to rest (speaker feedback)\n");
    struct Rate { double fs; int factor; };
    static const Rate rates[] = { { 44100.0, 2 }, { 48000.0, 2 }, { 44100.0, 4 }, { 48000.0, 4 }, { 48000.0, 8 }, { 192000.0, 1 } };
    double worst[kModels] = {};
    std::vector<std::thread> pool;
    for (int m = 0; m < kModels; ++m)
        pool.emplace_back([&, m] {
            auto a = std::make_unique<CircuitAmp>();
            for (const Rate& r : rates)
                for (double master : { 0.05, 0.3, 1.0 })
                    for (double hot : { 0.5, 1.0 }) {
                        const bool strong = m == 4 || m == 1 || m == 3 || m >= 6;   // the others have less feedback
                        if (!strong && (r.fs == 44100.0 || master == 0.3)) continue;
                        CircuitControls c;
                        c.master = master;
                        c.presence = 0.0;
                        c.bias = c.variac = hot;
                        c.rectifier = 1;
                        a->prepare(r.fs, r.factor, m, 1, c);
                        a->freezeSupply(true);
                        const int n = static_cast<int>(0.06 * r.fs) * r.factor;
                        uint32_t seed = 1;
                        double last = 0.0;
                        for (int i = 0; i < n; ++i) {
                            seed = seed * 1664525u + 1013904223u;
                            const double y = a->power(i < n / 3 ? 20.0 * ((seed >> 9) / 4194304.0 - 1.0) : 0.0) * a->vMax();
                            if (i > n * 9 / 10) worst[m] = std::max(worst[m], std::fabs(y - last));
                            last = y;
                        }
                    }
        });
    for (std::thread& t : pool) t.join();
    for (int m = 0; m < kModels; ++m) check(worst[m] < 0.1, names[m], worst[m], 0.1);
}

// ---------------------------------------------------------------------------
// RC lowpass: the trapezoidal DK model equals the bilinear transform exactly
struct NoDevice {   // an open port: no current
    void reset() {}
    void commit(const double*) {}
    void eval(const double*, double* i, double* J) const { i[0] = 0.0; J[0] = 0.0; }
};

static void testLinear()
{
    std::printf("DK solver, linear RC lowpass vs bilinear transform\n");
    Netlist net(2);
    net.V(1, 0, 0);
    net.R(1, 2, 10e3);
    net.C(2, 0, 10e-9);
    net.port(2, 0);
    net.outVoltage(2);
    DKBlock<1, 1, 1, 1> blk;
    NoDevice dev;
    const double T = 1.0 / 48000.0;
    check(blk.compile(net, T), "compile", 0, 0);
    // bilinear: H(z) = (1 + z^-1) / ((1 + a) + (1 - a) z^-1), a = 2RC/T
    const double a = 2.0 * 10e3 * 10e-9 / T;
    double xm = 0.0, ym = 0.0, err = 0.0;
    for (int n = 0; n < 2000; ++n) {
        double u[1] = { std::sin(n * 0.37) + 0.3 * std::sin(n * 2.1) }, y[1];
        blk.process(dev, u, y);
        const double r = (u[0] + xm - (1.0 - a) * ym) / (1.0 + a);
        xm = u[0];
        ym = r;
        err = std::max(err, std::abs(y[0] - r));
    }
    check(err < 1e-7, "max abs deviation (gmin 1e-12 S on every node)", err, 1e-7);
}

// ---------------------------------------------------------------------------
// a circuit with a capacitor and an inductor that changes between whole samples
// and small steps at random: the signal must go on as if nothing happened
static void testSubSteps()
{
    std::printf("whole samples and small steps, RLC network\n");
    Netlist net(4);
    net.V(1, 0, 0);
    net.R(1, 2, 1e3);
    net.L(2, 3, 0.1);
    net.C(3, 0, 47e-9);
    net.R(3, 0, 5e3);
    net.port(3, 0);
    net.outVoltage(3);
    constexpr int kSub = 4;
    const double T = 1.0 / 192000.0;
    DKBlock<2, 1, 1, 1> mixed, ref;
    NoDevice dev;
    mixed.setSubSteps(kSub);
    check(mixed.compile(net, T) && ref.compile(net, T), "compile", 0, 0);
    const auto in = [](double n) { return std::sin(n * 0.02) + 0.5 * std::sin(n * 0.007); };
    unsigned rnd = 1;
    double err = 0.0, slope = 0.0, last = 0.0;
    int fine = 0;
    for (int n = 0; n < 20000; ++n) {
        double u[1], y[1], z[1];
        rnd = rnd * 1103515245u + 12345u;
        mixed.setFine((rnd >> 16) % 3 == 0, net);
        fine += mixed.fine();
        const int k = mixed.fine() ? kSub : 1;
        for (int i = 1; i <= k; ++i) {
            u[0] = in(n - 1 + static_cast<double>(i) / k);
            mixed.process(dev, u, y);
        }
        u[0] = in(n);
        ref.process(dev, u, z);
        err = std::max(err, std::abs(y[0] - z[0]));
        slope = std::max(slope, std::abs(z[0] - last));
        last = z[0];
    }
    check(fine > 5000 && err < 0.01 * slope, "max deviation from whole samples, share of a sample's step", err / slope, 0.01);
}

// ---------------------------------------------------------------------------
// sine in, share of the energy that is not on the harmonics (300 Hz - 20 kHz, dB)
static double inharmonic(std::vector<double> y, double fs, double f0)
{
    const int n = static_cast<int>(y.size());
    double mean = 0.0, e = 0.0, rest = 0.0;
    for (double x : y) mean += x / n;
    for (double& x : y) x -= mean;
    for (int h = 1; h * f0 < 0.5 * fs; ++h) {
        const std::complex<double> d = std::polar(1.0, 2.0 * bf::kPi * f0 * h / fs);
        std::complex<double> a = 0.0, ph = 1.0;
        for (double x : y) { a += x * std::conj(ph); ph *= d; }
        a *= 2.0 / n;
        if (h * f0 < 20000.0) e += 0.5 * std::norm(a);
        ph = 1.0;
        for (double& x : y) { x -= (a * ph).real(); ph *= d; }
    }
    bf::Biquad f[6];
    for (int i = 0; i < 6; ++i) i < 2 ? f[i].setHighpass(fs, 400.0, 0.7) : f[i].setLowpass(fs, 20000.0, 0.7);
    for (int i = 0; i < n; ++i) {
        double x = y[static_cast<size_t>(i)];
        for (auto& b : f) x = b.process(x);
        if (i > n / 8) rest += x * x / (n - n / 8);
    }
    return 10.0 * std::log10(rest / e + 1e-20);
}

static void testAliasing()
{
    std::printf("\n== aliasing, high notes at high gain, 4x oversampling\n");
    // limits: the results plus some margin. Without the small steps the amps are at
    // -35 / -55 / -29 / -39 dB, the fuzz at -37 dB
    // The power tubes from 7.0 pull their plates down faster (they deliver the power of the data
    // sheet): above 1.5 kHz that cost three of the amps 3 to 9 dB here, the Steel gained 15
    struct Amp { const char* name; int model; double volume, odMix, odDrive, amp, limit; };
    const Amp amps[] = { { "Blackface", 0, 0.5, 0.0, 0.0, 0.15, -49.0 }, { "Tweed", 1, 1.0, 0.0, 0.0, 0.3, -55.0 },
                         { "Gold", 2, 0.5, 0.9, 0.3, 0.06, -36.0 }, { "Brit", 3, 1.0, 0.0, 0.0, 0.15, -53.0 },
                         { "Steel", 4, 0.3, 0.0, 0.0, 0.15, -65.0 }, { "Carbon", 5, 1.0, 0.0, 0.0, 0.15, -48.0 },
                         { "Texas", 6, 0.5, 0.0, 0.0, 0.15, -60.0 }, { "Stack", 7, 1.0, 0.0, 0.0, 0.15, -55.0 } };
    double res[kModels][2];
    std::vector<std::thread> pool;
    for (int m = 0; m < kModels; ++m)
        pool.emplace_back([&, m] {
            for (int k = 0; k < 2; ++k) {
                const double fs = 192000.0, f0 = k ? 3110.0 : 1320.0;
                CircuitControls c;
                c.volume = c.volume2 = amps[m].volume; c.odMix = amps[m].odMix; c.odDrive = amps[m].odDrive; c.master = 0.27;
                auto a = std::make_unique<CircuitAmp>();
                a->prepare(48000.0, 4, amps[m].model, 0, c);
                a->freezeSupply(true);
                std::vector<double> y;
                for (int i = 0; i < 48000; ++i) {
                    const double s = a->power(a->preamp(amps[m].amp * std::sin(2.0 * bf::kPi * f0 * i / fs)));
                    if (i >= 48000 - 19200) y.push_back(s);
                }
                res[m][k] = inharmonic(y, fs, f0);
            }
        });
    for (auto& t : pool) t.join();
    for (int m = 0; m < kModels; ++m) {
        char s[96];
        const double worst = std::max(res[m][0], res[m][1]);
        std::snprintf(s, sizeof s, "%s: energy off the harmonics (dB)", amps[m].name);
        check(worst < amps[m].limit, s, worst, amps[m].limit);
    }

    const auto pedal = [&](const char* name, auto& p, double amp, double limit, double fs = 192000.0, double f0 = 3110.0) {
        std::vector<double> y;
        for (int i = 0; i < 48000; ++i) {
            const double s = p.process(amp * std::sin(2.0 * bf::kPi * f0 * i / fs));
            if (i >= 48000 - 19200) y.push_back(s);
        }
        const double a = inharmonic(y, fs, f0);
        char s[96];
        std::snprintf(s, sizeof s, "%s: energy off the harmonics (dB)", name);
        check(a < limit, s, a, limit);
    };
    bf::TubeScreamer ts;   ts.prepare(192000.0); ts.set(0.9, 0.5, 0.5, 0);          pedal("Screamer TS", ts, 0.3, -60.0);
    bf::SoftBreaker bb;    bb.prepare(192000.0); bb.set(0.9, 0.5, 0.5, 0);          pedal("Velvet Breaker", bb, 0.3, -60.0);
    bf::GoldenBlend horse; horse.prepare(192000.0); horse.set(0.9, 0.5, 0.5, 0);    pedal("Golden Blend", horse, 0.3, -60.0);
    bf::PureBoost boost;   boost.prepare(192000.0); boost.set(1.0, 1.0, 0); boost.reset(); pedal("Pure Boost", boost, 1.0, -60.0);
    bf::OctaveFuzz octave; octave.prepare(192000.0); octave.set(0.8, 0.5, true, 0); octave.reset();
    // its large capacitors charge for half a second, and a wave that still changes looks like aliasing here
    for (int i = 0; i < 192000; ++i) octave.process(0.1 * std::sin(2.0 * bf::kPi * 1310.0 * i / 192000.0));   // whole periods
    pedal("Octave Fuzz", octave, 0.1, -40.0, 192000.0, 1310.0);
    bf::Fuzz fuzz;         fuzz.prepare(192000.0); fuzz.set(1.0, 0.5, 0.5, 0); fuzz.reset(); pedal("Round Fuzz", fuzz, 0.3, -48.0);
    // the light of the Vibe stands still: its movement is not aliasing. Compressor and wah run without oversampling
    bf::Vibe vibe;         vibe.prepare(192000.0); vibe.set(0.5, 0.5, false, 0); vibe.hold(true); pedal("Liquid Vibe", vibe, 2.0, -60.0);
    bf::Wah wah;           wah.prepare(48000.0); wah.set(0.75, false, 0.0, 0.5); wah.reset(); pedal("Blues Wah", wah, 2.0, -60.0, 48000.0, 1320.0);
    bf::OptoCompressor comp; comp.prepare(48000.0); comp.set(0.5, 1.0, 1.0, 0); pedal("Studio Comp", comp, 1.0, -80.0, 48000.0, 1320.0);
}

// ---------------------------------------------------------------------------
struct OneTriode {
    const TriodeLut& L = TriodeLut::get(tubes::k12AX7);
    void reset() {}
    void commit(const double*) {}
    void eval(const double* v, double* i, double* J) const
    {
        const TriodeOut o = triode(L, 1.0, v[0], v[1]);
        i[0] = o.ip;
        i[1] = o.ig;
        J[0] = o.dip_dvpk;
        J[1] = o.dip_dvgk;
        J[2] = 0.0;
        J[3] = o.dig_dvgk;
    }
};

static void testStage()
{
    std::printf("12AX7 gain stage vs ngspice (192 kHz)\n");
    struct Case { double amp; const double (*ref)[3]; int first, n; double limitDb; };
    const Case cases[] = {
        { 0.1, spice_ref::stage_01, spice_ref::stage_01_first, spice_ref::stage_01_n, -100.0 },
        { 1.0, spice_ref::stage_1, spice_ref::stage_1_first, spice_ref::stage_1_n, -100.0 },
        { 4.0, spice_ref::stage_4, spice_ref::stage_4_first, spice_ref::stage_4_n, -70.0 },
    };
    for (const Case& c : cases) {
        enum { IN = 1, G, K, P, O, BP };
        Netlist net(BP);
        net.V(BP, 0, 0);
        net.V(IN, 0, 1);
        net.R(IN, 0, 1e6);
        net.R(IN, G, 34e3);
        net.C(G, K, 1.6e-12);
        net.C(G, P, 1.7e-12);
        net.R(K, 0, 1.5e3);
        net.C(K, 0, 25e-6);
        net.R(BP, P, 100e3);
        net.C(P, O, 22e-9);
        net.R(O, 0, 1e6);
        net.port(P, K);
        net.port(G, K);
        net.outVoltage(O);
        net.outVoltage(P);
        net.outVoltage(K);
        DKBlock<4, 2, 2, 3> blk;
        OneTriode dev;
        blk.setTolerance(1e-5);
        blk.setPredictor(1);
        const double fs = spice_ref::kRate;
        blk.compile(net, 1.0 / fs);
        double u[2] = { 250.0, 0.0 }, y[3];
        blk.initDC(dev, u);
        double err = 0.0, ref = 0.0;
        for (int n = 0; n < c.first + c.n; ++n) {
            u[1] = c.amp * std::sin(2.0 * bf::kPi * 1000.0 * n / fs);
            blk.process(dev, u, y);
            if (n >= c.first) {
                const double s = c.ref[n - c.first][0];
                err += (y[0] - s) * (y[0] - s);
                ref += s * s;
            }
        }
        const double db = 10.0 * std::log10(err / ref);
        char s[96];
        std::snprintf(s, sizeof s, "input %.1f V peak: output error (dB rel)", c.amp);
        check(db < c.limitDb, s, db, c.limitDb);
        std::snprintf(s, sizeof s, "input %.1f V peak: Newton iterations per sample", c.amp);
        const double it = double(blk.iterations()) / double(blk.samples());
        check(it < 4.0 && blk.nonConverged() == 0, s, it, 4.0);
    }
}

// the Gold ODS after number 124, from the input to the Ratio pot, in one ngspice netlist
// against the two blocks of the amp (preamp, overdrive channel)
static void testGold()
{
    std::printf("\n== Gold ODS: preamp and overdrive channel vs ngspice (uncut, 192 kHz)\n");
    struct Case { double amp; const double (*ref)[1]; int first, n; double limitDb; };
    const Case cases[] = {
        { 0.01, spice_ref::gold_001, spice_ref::gold_001_first, spice_ref::gold_001_n, -45.0 },
        { 0.2, spice_ref::gold_02, spice_ref::gold_02_first, spice_ref::gold_02_n, -40.0 },
    };
    const CircuitVoicing v = makeCircuitVoicing(2);
    for (const Case& c : cases) {
        const double T = 1.0 / spice_ref::kRate, bp = 290.0;
        GoldPreampBlock a;
        a.build(v.gp, T);
        a.set(0.5, 0.15, 0.15, 0.2, 1.0);
        GoldDriveBlock b;
        b.build(v.gd, T);
        b.set(0.15);
        a.initDC(bp);
        b.initDC(bp);
        const double open = (1.0 + v.gd.rSource / v.gp.rLoad) * b.inputShare();
        double err = 0.0, ref = 0.0;
        for (int n = 0; n < c.first + c.n; ++n) {
            const double y = b.process(open * a.process(c.amp * std::sin(2.0 * bf::kPi * 1000.0 * n * T), bp), bp);
            if (n < c.first) continue;
            const double s = c.ref[n - c.first][0];
            err += (y - s) * (y - s);
            ref += s * s;
        }
        const double db = 10.0 * std::log10(err / ref);
        char s[96];
        std::snprintf(s, sizeof s, "input %.2f V peak: output error (dB rel)", c.amp);
        check(db < c.limitDb, s, db, c.limitDb);
    }
}

// the pedals, each one written down once more as a complete circuit for ngspice. There it is not cut
// into blocks, and the diodes and transistors are the models of SPICE. The harmonics up to 8 kHz are
// compared: the anti-aliasing makes the pedals a known fraction of a sample late
static void testPedals()
{
    std::printf("\n== pedals vs ngspice (complete circuits, 192 kHz)\n");
    const double fs = spice_ref::kRate;
    const auto compare = [&](const char* name, auto& pedal, double amp, double f0, double late, const auto& ref, int first, double limit) {
        const int n = static_cast<int>(sizeof ref / sizeof ref[0]);
        std::vector<double> y;
        for (int i = 0; i < first + n; ++i) {
            const double s = pedal.process(amp * std::sin(2.0 * bf::kPi * f0 * i / fs));
            if (i >= first) y.push_back(s);
        }
        double err = 0.0, sum = 0.0;
        for (int k = 1; k * f0 < 8100.0; ++k) {
            const double w = 2.0 * bf::kPi * k * f0 / fs;
            std::complex<double> a, b;
            for (int i = 0; i < n; ++i) {
                a += y[i] * std::polar(1.0, -w * (i - late));
                b += ref[i][0] * std::polar(1.0, -w * i);
            }
            err += std::norm(a - b);
            sum += std::norm(b);
        }
        const double db = 10.0 * std::log10(err / sum);
        char s[96];
        std::snprintf(s, sizeof s, "%s: deviation (dB rel)", name);
        check(pedal.ok() && db < limit, s, db, limit);
    };
    using namespace bf;
    {
        TubeScreamer p; p.prepare(fs); p.set(0.5, 0.5, std::sqrt(1.0 / TubeScreamer::kLevel), 0); p.reset();
        compare("Screamer TS", p, 0.1, 1000.0, 1.5, spice_ref::pedal_ts, spice_ref::pedal_ts_first, -50.0);
    }
    {
        // (the real one turns the signal round, the plugin does not: both overdrives go the same way)
        SoftBreaker p; p.prepare(fs); p.set(0.5, 0.5, std::sqrt(1.0 / SoftBreaker::kLevel), 0); p.reset();
        compare("Velvet Breaker", p, -0.2, 1000.0, 1.5, spice_ref::pedal_bb, spice_ref::pedal_bb_first, -50.0);
    }
    {
        GoldenBlend p; p.prepare(fs); p.set(0.6, 0.5, std::sqrt(1.0 / GoldenBlend::kOutput), 0); p.reset();
        compare("Golden Blend", p, 0.1, 500.0, 2.0, spice_ref::pedal_horse, spice_ref::pedal_horse_first, -50.0);
    }
    const auto fuzz = [&](double amp, const auto& ref, int first, const char* name) {
        Fuzz p; p.prepare(fs);
        PedalSource g; g.c = 300e-12;
        p.setSource(g); p.set(0.8, 1.0, 0.5, 0); p.reset();
        struct Louder {   // VOLUME at its end is more than the original has
            Fuzz& f;
            bool ok() const { return f.ok(); }
            double process(double x) { return f.process(x) / Fuzz::kVolume; }
        } q { p };
        compare(name, q, amp, 500.0, 0.5, ref, first, -50.0);
        check(p.solver().nonConverged() == 0, "  iterations per sample", double(p.solver().iterations()) / double(p.solver().samples()), 24);
    };
    fuzz(0.01, spice_ref::pedal_fuzz_001, spice_ref::pedal_fuzz_001_first, "Round Fuzz, 10 mV");
    fuzz(0.2, spice_ref::pedal_fuzz_02, spice_ref::pedal_fuzz_02_first, "Round Fuzz, 0.2 V");
    {
        OptoCompressor p; p.prepare(fs); p.set(0.5, 1.0, 1.0, 0); p.reset();
        struct Louder { OptoCompressor& c; bool ok() const { return true; } double process(double x) { return c.process(x) / OptoCompressor::kLevel; } } q { p };
        compare("Studio Comp, 0.1 V", q, 0.1, 500.0, 0.0, spice_ref::pedal_comp, spice_ref::pedal_comp_first, -30.0);
        check(p.gainReductionDb() < -6.0, "  gain reduction (dB)", p.gainReductionDb(), -6.0);
    }
    PedalSource longer;   // a single coil and 3 m of cable
    longer.c = 300e-12;
    const auto treble = [&](double amp, const auto& ref, int first, const char* name) {
        TrebleBooster p; p.prepare(fs); p.setSource(longer); p.set(1.0, 0, 0); p.reset();
        // for ngspice the voltages of the PNP transistor have been turned round
        struct Turned { TrebleBooster& b; bool ok() const { return b.ok(); } double process(double x) { return -b.process(-x); } } q { p };
        compare(name, q, amp, 1000.0, 0.5, ref, first, -60.0);
        check(p.solver().nonConverged() == 0, "  iterations per sample", double(p.solver().iterations()) / double(p.solver().samples()), 24);
        check(std::fabs(p.collectorVoltage() + 6.60) < 0.01, "  collector at rest (V)", p.collectorVoltage(), -6.60);
    };
    treble(0.01, spice_ref::pedal_treble_001, spice_ref::pedal_treble_001_first, "London Treble, 10 mV");
    treble(0.2, spice_ref::pedal_treble_02, spice_ref::pedal_treble_02_first, "London Treble, 0.2 V");
    const auto radio = [&](double amp, double limiter, const auto& ref, int first, const char* name, double limit, double reduction) {
        RadioBooster p; p.prepare(fs); p.setSource(longer); p.set(1.0, limiter, 1.0, 0); p.reset();
        compare(name, p, amp, 500.0, 0.0, ref, first, limit);
        check(p.gainReductionDb() < reduction, "  gain reduction (dB)", p.gainReductionDb(), reduction);
    };
    radio(0.2, 0.5, spice_ref::pedal_radio_02, spice_ref::pedal_radio_02_first, "Radio Boost, LIMIT 5, 0.2 V", -50.0, -1.0);
    radio(0.1, 1.0, spice_ref::pedal_radio_01, spice_ref::pedal_radio_01_first, "Radio Boost, LIMIT 10, 0.1 V", -60.0, -3.0);
    const auto boost = [&](double amp, double fat, const auto& ref, int first, const char* name) {
        PureBoost p; p.prepare(fs); p.set(1.0, fat, 0); p.reset();
        compare(name, p, amp, 500.0, 0.5, ref, first, -50.0);
        check(p.solver().nonConverged() == 0, "  iterations per sample", double(p.solver().iterations()) / double(p.solver().samples()), 24);
        check(std::fabs(p.drainVoltage() - 8.114) < 0.01, "  drain at rest (V)", p.drainVoltage(), 8.114);
    };
    boost(0.1, 0.0, spice_ref::pedal_boost_01, spice_ref::pedal_boost_01_first, "Pure Boost, BOOST 10, 0.1 V");
    boost(0.4, 1.0, spice_ref::pedal_boost_fat, spice_ref::pedal_boost_fat_first, "Pure Boost, FAT, driven hard (0.4 V)");
    // its transistors have no junction capacitances here. In ngspice they are worth 0.6 % when it is driven hard
    const auto octave = [&](double amp, double fuzzKnob, double late, const auto& ref, int first, const char* name, double limit) {
        OctaveFuzz p; p.prepare(fs); p.setSource(longer); p.set(fuzzKnob, 1.0, true, 0); p.reset();
        compare(name, p, amp, 500.0, late, ref, first, limit);
        check(p.solver().nonConverged() == 0, "  iterations per sample", double(p.solver().iterations()) / double(p.solver().samples()), 24);
    };
    octave(0.05, 0.5, 0.5, spice_ref::pedal_octave_005, spice_ref::pedal_octave_005_first, "Octave Fuzz, FUZZ 5, 50 mV", -50.0);
    // ngspice starts this one a microsecond later (pedal_octave.cir)
    octave(0.3, 0.98, 0.5 - 1e-6 * fs, spice_ref::pedal_octave_03, spice_ref::pedal_octave_03_first, "Octave Fuzz, FUZZ 9.8, 0.3 V", -42.0);
    const auto vibe = [&](double amp, const auto& ref, int first, const char* name, double limit) {
        struct Still {   // in a moment of bright light
            Vibe v;
            bool ok() const { return true; }
            double process(double x) { return v.process(x) / Vibe::kLevel; }
        } p;
        p.v.prepare(fs); p.v.set(0.4, 1.0, false, 0); p.v.reset();
        for (int i = 0; i < 38400; ++i) p.v.process(0.0);
        p.v.hold(true);
        compare(name, p, amp, 500.0, 0.0, ref, first, limit);
    };
    vibe(0.1, spice_ref::pedal_vibe_01, spice_ref::pedal_vibe_01_first, "Liquid Vibe, 0.1 V", -30.0);
    vibe(1.0, spice_ref::pedal_vibe_1, spice_ref::pedal_vibe_1_first, "Liquid Vibe, 1 V", -24.0);
    const auto wah = [&](double pedal, double amp, double f0, const PedalSource& from, const auto& ref, int first, const char* name, double limit) {
        struct Inverted { Wah w; bool ok() const { return true; } double process(double x) { return -w.process(x); } } p;
        p.w.prepare(fs); p.w.setSource(from); p.w.set(pedal, false, 0.0, 0.5); p.w.reset();
        compare(name, p, amp, f0, 1.0 / 3.0, ref, first, limit);
    };
    const PedalSource low { 1e-6, 1e3, 1e-12, 1e-3, 1e9, 1e-12 }, single { 2.4, 6e3, 100e-12, 1.0, 200e3, 200e-12 };
    wah(0.6, 0.3, 1000.0, low, spice_ref::pedal_wah_03, spice_ref::pedal_wah_03_first, "Blues Wah, 0.3 V", -18.0);
    wah(0.6, 1.5, 1000.0, low, spice_ref::pedal_wah_15, spice_ref::pedal_wah_15_first, "Blues Wah, 1.5 V", -18.0);
    wah(0.9, 0.3, 1500.0, single, spice_ref::pedal_wah_guitar, spice_ref::pedal_wah_guitar_first, "Blues Wah behind a pickup", -18.0);

    // anti-aliasing: what mean() gives for a step is the mean of the curve over this step
    const auto meanError = [](auto curve, double span) {
        double worst = 0.0, from = 0.0;
        for (int k = 1; k < 2000; ++k) {
            const double to = span * std::sin(0.37 * k) * std::pow(10.0, -4.0 * std::fabs(std::sin(0.011 * k)));
            const int n = 2000;   // Simpson
            double sum = 0.0;
            auto c = curve;
            for (int i = 0; i <= n; ++i) sum += (i == 0 || i == n ? 1.0 : (i & 1 ? 4.0 : 2.0)) * c.value(from + (to - from) * i / n);
            const double want = sum / (3.0 * n), got = curve.mean(to);
            worst = std::max(worst, std::fabs(got - want) / std::max(std::fabs(want), 1e-3 * std::fabs(c.value(span))));
            from = to;
        }
        return worst;
    };
    ckt::DiodePair d(ped::kSiIs, ped::kSiN * ped::kVt), g(ped::kGeIs, ped::kGeN * ped::kVt);
    d.setLoad(-300e3); g.setLoad(-1e3);
    const double e1 = meanError(d, 40.0), e2 = meanError(g, 10.0), e3 = meanError(ckt::OpAmpRails(3.3), 12.0);
    check(e1 < 1e-4, "silicon diodes: mean over a step, relative error", e1, 1e-4);
    check(e2 < 1e-4, "germanium diodes: mean over a step, relative error", e2, 1e-4);
    check(e3 < 1e-4, "op-amp at its supply: mean over a step, relative error", e3, 1e-4);
    struct Shut {
        ckt::CutOff c;
        double last = 1.0;
        double value(double u) const { const double r = 0.12; return u >= r ? u : u > -r ? (u + r) * (u + r) / (4.0 * r) : 0.0; }
        double mean(double u) { const double m = 0.5 * (u + last) + c.add(u); last = u; return m; }
    } shut;
    shut.mean(0.0);
    const double e4 = meanError(shut, 5.0);
    check(e4 < 1e-4, "transistor that shuts: mean over a step, relative error", e4, 1e-4);

    // resting point of the transistors and what BIAS does with it
    double vc[3];
    for (int k = 0; k < 3; ++k) {
        Fuzz p; p.prepare(fs); p.set(0.5, 0.5, 0.5 * k, 0); p.reset();
        vc[k] = p.collectorVoltage();
    }
    check(std::fabs(vc[1] - 4.5) < 0.4, "Round Fuzz: second collector at rest, BIAS 5 (V)", vc[1], 4.5);
    check(vc[0] < 0.6 && vc[2] > 6.0, "Round Fuzz: the same with BIAS 0 / 10, difference (V)", vc[2] - vc[0], 5.4);
    {
        // prepared again, for another sample rate for example: the same as a new one
        Fuzz used, fresh;
        const PedalSource src = PedalSource::guitar(1, 6.0, 0.7);
        double most = 0.0;
        for (double rate : { 96e3, fs }) {
            used.prepare(rate); used.setSource(src); used.set(0.7, 0.4, 0.3, 0); used.reset();
            for (int i = 0; i < 2000; ++i) used.process(0.2 * std::sin(2.0 * bf::kPi * 500.0 * i / rate));
        }
        used.prepare(fs); used.setSource(src); used.set(0.7, 0.4, 0.3, 0); used.reset();
        fresh.prepare(fs); fresh.setSource(src); fresh.set(0.7, 0.4, 0.3, 0); fresh.reset();
        for (int i = 0; i < 4000; ++i) {
            const double x = 0.2 * std::sin(2.0 * bf::kPi * 500.0 * i / fs);
            most = std::fmax(most, std::fabs(used.process(x) - fresh.process(x)));
        }
        check(most == 0.0, "Round Fuzz, prepared again: difference from a new one", most, 0.0);
    }
    {
        // turning its pots, which carry direct current: silent without a signal
        Fuzz p; p.prepare(fs); p.set(0.8, 0.5, 0.5, 0); p.reset();
        double loud = 0.0, thump = 0.0;
        for (int i = 0; i < 40000; ++i) loud = std::fmax(loud, std::fabs(p.process(0.2 * std::sin(2.0 * bf::kPi * 500.0 * i / fs))));
        for (int i = 0; i < 400000; ++i) p.process(0.0);
        for (int k = 0; k < 400; ++k) {
            const double a = 0.5 + 0.5 * std::cos(2.0 * bf::kPi * k / 100.0);
            p.set(k < 200 ? a : 0.8, 0.5, k < 200 ? 0.5 : a, 128);
            for (int i = 0; i < 128; ++i) thump = std::fmax(thump, std::fabs(p.process(0.0)));
        }
        const double d = 20.0 * std::log10(thump / loud + 1e-12);
        check(d < -80.0 && p.ok(), "Round Fuzz: turning FUZZ and BIAS without a signal (dB)", d, -80.0);
    }
    {
        // far more than a guitar with a boost can give, while the knobs jump about: the output stays
        // in bounds, and the pedal is silent again afterwards
        const auto torture = [&](const char* name, auto&& make, double most) {
            double peak = 0.0, rest = 0.0;
            bool finite = true;
            for (double rate : { 96e3, fs, 2.0 * fs })
                for (double amp : { 1.0, 10.0, 300.0, 10000.0 }) {
                    auto p = make(rate);
                    unsigned seed = 1;
                    const auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 9) / 8388608.0; };
                    for (int i = 0; i < 40000; ++i) {
                        if (i % 128 == 0) {   // one after the other: compilers evaluate arguments in different order
                            const double k1 = rnd(), k2 = rnd(), k3 = rnd();
                            p.set(k1, k2, k3, 128);
                        }
                        const double y = p.process(amp * (2.0 * rnd() - 1.0));
                        finite = finite && std::isfinite(y);
                        if (amp < 20.0) peak = std::fmax(peak, std::fabs(y));
                    }
                    // the capacitors of the vibe empty through photocells in the dark: a few seconds after 10 V
                    for (int i = 0; i < static_cast<int>(5.0 * rate); ++i) p.process(0.0);
                    for (int i = 0; i < 1000; ++i) rest = std::fmax(rest, std::fabs(p.process(0.0)));
                    finite = finite && p.ok();
                }
            char s[96];
            std::snprintf(s, sizeof s, "%s: 1 V to 10 kV of noise, jumping knobs, peak (V)", name);
            check(finite && peak < most && peak > 0.05, s, peak, most);
            std::snprintf(s, sizeof s, "%s: silent again afterwards (V)", name);
            check(rest < 1e-4, s, rest, 1e-4);
        };
        const auto plain = [](auto p) { return [p](double rate) mutable { p.prepare(rate); p.set(0.5, 0.5, 0.5, 0); p.reset(); return p; }; };
        torture("Screamer TS", plain(TubeScreamer()), 20.0);
        torture("Velvet Breaker", plain(SoftBreaker()), 20.0);
        torture("Golden Blend", plain(GoldenBlend()), 20.0);
        torture("Round Fuzz behind a pedal", [](double rate) {
            Fuzz p; p.prepare(rate); p.setSource(PedalSource::pedal()); p.set(0.5, 0.5, 0.5, 0); p.reset(); return p; }, 20.0);
        torture("Round Fuzz", plain(Fuzz()), 20.0);
        // the new ones of 8.1, which have knobs of another kind
        struct Comp { OptoCompressor c; bool ok() const { return true; } void prepare(double r) { c.prepare(r); } void reset() { c.reset(); }
                      void set(double a, double b, double, int n) { c.set(a, b, 1.0, n); } double process(double x) { return c.process(x); } };
        struct Swirl { Vibe v; bool ok() const { return true; } void prepare(double r) { v.prepare(r); } void reset() { v.reset(); }
                       void set(double a, double b, double c, int n) { v.set(a, b, c > 0.5, n); } double process(double x) { return v.process(x); } };
        struct Quack { Wah w; bool ok() const { return true; } void prepare(double r) { w.prepare(r); } void reset() { w.reset(); }
                       void set(double a, double b, double c, int) { w.set(a, c > 0.5, b, c); } double process(double x) { return w.process(x); } };
        torture("Studio Comp", plain(Comp()), 20.0);
        torture("Liquid Vibe", plain(Swirl()), 20.0);
        torture("Blues Wah", plain(Quack()), 20.0);
        // the two of 13.0. The boost gives up to 6 V
        struct Boost { PureBoost p; bool ok() const { return p.ok(); } void prepare(double r) { p.prepare(r); } void reset() { p.reset(); }
                       void set(double a, double b, double, int n) { p.set(a, b, n); } double process(double x) { return p.process(x); } };
        struct Up { OctaveFuzz p; bool ok() const { return p.ok(); } void prepare(double r) { p.prepare(r); } void reset() { p.reset(); }
                    void set(double a, double b, double c, int n) { p.set(a, b, c > 0.5, n); } double process(double x) { return p.process(x); } };
        torture("Pure Boost", plain(Boost()), 20.0);
        torture("Octave Fuzz", plain(Up()), 20.0);
    }
}

// operating points of the amps and how the circuit controls move them
static void testAmps()
{
    std::printf("\n== amps: operating points and circuit controls\n");
    // Steel, Carbon, Stack and the Gold ODS after its drawing: two tubes per side
    const double idleMa[kModels] = { 22.0, 36.5, 76.0, 35.0, 70.0, 58.0, 38.0, 72.0 };
    for (int m = 0; m < kModels; ++m) {
        auto idle = [&](CircuitControls c) {
            c.rectifier = makeCircuitVoicing(m).nativeRect;
            auto a = std::make_unique<CircuitAmp>();
            a->prepare(48000.0, 4, m, 1, c);
            return a->ok() ? a->idleCurrent() * 1e3 : -1.0;
        };
        CircuitControls c;
        const double nom = idle(c);
        char s[96];
        std::snprintf(s, sizeof s, "%s: idle current per tube (mA)", names[m]);
        check(std::abs(nom - idleMa[m]) < 0.15 * idleMa[m], s, nom, idleMa[m]);
        c = {}; c.bias = 1.0;
        const double hot = idle(c);
        c = {}; c.bias = 0.0;
        const double cold = idle(c);
        std::snprintf(s, sizeof s, "%s: bias hot / cold idle ratio", names[m]);
        check(hot > 1.1 * nom && cold < 0.9 * nom, s, hot / cold, 1.2);
        c = {}; c.variac = 0.0;
        const double low = idle(c);
        c = {}; c.tubeAge = 1.0;
        const double old = idle(c);
        std::snprintf(s, sizeof s, "%s: variac 80 %% and worn tubes lower the idle", names[m]);
        check(low < 0.9 * nom && old < 0.9 * nom, s, std::max(low, old) / nom, 0.9);
    }
}

// the Steel against the voltages known of the original, its filter switches
// and its headroom
static void testSteel()
{
    std::printf("\n== Steel: voltages, filter switches, headroom\n");
    CircuitControls c;
    c.rectifier = 1;
    auto a = std::make_unique<CircuitAmp>();
    a->prepare(48000.0, 4, 4, 2, c);
    const double neg = a->driver(0).cathode();
    check(std::fabs(a->bPlus(0) - 440.0) < 10.0, "plate supply (V; original 440)", a->bPlus(0), 440.0);
    check(std::fabs(neg + 40.4) < 9.0 && std::fabs(a->driver(0).grid() - neg) < 0.5, "driver cathodes = power grids (V; original -40.4)", neg, -40.4);

    // small-signal gain of the preamp in dB
    auto gain = [&](double low, double high, double f) {
        CircuitControls k = c;
        k.lowFilter = low; k.highFilter = high; k.volume = 0.3;
        k.treble = 0.25; k.middle = 0.35; k.bass = 0.1;
        a->prepare(48000.0, 4, 4, 2, k);
        const int n = 48000;
        double sc = 0.0, ss = 0.0;
        for (int i = 0; i < 2 * n; ++i) {
            const double w = 2.0 * bf::kPi * f * i / 192000.0;
            const double y = a->preamp(1e-3 * std::sin(w));
            if (i >= n) { sc += y * std::cos(w); ss += y * std::sin(w); }
        }
        return 20.0 * std::log10(std::hypot(sc, ss) * 2.0 / n / 1e-3);
    };
    double loPrev = -1e9, hiPrev = -1e9, minStep = 1e9;
    double lo[6], hi[6];
    for (int k = 0; k < 6; ++k) {
        lo[k] = gain(k, 3, 80.0) - gain(k, 3, 1000.0);
        hi[k] = gain(2, k, 4000.0) - gain(2, k, 400.0);
        if (k) minStep = std::fmin(minStep, std::fmin(std::fabs(lo[k] - loPrev), hi[k] - hiPrev));
        loPrev = lo[k]; hiPrev = hi[k];
    }
    check(std::fabs(lo[5] - lo[0]) > 4.0, "low filter 1 .. 6: range at 80 Hz (dB)", std::fabs(lo[5] - lo[0]), 4.0);
    check(hi[5] - hi[0] > 12.0, "high filter 1 .. 6: range at 4 kHz (dB)", hi[5] - hi[0], 12.0);
    check(minStep > 0.2, "every position is a step in the same direction (dB)", minStep, 0.2);
    std::printf("       80 Hz: ");
    for (double v : lo) std::printf(" %+.1f", v);
    std::printf("   4 kHz: ");
    for (double v : hi) std::printf(" %+.1f", v);
    std::printf("\n");

    // power amp on its own: harmonics of 440 Hz at half power, and its limit
    auto drive = [&](double volts, double& thd) {
        CircuitControls k = c;
        k.master = 1.0;
        a->prepare(48000.0, 4, 4, 2, k);
        const int n = 48000;
        double q[12] = {};
        double h[12][2] = {};
        for (int i = 0; i < 2 * n; ++i) {
            const double w = 2.0 * bf::kPi * 440.0 * i / 192000.0;
            a->power(volts * std::sin(w));
            const double y = a->powerBlock().speaker();
            if (i >= n) for (int j = 1; j < 12; ++j) { h[j][0] += y * std::cos(j * w); h[j][1] += y * std::sin(j * w); }
        }
        double rest = 0.0;
        for (int j = 1; j < 12; ++j) { q[j] = std::hypot(h[j][0], h[j][1]) * 2.0 / n; if (j > 1) rest += q[j] * q[j]; }
        thd = 100.0 * std::sqrt(rest) / q[1];
        return q[1] * q[1] / 2.0 / 8.0;   // watts into 8 ohms
    };
    double thd = 0.0;
    const double half = drive(4.0, thd);
    // the knee of the true 6L6 is sharper, but at this idle current its curve bends more where one tube
    // takes over from the other
    check(half > 35.0 && thd < 4.0, "power amp: harmonics at half power (%)", thd, 4.0);
    const double full = drive(12.0, thd);
    check(full > 60.0 && full < 110.0, "power amp: driven hard (W)", full, 60.0);
}

// the Carbon against the voltages known of the original, its three switches, the contour
// control, and the headroom its owners praise: clean with a single coil in the middle of the gain
static void testCarbon()
{
    std::printf("\n== Carbon: voltages, switches, headroom\n");
    CircuitControls c;
    c.rectifier = 1;
    c.bright = 0.0; c.volume = 0.13; c.treble = 0.33; c.middle = 0.45; c.bass = 0.11;
    auto a = std::make_unique<CircuitAmp>();
    a->prepare(48000.0, 4, 5, 2, c);
    check(std::fabs(a->bPlus(0) - 440.0) < 10.0, "plate supply (V; original 440)", a->bPlus(0), 440.0);
    check(std::fabs(a->bPlus(3) - 285.0) < 12.0, "preamp supply (V; original about 285)", a->bPlus(3), 285.0);

    // small-signal gain up to the speaker in dB
    auto gain = [&](double bright, double mid, double deep, double contour, double f) {
        CircuitControls k = c;
        k.bright = bright; k.mid = mid; k.deep = deep; k.presence = contour;
        a->prepare(48000.0, 4, 5, 2, k);
        a->freezeSupply(true);
        const int n = 19200;
        std::complex<double> h;
        for (int i = 0; i < 2 * n; ++i) {
            const double y = a->power(a->preamp(1e-3 * std::sin(2.0 * bf::kPi * f * i / 192000.0)));
            if (i >= n) h += y * std::polar(1.0, -2.0 * bf::kPi * f * i / 192000.0);
        }
        return 20.0 * std::log10(std::abs(h) * 2.0 / n / 1e-3);
    };
    const double f[5] = { 100.0, 250.0, 700.0, 3000.0, 6000.0 };
    double stock[5], bright[5], mid[5], deep[5], cut[5];
    for (int k = 0; k < 5; ++k) {
        stock[k] = gain(0, 0, 0, 0.5, f[k]);
        bright[k] = gain(1, 0, 0, 0.5, f[k]) - stock[k];
        mid[k] = gain(0, 1, 0, 0.5, f[k]) - stock[k];
        deep[k] = gain(0, 0, 1, 0.5, f[k]) - stock[k];
        cut[k] = gain(0, 0, 0, 0.0, f[k]) - stock[k];
    }
    check(bright[4] > 5.0 && std::fabs(bright[1]) < 0.5, "Bright: 6 kHz up, lows untouched (dB)", bright[4], 5.0);
    check(mid[2] > 2.5 && mid[2] > mid[0] + 2.0 && mid[2] > mid[4] + 2.0, "Mid: raises the mids (dB at 700 Hz)", mid[2], 2.5);
    check(deep[1] > 1.5 && deep[0] > 0.7 && std::fabs(deep[3]) < 0.3, "Deep: raises lows and low mids (dB at 250 Hz)", deep[1], 1.5);
    check(cut[3] < -7.0 && std::fabs(cut[0]) < 1.0, "Contour at 0: takes off the treble (dB at 3 kHz)", cut[3], -7.0);

    // 440 Hz and master on ten: distortion at the speaker with a single coil played normally (0.1 V)
    // and struck hard (0.3 V)
    auto play = [&](double volume, double level, double& watts) {
        CircuitControls k = c;
        k.volume = volume; k.master = 1.0;
        a->prepare(48000.0, 4, 5, 2, k);
        a->freezeSupply(false);   // the power depends on how far the supply gives in
        const int n = 19200 * 2;
        std::complex<double> h[8] {};
        for (int i = 0; i < 2 * n; ++i) {
            const double w = 2.0 * bf::kPi * 440.0 * i / 192000.0;
            const double y = a->power(a->preamp(level * std::sin(w))) * a->vMax();
            if (i >= n) for (int q = 1; q < 8; ++q) h[q] += y * std::polar(2.0 / n, -q * w);
        }
        double sum = 0.0;
        for (int q = 2; q < 8; ++q) sum += std::norm(h[q]);
        watts = std::norm(h[1]) / 16.0;
        return std::sqrt(sum / std::norm(h[1]));
    };
    double watts = 0.0;
    const double half = play(0.13, 0.1, watts);
    // measured as voltage: the impedance of the speaker rises for the overtones
    const double clean = 0.085;
    check(half < clean && watts > 30.0, "gain 5, single coil played normally: clean at 30 W and more (THD)", half, clean);
    const double full = play(1.0, 0.3, watts);
    check(full > 0.12, "gain 10: breaks up (THD)", full, 0.12);
    check(watts > 60.0, "gain 10: power into 8 ohm (W)", watts, 60.0);
    std::printf("       100/250/700/3k/6k Hz  Bright");
    for (double v : bright) std::printf(" %+.1f", v);
    std::printf("  Mid");
    for (double v : mid) std::printf(" %+.1f", v);
    std::printf("  Deep");
    for (double v : deep) std::printf(" %+.1f", v);
    std::printf("  Contour 0");
    for (double v : cut) std::printf(" %+.1f", v);
    std::printf("\n");
}

// level and distortion at the speaker of a whole amp, 440 Hz, the supply free to give in
struct Played { double watts, thd; };
static Played played(CircuitAmp& a, int model, int cab, const CircuitControls& c, double volts)
{
    a.prepare(48000.0, 4, model, cab, c);
    const int n = 19200 * 2;
    std::complex<double> h[8] {};
    for (int i = 0; i < 2 * n; ++i) {
        const double w = 2.0 * bf::kPi * 440.0 * i / 192000.0;
        const double y = a.power(a.preamp(volts * std::sin(w))) * a.vMax();
        if (i >= n) for (int q = 1; q < 8; ++q) h[q] += y * std::polar(2.0 / n, -q * w);
    }
    double sum = 0.0;
    for (int q = 2; q < 8; ++q) sum += std::norm(h[q]);
    return { std::norm(h[1]) / 16.0, std::sqrt(sum / std::norm(h[1])) };   // watts as if into 8 ohms
}
// small-signal gain from the input to the speaker in dB
static double tone(CircuitAmp& a, int model, int cab, const CircuitControls& c, double f)
{
    a.prepare(48000.0, 4, model, cab, c);
    a.freezeSupply(true);
    const int n = 19200;
    std::complex<double> h;
    for (int i = 0; i < 2 * n; ++i) {
        const double y = a.power(a.preamp(1e-3 * std::sin(2.0 * bf::kPi * f * i / 192000.0))) * a.vMax();
        if (i >= n) h += y * std::polar(1.0, -2.0 * bf::kPi * f * i / 192000.0);
    }
    return 20.0 * std::log10(std::abs(h) * 2.0 / n / 1e-3);
}

// gain from the input to the speaker in dB at this input, with the supply as it sags then
static double level(CircuitAmp& a, int model, int cab, const CircuitControls& c, double f, double volts)
{
    a.prepare(48000.0, 4, model, cab, c);
    const int n = 192000 / 4;
    std::complex<double> h;
    for (int i = 0; i < 2 * n; ++i) {
        const double w = 2.0 * bf::kPi * f * i / 192000.0, y = a.power(a.preamp(volts * std::sin(w))) * a.vMax();
        if (i >= n) h += y * std::polar(2.0 / n, -w);
    }
    return 20.0 * std::log10(std::abs(h) / volts);
}

// the two amps of 12.0: what makes them what they are
static void testTexasStack()
{
    std::printf("\n== Texas and Stack: power, tone, two channels\n");
    auto a = std::make_unique<CircuitAmp>();
    CircuitControls c;
    c.rectifier = 0; c.master = 1.0; c.presence = 0.0; c.bright = 0.0; c.treble = 0.3; c.bass = 0.15;
    c.volume = 0.1;
    Played p = played(*a, 6, 8, c, 0.15);
    std::printf("       Texas, volume 0.1, 0.15 V: %.1f W, %.1f %%\n", p.watts, 100 * p.thd);
    c.volume = 0.5;
    p = played(*a, 6, 8, c, 0.3);
    check(p.watts > 40.0 && p.watts < 75.0, "Texas: driven hard (W; original about 40 clean)", p.watts, 40.0);
    check(p.thd > 0.12, "Texas: breaks up (THD)", p.thd, 0.12);
    c.volume = 0.1;
    const double dull = tone(*a, 6, 8, c, 5000.0) - tone(*a, 6, 8, c, 400.0);
    c.bright = 1.0;
    const double bright = tone(*a, 6, 8, c, 5000.0) - tone(*a, 6, 8, c, 400.0) - dull;
    check(bright > 4.0 && bright < 14.0, "Texas: Bright at a low volume (dB at 5 kHz)", bright, 4.0);
    // where the knob VOLUME makes it break up. A real one at 5 plays 0.18 V 6.1 dB quieter than ten times 0.018 V (220 Hz,
    // Bright, much treble), docs/real-devices.md. At 2 the amp is still clean there
    c.treble = 0.86; c.bass = 0.29; c.middle = 0.32;
    const auto lost = [&](double knob) {
        c.volume = bf::potShare(0.1 * knob, bf::ampPots(6).volume);
        return level(*a, 6, 8, c, 220.0, 0.0177) - level(*a, 6, 8, c, 220.0, 0.177);
    };
    const double at5 = lost(5.0), at2 = lost(2.0);
    check(at5 > 4.6 && at5 < 7.6, "Texas: VOLUME 5 breaks up where the real one does (dB)", at5, 6.1);
    check(at2 < 0.5, "Texas: VOLUME 2 is still clean there (dB)", at2, 0.5);

    c = CircuitControls {};
    c.rectifier = 1; c.master = 1.0; c.presence = 0.0; c.bright = 0.0; c.treble = 0.3; c.middle = 0.5; c.bass = 0.15;
    c.volume = 0.05; c.volume2 = 0.0;
    p = played(*a, 7, 7, c, 0.15);
    std::printf("       Stack, volume 0.05, 0.15 V: %.1f W, %.1f %%\n", p.watts, 100 * p.thd);
    c.volume = 0.7;
    p = played(*a, 7, 7, c, 0.3);
    check(p.watts > 95.0 && p.watts < 170.0, "Stack: driven hard (W; original 100 clean)", p.watts, 95.0);
    check(p.thd > 0.2, "Stack: distorts (THD)", p.thd, 0.2);
    // the same volume on one channel, then on the other
    const double f[4] = { 80.0, 400.0, 3000.0, 6000.0 };
    double one[4], two[4], both[4];
    for (int k = 0; k < 4; ++k) {
        c.volume = 0.1; c.volume2 = 0.0; one[k] = tone(*a, 7, 7, c, f[k]);
        c.volume = 0.0; c.volume2 = 0.1; two[k] = tone(*a, 7, 7, c, f[k]);
        c.volume = 0.1; both[k] = tone(*a, 7, 7, c, f[k]);
    }
    std::printf("       80/400/3k/6k Hz  channel I");
    for (double v : one) std::printf(" %+.1f", v);
    std::printf("  II");
    for (double v : two) std::printf(" %+.1f", v);
    std::printf("  both");
    for (double v : both) std::printf(" %+.1f", v);
    std::printf("\n");
    check(two[0] > one[0] + 6.0, "Stack: channel II has the lows (dB over channel I at 80 Hz)", two[0] - one[0], 6.0);
    check(one[2] > two[2] + 2.0, "Stack: channel I has the highs (dB over channel II at 3 kHz)", one[2] - two[2], 2.0);
    check(both[0] > one[0] + 6.0 && both[2] > two[2] + 3.0, "Stack: both patched together have both (dB at 80 Hz)", both[0] - one[0], 6.0);
    double pres[2];
    for (int k = 0; k < 2; ++k) { c.presence = 0.0; pres[k] = -tone(*a, 7, 7, c, k ? 1600.0 : 100.0); c.presence = 0.9; pres[k] += tone(*a, 7, 7, c, k ? 1600.0 : 100.0); }
    check(pres[1] > 6.0 && pres[1] < 9.0 && std::fabs(pres[0]) < 0.5, "Stack: presence at 9 (dB at 1.6 kHz; 7.7 on an original)", pres[1], 6.0);
}

// a cranked power stage: when a tube cuts off, the leakage inductance of the
// output transformer meets its winding capacitance (5.0); without it the
// plates jumped by kilovolts within one sample (aliasing, Newton failures)
static void testCranked()
{
    std::printf("\n== cranked power stage: flyback and convergence\n");
    for (int m = 0; m < kModels; ++m)
        for (int f : { 4, 8 }) {
            CircuitControls c;
            c.volume = c.volume2 = 0.9;
            c.master = 0.9;
            auto a = std::make_unique<CircuitAmp>();
            a->prepare(48000.0, f, m, 0, c);
            const double fo = 48000.0 * f;
            const int n = static_cast<int>(0.5 * fo);
            const long long nc0 = a->newtonFailures();
            double peak = 0.0;
            for (int i = 0; i < n; ++i) {
                const double x = 0.6 * std::sin(2.0 * 3.141592653589793 * 1499.0 * i / fo)
                               + 0.3 * std::sin(2.0 * 3.141592653589793 * 196.0 * i / fo);
                a->power(a->preamp(x));
                peak = std::max(peak, std::max(std::fabs(a->powerBlock().dk().portVoltage(0)),
                                               std::fabs(a->powerBlock().dk().portVoltage(2))));
            }
            const long long nc = a->newtonFailures() - nc0;
            const double ratio = peak / a->bPlus(0);
            char s[96];
            std::snprintf(s, sizeof s, "%s %dx: plate peak / B+ (flyback limited)", names[m], f);
            // 2x is normal push-pull swing; version 4.0: up to 5.2. The inductance of the voice coil
            // pushes hard: up to 1.9 kV, which power tubes are made for (EL34: 2 kV)
            const double limit = 4.25;
            check(ratio < limit, s, ratio, limit);
            std::snprintf(s, sizeof s, "%s %dx: Newton failures in 0.5 s at full drive", names[m], f);
            check(nc == 0, s, static_cast<double>(nc), 0.0);   // 4.0: up to 342
        }
}

// the quick solver (6.0: one or two Newton steps per sample) against the fully
// converged solution of the same circuits: clean, played hard, and everything
// on ten with a boost in front
static void testAccuracy()
{
    std::printf("\n== quick solver vs fully converged solution\n");
    struct Case { const char* name; double level, volume, master; int factor; double limitDb; };
    static const Case cases[] = {
        { "clean, 4x", 0.1, 0.3, 0.5, 4, -90.0 },
        { "hard, 8x", 0.6, 0.6, 0.6, 8, -90.0 },
        { "all on ten, boosted, 4x", 1.5, 1.0, 1.0, 4, -90.0 },
    };
    struct Result { double db = 0.0, own = 0.0, iter = 0.0; long long nc = 0, ncRef = 0; };
    Result res[kModels][3];
    std::vector<std::thread> pool;
    for (int m = 0; m < kModels; ++m)
        pool.emplace_back([m, &res] {
            for (int k = 0; k < 3; ++k) {
                const Case& cs = cases[k];
                CircuitControls c;
                c.volume = c.volume2 = cs.volume;   // (the second one: only the Stack)
                c.master = cs.master;
                const double fo = 48000.0 * cs.factor;
                // b: the solver alone, small steps at the same samples as in a.
                // o: decides on its own, so the switching to and fro counts as well
                auto a = std::make_unique<CircuitAmp>(), b = std::make_unique<CircuitAmp>(), o = std::make_unique<CircuitAmp>();
                for (auto* p : { a.get(), b.get(), o.get() }) p->prepare(48000.0, cs.factor, m, 0, c);
                b->setExact(true);
                b->followSteps(a.get());
                o->setExact(true);
                const long long na = a->newtonFailures(), nb = b->newtonFailures();
                double err = 0.0, ref = 0.0, errOwn = 0.0;
                const int n = static_cast<int>(0.4 * fo);
                for (int i = 0; i < n; ++i) {
                    const double t = i / fo, env = std::exp(-6.0 * std::fmod(t, 0.2));   // plucked chord
                    double x = 0.0;
                    for (double f : { 110.0, 164.8, 277.2 })
                        for (int h = 1; h < 8; ++h) x += std::sin(2.0 * 3.141592653589793 * f * h * t) / h;
                    x *= 0.35 * cs.level * env;
                    const double ya = a->power(a->preamp(x)), yb = b->power(b->preamp(x)), yo = o->power(o->preamp(x));
                    err += (ya - yb) * (ya - yb);
                    errOwn += (ya - yo) * (ya - yo);
                    ref += yb * yb;
                }
                Result& r = res[m][k];
                r.own = 10.0 * std::log10(errOwn / ref + 1e-30);
                r.db = 10.0 * std::log10(err / ref + 1e-30);
                r.nc = a->newtonFailures() - na;
                r.ncRef = b->newtonFailures() - nb;
                const auto& pi = a->phaseInverter().dk();
                r.iter = double(pi.iterations()) / double(pi.samples());
            }
        });
    for (auto& t : pool) t.join();
    for (int m = 0; m < kModels; ++m)
        for (int k = 0; k < 3; ++k) {
            const Result& r = res[m][k];
            char s[112];
            std::snprintf(s, sizeof s, "%s %s: deviation (dB; %.2f iterations)", names[m], cases[k].name, r.iter);
            check(r.db < cases[k].limitDb, s, r.db, cases[k].limitDb);
            std::snprintf(s, sizeof s, "%s %s: with small steps chosen anew (dB)", names[m], cases[k].name);
            check(r.own < -70.0, s, r.own, -70.0);
            std::snprintf(s, sizeof s, "%s %s: Newton failures (reference: %lld)", names[m], cases[k].name, r.ncRef);
            check(r.nc == 0, s, static_cast<double>(r.nc), 0.0);
        }
}

// the polynomial behind the LFOs of reverb and delay
static void testSinCycle()
{
    double err = 0.0;
    for (int i = 0; i <= 200000; ++i) {
        const double x = i * 1e-5;   // 0 .. 2 cycles
        err = std::max(err, std::fabs(bf::sinCycle(x) - std::sin(2.0 * 3.141592653589793 * x)));
    }
    check(err < 1e-9, "sinCycle: max deviation from sin", err, 1e-9);
}

// reverb driver stage and optical tremolo (5.0)
static void testReverbTremolo()
{
    std::printf("\n== reverb driver and optical tremolo\n");
    const double fs = 48000.0;
    ReverbDriverBlock d;
    check(d.build(ReverbDriverBlock::Config(), 1.0 / fs), "driver: compile", 1, 1);
    d.initDC(400.0);
    check(d.current() > 2.5e-3 && d.current() < 6e-3, "driver: idle current (mA)", d.current() * 1e3, 3.5);
    auto gainAt = [&](double f, double a) {
        d.initDC(400.0);
        const int n = static_cast<int>(0.3 * fs);
        double sc = 0, ss = 0;
        int cnt = 0;
        for (int i = 0; i < n; ++i) {
            const double y = d.process(a * std::sin(2 * 3.141592653589793 * f * i / fs), 400.0);
            if (!std::isfinite(y)) return -1.0;
            if (i > n / 2) { sc += y * std::cos(2 * 3.141592653589793 * f * i / fs); ss += y * std::sin(2 * 3.141592653589793 * f * i / fs); ++cnt; }
        }
        return 2 * std::sqrt(sc * sc + ss * ss) / cnt / a;
    };
    // the same by hand: both halves of the tube with their slopes at the idle current, the coupling cap with
    // the grid resistor, the capacitance from plate to grid, and as a load the transformer with the coil of
    // the tank, whose current is what counts
    const ReverbDriverBlock::Config c;
    const double idle = d.current(), vk = idle * c.rk;
    const TriodeOut o = triodeExact(c.tube, 0.5, 400.0 - idle * c.rPri - vk, -vk);
    auto byHand = [&](double f) {
        // the trapezoidal rule sees a slightly higher frequency
        const std::complex<double> s(0.0, 2.0 * fs * std::tan(3.141592653589793 * f / fs)), miller = s * 3.0e-12;
        const std::complex<double> tank = (c.rSec + c.rTank + s * c.lTank) * c.ratio2, primary = s * c.lPri;
        const std::complex<double> both = tank * primary / (tank + primary);
        const std::complex<double> plate = o.dip_dvpk + 1.0 / (both + c.rPri) + miller;
        const std::complex<double> fromGrid = (miller - o.dip_dvgk) / plate;
        const std::complex<double> grid = s * c.cin / (s * c.cin + 1.0 / c.rg + miller * (1.0 - fromGrid));
        const std::complex<double> volts = fromGrid * grid;
        return std::abs(volts * both / (both + c.rPri) / tank * std::sqrt(c.ratio2));
    };
    double off = 0.0;
    for (double f : { 150.0, 400.0, 1000.0, 2500.0, 5000.0 }) off = std::max(off, std::fabs(gainAt(f, 0.05) / byHand(f) - 1.0));
    check(off < 0.02, "driver: small signals from 150 Hz to 5 kHz, as calculated by hand", off, 0.02);
    const double g1k = gainAt(1000.0, 0.05), g100 = gainAt(100.0, 0.05), gBig = gainAt(1000.0, 32.0);
    check(g100 < g1k / 2.0, "driver: bass cut, gain at 100 Hz", g100, g1k / 2.0);
    check(gBig > 0.0 && gBig < g1k / 2.0, "driver: clips when pushed (gain at 32 V in)", gBig, g1k / 2.0);
    // what moves the springs falls by 6 dB per octave at the top, because the coil is an inductance
    const double slope = 20.0 * std::log10(gainAt(4000.0, 0.05) / gainAt(2000.0, 0.05));
    check(slope < -4.5 && slope > -6.5, "driver: slope from 2 to 4 kHz (dB)", slope, -5.5);

    OptoTremolo t;
    t.prepare(fs);
    auto range = [&](double speed, double depth, double& mn, double& mx) {
        t.reset();
        t.set(speed, depth, 0);
        mn = 1.0; mx = 0.0;
        const int n = static_cast<int>(3.0 * fs);
        for (int i = 0; i < n; ++i) {
            const double g = t.process();
            if (i > n / 3) { mn = std::min(mn, g); mx = std::max(mx, g); }
        }
    };
    double mn, mx, mnF, mxF, mn0, mx0;
    range(0.0, 1.0, mn, mx);
    range(1.0, 1.0, mnF, mxF);
    range(0.5, 0.0, mn0, mx0);
    // 50k across 38k of the plate, with 5k of the lit photo resistor: more the original cannot do
    check(20 * std::log10(mn) < -13.0 && 20 * std::log10(mn) > -16.0 && 20 * std::log10(mx) > -0.5, "tremolo: full depth, slow (min dB)", 20 * std::log10(mn), -13.0);
    check(mxF < mx - 0.05, "tremolo: fast speed recovers less (photo resistor memory)", 20 * std::log10(mxF), 20 * std::log10(mx));
    check(mn0 == 1.0, "tremolo: depth 0 leaves the signal alone", mn0, 1.0);
}

// ---------------------------------------------------------------------------
// a loudspeaker on its own, driven by a voltage: the linear circuit of PowerBlock, solved with tiny steps
struct SpeakerOnly {
    explicit SpeakerOnly(const SpeakerValues& v) : s(v) { m.setup(v); }
    void step(double v, double T) noexcept
    {
        const double dV = -s.re * m.coilSource();
        i = (v - dV - emf + s.rle * iLe) / (s.re + s.rle);
        const double vl = s.rle * (i - iLe), dI = m.coneSource();
        iLe += vl * T / s.le;
        spring += T * emf / s.lres;
        emf += T / s.cres * (i + dI - emf / s.rres - spring);
        m.step(v, emf, i, vl, spring, T);
    }
    SpeakerValues s;
    SpeakerMotion m;
    double i = 0.0, iLe = 0.0, emf = 0.0, spring = 0.0;
};

static void testSpeaker()
{
    std::printf("\n== loudspeaker: travel, distortion, heat\n");
    const double T = 1.0 / 384000.0, w = 2.0 * 3.141592653589793;
    // velocity of the cone against the measurements in Yeh/Bank/Karjalainen (DAFx 2008)
    auto harmonics = [&](const SpeakerValues& values, double f, double volts, double (&db)[6], double& travel) {
        SpeakerOnly s(values);
        s.m.setDrive(1.0, 0.0);
        std::complex<double> h[6] {};
        travel = 0.0;
        const int n = static_cast<int>(0.5 / T), from = n - static_cast<int>(std::lround(10.0 / f / T));
        for (int k = 0; k < n; ++k) {
            s.step(volts * std::sin(w * f * k * T) * std::min(1.0, 20.0 * k * T), T);
            if (k < from) continue;
            travel = std::max(travel, std::abs(s.m.travel()));
            for (int a = 1; a < 6; ++a) h[a] += s.emf * std::polar(1.0, -w * f * a * k * T);
        }
        for (int a = 2; a < 6; ++a) db[a] = 20.0 * std::log10(std::abs(h[a]) / std::abs(h[1]));
    };
    {   // the driver under the conditions of the measurement (resonance 71.2 Hz with 117 ohm, Qts 0.64,
        // 22 V). 70 and 140 Hz: their figures 13 and 14; 100 and 200 Hz: from table 1 (sound pressure),
        // less what the overtones are radiated better, as at 70 and 140 Hz
        SpeakerValues v = makeSpeaker(1);
        const double w0 = w * 71.2, qes = 0.64 * 117.0 / 110.0;
        v.re = 7.0; v.rres = 110.0; v.bl = 15.7;
        v.lres = v.re / (w0 * qes);
        v.cres = 1.0 / (w0 * w0 * v.lres);
        const SpeakerTravel t = measuredTravel();
        v.asym = t.asym; v.stiff = t.stiff; v.limit = t.limit; v.gap = t.gap; v.rest = t.rest;
        static const double measured[4][3] = { { 70.0, -23.0, -24.5 }, { 100.0, -36.0, -37.0 }, { 140.0, -42.0, -51.0 }, { 200.0, -43.0, -51.0 } };
        for (const auto& m : measured) {
            double d[6], x;
            harmonics(v, m[0], 22.0, d, x);
            for (int a : { 2, 3 }) {
                char s[80];
                std::snprintf(s, sizeof s, "%.0f Hz, %.1f mm: harmonic %d (dB)", m[0], x, a);
                // below what was measured it may be further away once it cannot be heard any more
                check(d[a] - m[a - 1] < 4.5 && (d[a] - m[a - 1] > -4.5 || d[a] < -50.0), s, d[a], m[a - 1]);
            }
        }
    }

    {   // what the cabinet gets makes a linear speaker move exactly like this one
        SpeakerOnly real(makeSpeaker(1)), linear(makeSpeaker(1));
        real.m.setDrive(2.0, 0.0);
        double e = 0.0, d = 0.0;
        const int n = static_cast<int>(0.4 / T);
        for (int k = 0; k < n; ++k) {
            const double t = k * T;
            real.step((12.0 * std::sin(w * 82.4 * t) + 8.0 * std::sin(w * 1230.0 * t)) * std::min(1.0, 50.0 * t), T);
            linear.step(real.m.acoustic(), T);
            e += real.emf * real.emf + real.i * real.i;
            d += (linear.emf - real.emf) * (linear.emf - real.emf);
        }
        check(10.0 * std::log10(d / e) < -50.0, "acoustic output: difference in the motion (dB)", 10.0 * std::log10(d / e), -50.0);
    }
    {   // voice coil: 20 W for 12 s, then a pause
        SpeakerOnly s(makeSpeaker(1));
        s.m.setDrive(1.0, 0.0);
        const double T2 = 1.0 / 96000.0;
        double cold = 0.0, hot = 0.0, power = 0.0;
        const int n = static_cast<int>(12.0 / T2), part = static_cast<int>(0.1 / T2);
        for (int k = 0; k < n; ++k) {
            s.step(16.0 * std::sqrt(2.0) * std::sin(w * 400.0 * k * T2), T2);
            if (k >= part && k < 2 * part) cold += s.i * s.i;
            if (k >= n - part) { hot += s.i * s.i; power += s.i * s.i * s.s.re * (1.0 + 0.0039 * s.m.temperature()) / part; }
        }
        check(std::abs(s.m.temperature() / (power * s.s.heat) - 1.0) < 0.08, "voice coil: warmer by (K), against power x K/W", s.m.temperature(), power * s.s.heat);
        check(hot < 0.85 * cold, "voice coil: hot, it takes less power (ratio)", hot / cold, 0.85);
        const double before = s.m.temperature();
        s.m.rest(2.0 * s.s.heatTime);
        check(s.m.temperature() < 0.15 * before, "voice coil: cools down in a pause (K)", s.m.temperature(), 0.15 * before);
    }
}

static void testSpeakerInAmp()
{
    const double w = 2.0 * 3.141592653589793;
    std::printf("\n== loudspeaker inside the amps\n");
    // inside the amp the deviations come one step late: that must not matter. And the
    // suspension has to hold the cone: with the knob at the end a linear one would travel up to 3 cm
    static const int cabs[kModels] = { 1, 3, 2, 4, 2, 6, 8, 7 };
    std::vector<std::thread> pool;
    double worst[kModels], loud[kModels], x[kModels];
    for (int m = 0; m < kModels; ++m)
        pool.emplace_back([&, m] {
            double level[2][8];
            auto a = std::make_unique<CircuitAmp>();
            for (int q = 0; q < 2; ++q) {
                CircuitControls c;
                c.rectifier = makeCircuitVoicing(m).nativeRect;
                c.speakerDrive = 3.0;   // the end of the knob
                const int factor = q ? 8 : 4;
                a->prepare(48000.0, factor, m, cabs[m], c);
                a->freezeSupply(true);
                std::complex<double> h[8] {};
                x[m] = 0.0;
                const int n = 24000 * factor, from = n - 4800 * factor;   // 8 periods of 80 Hz
                const double dt = 1.0 / (48000.0 * factor);
                for (int k = 0; k < n; ++k) {
                    const double y = a->power(a->preamp(0.3 * std::sin(w * 80.0 * k * dt) * std::min(1.0, 50.0 * k * dt)));
                    x[m] = std::max(x[m], std::abs(a->powerBlock().motion().travel()));
                    if (k >= from) for (int i = 1; i < 8; ++i) h[i] += y * std::polar(1.0 / (n - from), -w * 80.0 * i * k * dt);
                }
                for (int i = 1; i < 8; ++i) level[q][i] = std::abs(h[i]);
            }
            loud[m] = level[0][1];
            worst[m] = 0.0;
            const double strongest = *std::max_element(level[1] + 1, level[1] + 8);   // not always the fundamental
            for (int i = 1; i < 8; ++i) worst[m] = std::max(worst[m], std::abs(level[0][i] - level[1][i]) / strongest);
            if (!a->ok() || a->newtonFailures() > 0) worst[m] = 1e9;
        });
    for (std::thread& t : pool) t.join();
    for (int m = 0; m < kModels; ++m) {
        char s[80];
        std::snprintf(s, sizeof s, "%s: cone %.1f mm, harmonics at 4x against 8x (dB)", names[m], x[m]);
        check(worst[m] < 0.02 && loud[m] > 0.0 && x[m] < 10.0, s, 20.0 * std::log10(worst[m]), 20.0 * std::log10(0.02));
    }
}

// The amps of 9.0 against their drawings: supply voltages at rest (plates, screens, phase inverter, preamp).
// Texas: AB763 Vibroverb. Brit: the drawing has no voltages, 420 to 450 V were measured in original amps. Gold: the plates were
// measured in number 124 (440 V; the screens have to be just below them), and those of the preamp tubes, too
static void testOriginals()
{
    std::printf("\n== Blackface, Tweed, Gold, Brit, Texas: voltages of the drawings\n");
    struct Drawing { int model; double volts[4], tolerance; };
    static const Drawing drawings[] = {
        { 0, { 420.0, 415.0, 325.0, 268.0 }, 0.025 },
        { 1, { 432.0, 430.0, 385.0, 325.0 }, 0.015 },
        { 2, { 440.0, 437.0, 0.0, 0.0 }, 0.015 },
        { 3, { 435.0, 432.0, 365.0, 315.0 }, 0.035 },
        { 6, { 460.0, 460.0, 450.0, 410.0 }, 0.015 },
    };
    static const char* const node[4] = { "plates", "screens", "phase inverter", "preamp" };
    for (const Drawing& d : drawings) {
        CircuitControls c;
        c.rectifier = makeCircuitVoicing(d.model).nativeRect;
        c.volume = 0.0;
        auto a = std::make_unique<CircuitAmp>();
        a->prepare(48000.0, 4, d.model, 1, c);
        for (int i = 0; i < 48000; ++i) a->power(a->preamp(0.0));
        for (int k = 0; k < 4; ++k) {
            if (d.volts[k] == 0.0) continue;
            char s[96];
            std::snprintf(s, sizeof s, "%s: %s (V)", names[d.model], node[k]);
            check(std::fabs(a->bPlus(k) / d.volts[k] - 1.0) < d.tolerance, s, a->bPlus(k), d.volts[k]);
        }
        if (d.model != 2) continue;
        // two equal stages in each block, 100k at every plate
        const CircuitVoicing v = makeCircuitVoicing(2);
        const double od = a->bPlus(3), in = od - v.rDecIn * (a->preampCurrent(0) + v.inLoad);
        check(std::fabs(in - 0.5e5 * a->preampCurrent(0) - 190.0) < 10.0, "Gold: plates of the input tube (V)", in - 0.5e5 * a->preampCurrent(0), 190.0);
        check(std::fabs(od - 0.5e5 * a->preampCurrent(1) - 200.0) < 10.0, "Gold: plates of the overdrive tube (V)", od - 0.5e5 * a->preampCurrent(1), 200.0);
    }
}

// After a burst of noise the solved loop must not be left in a state where the feedback jumps to and fro while the
// speaker is nearly still: all rates, all amps, knobs, cabinets and levels at random
static void testLoopRest()
{
    std::printf("\n== feedback without delay: comes to rest after bursts, settings at random\n");
    struct Rate { double fs; int factor; };
    static const Rate rates[] = { { 44100.0, 2 }, { 48000.0, 2 }, { 44100.0, 4 }, { 48000.0, 4 }, { 44100.0, 8 }, { 88200.0, 1 }, { 88200.0, 2 },
                                  { 96000.0, 1 }, { 96000.0, 2 }, { 192000.0, 1 } };
    constexpr int kRates = 10, kCases = 200 * kModels;
    double worst[kModels] = {};
    std::mutex lock;
    std::atomic<int> next { 0 };
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t)
        pool.emplace_back([&] {
            auto a = std::make_unique<CircuitAmp>();
            for (int k; (k = next++) < kCases;) {
                uint32_t seed = 1u + 7919u * static_cast<uint32_t>(k);
                auto random = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<double>(seed >> 9) / 8388608.0; };
                for (int i = 0; i < 5; ++i) random();
                const Rate r = rates[k % kRates];
                const int m = k / kRates % kModels;
                CircuitControls c;
                c.master = random() < 0.4 ? 1.0 : random();
                c.presence = random() < 0.4 ? 0.0 : random();
                c.bias = random(); c.variac = random(); c.sag = random(); c.tubeAge = random();
                c.rectifier = static_cast<int>(3.0 * random());
                a->prepare(r.fs, r.factor, m, 1 + static_cast<int>(8.0 * random()), c);
                a->freezeSupply(true);
                const int n = static_cast<int>(0.05 * r.fs) * r.factor, hold = 1 + static_cast<int>(6.0 * random());
                const double level = std::pow(10.0, -0.5 + 2.3 * random()), soft = random() < 0.5 ? 0.0 : 0.3 * random();
                const double w = 2.0 * bf::kPi * 440.0 / (r.fs * r.factor);
                double x = 0.0, off = 0.0;
                for (int i = 0; i < n; ++i) {
                    if (i % hold == 0) x = level * (2.0 * random() - 1.0);
                    a->power(i < n / 3 ? x : soft * std::sin(w * i));
                    if (i > n * 4 / 5) off = std::max(off, std::fabs(a->loopError()));
                }
                const std::lock_guard<std::mutex> hand(lock);
                worst[m] = std::max(worst[m], off);
            }
        });
    for (std::thread& t : pool) t.join();
    for (int m = 0; m < kModels; ++m) {
        char s[96];
        std::snprintf(s, sizeof s, "%s: feedback off what the speaker says (V)", names[m]);
        check(worst[m] < 1.0, s, worst[m], 1.0);
    }
}

// The feedback from the speaker has no delay. So the oversampling must not change what comes out:
// level and distortion of the power amp at 440 Hz and 3.5 kHz, from clean to far overdriven,
// with the presence control at both ends
static void testLoop()
{
    std::printf("\n== feedback without delay: the same at 4x and 8x, played softly at 2x as well\n");
    struct Out { double level, thd; };
    static const int factors[3] = { 2, 4, 8 };
    static const double volts[3] = { 0.3, 3.0, 30.0 }, loopLimit[3] = { 0.4, 0.05, 0.05 };
    static Out out[kModels][2][3][3][2];
    static double off[kModels][2][3];   // the loop does not fit the speaker: rms, relative to the feedback
    long long lost[kModels] = {};
    std::vector<std::thread> pool;
    for (int m = 0; m < kModels; ++m)
        for (int p = 0; p < 2; ++p)
            pool.emplace_back([&, m, p] {
                for (int f = 0; f < 3; ++f) {
                    CircuitControls c;
                    c.master = 1.0;
                    c.presence = p;
                    c.rectifier = makeCircuitVoicing(m).nativeRect;
                    auto a = std::make_unique<CircuitAmp>();
                    a->prepare(48000.0, factors[f], m, m == 1 ? 3 : 4, c);
                    a->freezeSupply(true);
                    const double fs = 48000.0 * factors[f];
                    const double front = m == 0 || m == 5 || m == 6 ? 0.1 : 1.0;   // these begin with a triode stage
                    double error = 0.0, all = 0.0;
                    for (int v = 0; v < 3; ++v)
                        for (int q = 0; q < 2; ++q) {
                            const double hz = q ? 3500.0 : 440.0, w = 2.0 * bf::kPi * hz / fs;
                            const int n = static_cast<int>(0.05 * fs), harmonics = q ? 5 : 20;
                            std::complex<double> h[21] {};
                            for (int i = 0; i < 2 * n; ++i) {
                                const double y = a->power(front * volts[v] * std::sin(w * i));
                                if (i >= n) for (int k = 1; k <= harmonics; ++k) h[k] += y * std::polar(2.0 / n, -w * k * i);
                                error += a->loopError() * a->loopError() / factors[f];
                                all += a->feedback() * a->feedback() / factors[f];
                            }
                            double sum = 0.0;
                            for (int k = 2; k <= harmonics; ++k) sum += std::norm(h[k]);
                            out[m][p][f][v][q] = { std::abs(h[1]), std::sqrt(sum) / std::abs(h[1]) };
                        }
                    off[m][p][f] = std::sqrt(error / all);
                    if (p == 0) lost[m] += a->newtonFailures();
                }
            });
    for (std::thread& t : pool) t.join();
    for (int m = 0; m < kModels; ++m) {
        double level = 0.0, thd = 0.0;
        for (int p = 0; p < 2; ++p)
            for (int f = 0; f < 2; ++f)
                for (int v = 0; v < (factors[f] == 2 ? 1 : 3); ++v)
                    for (int q = 0; q < 2; ++q) {
                        const Out& x = out[m][p][f][v][q], &r = out[m][p][2][v][q];
                        level = std::max(level, std::fabs(20.0 * std::log10(x.level / r.level)));
                        thd = std::max(thd, std::fabs(x.thd - r.thd));
                    }
        char s[96];
        std::snprintf(s, sizeof s, "%s: level against 8x (dB)", names[m]);
        check(level < 0.2, s, level, 0.2);
        std::snprintf(s, sizeof s, "%s: distortion against 8x", names[m]);
        check(thd < 0.01, s, thd, 0.01);
        for (int f = 0; f < 3; ++f) {
            const double worst = std::max(off[m][0][f], off[m][1][f]);
            std::snprintf(s, sizeof s, "%s: loop off the speaker at %dx", names[m], factors[f]);
            check(worst < loopLimit[f], s, worst, loopLimit[f]);
        }
        std::snprintf(s, sizeof s, "%s: Newton failures", names[m]);
        check(lost[m] == 0, s, static_cast<double>(lost[m]), 0.0);
    }
}

// ---------------------------------------------------------------------------------------------
// the page "Inside the Amp": watching does not change a single bit of the sound, and what it shows obeys the laws of
// the circuit: the drop at every resistor belongs to the current through it, the powers add up
static void testInside()
{
    std::printf("\n== inside the amp: the values that the window shows\n");
    for (int m = 0; m < kModels; ++m) {
        CircuitControls c;
        c.master = 1.0;
        auto a = std::make_unique<CircuitAmp>(), b = std::make_unique<CircuitAmp>();
        auto probe = std::make_unique<AmpProbe>();
        auto r = std::make_unique<AmpReading>();
        a->prepare(48000.0, 4, m, 1, c);
        b->prepare(48000.0, 4, m, 1, c);
        b->watch(probe.get());
        long other = 0, at = 0;
        const auto run = [&](double seconds, double volts, int part) {
            for (const long end = at + std::lround(seconds * 192000.0); at < end; ++at) {
                if (at % 4096 == 0) probe->look(0, part >= 0 ? part : static_cast<int>(at / 4096 % kNumAmpParts));
                const double x = volts * std::sin(2.0 * bf::kPi * 200.0 * static_cast<double>(at) / 192000.0);
                other += a->power(a->preamp(x)) != b->power(b->preamp(x));
            }
            probe->read(*r);
        };
        char s[128];
        const auto off = [&](const char* what, double value, double should, double limit) {
            std::snprintf(s, sizeof s, "%s: %s (%.4g, should be %.4g)", names[m], what, value, should);
            check(rel(value, should, 1e-6) < limit, s, rel(value, should, 1e-6), limit);
        };
        // at rest
        run(1.2, 0.0, kPartPower);
        check(r->restKnown && r->model == m, "the values at rest are known", r->restKnown, 1);
        for (int t = 0; t < r->preamp; ++t) {
            const TubeReading& q = r->tube[t];
            const bool own = t < 2 && r->supply[4].mean > 1.0f;
            const double supply = r->supply[own ? 4 : 3].mean;
            const std::string name = "tube " + std::to_string(t + 1);
            const double loose = m == 4 && t > 0 ? 0.14 : 0.02;   // (Steel: the resistors of its local feedback draw a little there, too)
            if (q.ra <= 0.0f) off((name + " (follower), cathode").c_str(), q.cathode.mean, 1e-3 * q.rk * q.current.mean, loose);
            else if (m != 7 || t > 1) off((name + ", plate").c_str(), q.plate.mean, supply - 1e-3 * q.ra * q.current.mean, 0.5 * loose + (m == 4 ? 0.03 : 0.0));   // (the first two of the Stack have a filter of their own)
        }
        if (r->hasStage) off("3rd stage, plate", r->stage.plate.mean, r->supply[3].mean - 1e-3 * r->stage.ra * r->stage.current.mean, 0.01);
        for (int k = 0; k < 2; ++k) {
            off("inverter, plate", r->inverter[k].plate.mean, r->supply[2].mean - 1e-3 * r->inverter[k].ra * r->inverter[k].current.mean, 0.005);
            off("power tube, heat at rest", r->power[k].heat, 1e-3 * r->power[k].plate.mean * r->power[k].current.mean, 0.01);
            if (r->hasDriver) off("driver, current", 1e-3 * r->driver[k].rk * r->driver[k].current.mean, r->driver[k].cathode.mean - r->followers, 0.02);
        }
        off("power tubes, grid at rest", 0.5 * (r->power[0].grid.mean + r->power[1].grid.mean), r->bias, r->hasDriver ? 0.1 : 0.002);   // (the cathode of a driver lies a few volts above its grid)
        // played softly: what the feedback resistors leave of the voltage at the winding of the speaker. The signal
        // current of the tail flows through them, too, and the capacitor of the presence control takes a little
        const CircuitVoicing v = makeCircuitVoicing(m);
        run(0.4, 2e-3, kPartFeedback);
        const double low = v.pi.presPot ? v.pi.rPres : v.pi.rSh;
        off("feedback at the inverter", r->feedback.swing() / r->speaker.swing(), v.fbGain * low / (low + v.pi.rFb), 0.25);
        // played hard: nothing comes from nowhere. The rest is what the transformer, the preamp and the resistors take
        run(0.6, 0.3, -1);
        const double all = 1e-3 * r->supply[0].mean * (r->load[0] + r->load[1] + r->load[2] + r->load[3]), side = 0.5 * r->tubes;
        const double used = r->watts + side * (r->power[0].heat + r->power[1].heat + r->power[0].screenHeat + r->power[1].screenHeat);
        std::snprintf(s, sizeof s, "%s: played hard, %.0f W from the supply, %.0f W arrive at the speaker, %.0f W are heat of the power tubes: the rest", names[m], all, static_cast<double>(r->watts), used - r->watts);
        check(used < all && used > 0.7 * all && r->watts > 5.0f, s, 1.0 - used / all, 0.3);
        std::snprintf(s, sizeof s, "%s: samples that sound different when one looks inside", names[m]);
        check(other == 0, s, static_cast<double>(other), 0.0);
    }
}

int main()
{
    testTables();
    testPairs();
    testDatasheet();
    testCurves();
    testCore();
    testLinear();
    testSubSteps();
    testStage();
    testGold();
    testPedals();
    testAliasing();
    testAmps();
    testSteel();
    testCarbon();
    testTexasStack();
    testCranked();
    testAccuracy();
    testRest();
    testSpeakerInAmp();
    testOriginals();
    testLoop();
    testLoopRest();
    testSinCycle();
    testReverbTremolo();
    testSpeaker();
    testInside();
    std::printf(g_fail ? "\n%d check(s) FAILED\n" : "\nall circuit checks passed\n", g_fail);
    return g_fail ? 1 : 0;
}
