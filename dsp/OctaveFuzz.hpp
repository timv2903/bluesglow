// Bluesglow – "Octave Fuzz": the fuzz of the late sixties with the octave above as a circuit (13.0)
//
// Three silicon transistors, a small transformer and two germanium diodes:
//   * the first three make a fuzz with an enormous gain. The first one feeds the second, the second drives the base of the
//     third, and the third one feeds back to the emitter of the first: FUZZ takes this feedback away
//   * the transformer turns the wave into two, one the other way round. Its small iron core has little inductance, so the
//     lows get lost there: the nasal tone
//   * the two diodes let through whatever is higher at the moment. Both halves of the wave point upwards then: twice as
//     many of them, the octave above. It comes out clearly when the wave is close to a sine: neck pickup, tone turned
//     down, single notes from about the twelfth fret on. Two notes at once give their sum and difference, as a ring modulator
//   * OCTAVE off: the second diode is disconnected, one half of the wave remains. Many copies have this switch
//
// Behind the third transistor the circuit is cut: the diodes take some microamperes from it.
// Values of the parts and comparison with ngspice: docs/pedals.md
#pragma once

#include "DrivePedals.hpp"
#include "Filters.hpp"
#include "GuitarInput.hpp"
#include "Pots.hpp"
#include "circuit/DKBlock.hpp"
#include "circuit/FastExp.hpp"
#include "circuit/SmallSteps.hpp"

#include <algorithm>
#include <cmath>

namespace bf {

// The three transistors with the equations of Ebers and Moll. Ports: emitter-base and collector-base of the first one
// (PNP, current into the base), the emitter current of the second one, base-emitter and base-collector of the third.
// Saturation currents and the gain the wrong way round from the models of the makers (2N5087, 2N4401), the current gain
// of the last two as measured in a pedal
struct OctaveTransistors {
    static constexpr double kVt = 0.02585;
    static constexpr double kIsP = 6.734e-15, kBfP = 254.0, kBrP = 2.68;
    static constexpr double kIsN = 26.03e-15, kBfN = 170.0, kBrN = 1.01;
    static constexpr double kShut = -1.0, kStraight = 0.78;   // V: nothing flows below; from here on a straight line
    static constexpr double kBaseVolts = 20.0;   // what a volt at the grid is for a tube, 50 mV are for a base

    static constexpr bool nz(int k, int b) noexcept
    {
        return k < 2 ? b < 2 : k == 2 ? b == 2 : b > 2;
    }
    void reset() noexcept {}
    void commit(const double*) noexcept {}
    double stepSize(const double* d) const noexcept
    {
        double m = 0.0;
        for (int k = 0; k < 5; ++k) m = maxOf(m, std::fabs(d[k]));
        return kBaseVolts * m;
    }
    static inline ckt::Vec2 limited(double a, double b) noexcept
    {
        return ckt::Vec2 { minOf(maxOf(a, kShut), kStraight), minOf(maxOf(b, kShut), kStraight) };
    }
    // both junctions of a transistor at once: exp(v / Vt) - 1 and its slope
    static inline void junctions(double a, double b, ckt::Vec2& e, ckt::Vec2& g) noexcept
    {
        const ckt::Vec2 c = limited(a, b), x = ckt::fastExp(c * ckt::all(1.0 / kVt));
        g = x * ckt::all(1.0 / kVt);
        e = (x - ckt::all(1.0)) + g * (ckt::Vec2 { a, b } - c);
    }
    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        ckt::Vec2 e, g;
        const auto transistor = [&](int p, double is, double bf, double br) {
            const double a = 1.0 + 1.0 / bf, b = 1.0 + 1.0 / br;
            i[p] = is * (a * e[0] - e[1]);
            i[p + 1] = is * (b * e[1] - e[0]);
            J[p * 5 + p] = is * a * g[0];
            J[p * 5 + p + 1] = -is * g[1];
            J[(p + 1) * 5 + p] = -is * g[0];
            J[(p + 1) * 5 + p + 1] = is * b * g[1];
        };
        junctions(v[0], v[1], e, g);
        transistor(0, kIsP, kBfP, kBrP);
        junctions(v[3], v[4], e, g);
        transistor(3, kIsN, kBfN, kBrN);
        junctions(v[2], 0.0, e, g);
        constexpr double s = kIsN * (1.0 + 1.0 / kBfN);
        i[2] = s * e[0];
        J[2 * 5 + 2] = s * g[0];
    }
};

class OctaveFuzz {
    // the circuit as SmallSteps.hpp wants it
    struct Circuit {
        ckt::Netlist net;
        ckt::DKBlock<13, 5, 2, 2> core;
        OctaveTransistors dev;

        using Saved = ckt::DKBlock<13, 5, 2, 2>::Saved;
        void save(Saved& o) const noexcept { core.save(o); }
        void restore(const Saved& o) noexcept { core.restore(o); }
        void setFine(bool on) noexcept { core.setFine(on, net); }
        int subSteps() const noexcept { return core.subSteps(); }
        double bend() const noexcept { return core.bend(); }
        double current() const noexcept { return 0.0; }
        const ckt::DKBlock<13, 5, 2, 2>& dk() const noexcept { return core; }
        inline double process(double x, double battery) noexcept
        {
            const double u[2] = { x, battery };
            double y[2];
            core.process(dev, u, y);
            return y[0];
        }
    };

public:
    void prepare(double fs) noexcept
    {
        fs_ = fs;
        fuzz_ = volume_ = -1.0;
        const PedalSource guitar;
        enum { S = 1, L, E, W, B, X, Bat, E1, Y, F, C1, Z, E2, E3, C3, T1, T2, N = T2 };
        c_.net.clear(N);
        c_.net.V(S, 0, 0);
        c_.net.V(Bat, 0, 1);
        eSrc_[0] = c_.net.R(S, L, guitar.r);     // the source, as in FuzzPedal.hpp
        eSrc_[1] = c_.net.L(L, E, guitar.l);
        eSrc_[2] = c_.net.C(S, E, guitar.cp);
        eSrc_[3] = c_.net.R(E, W, guitar.top);
        eSrc_[4] = c_.net.R(W, S, guitar.bottom);
        eSrc_[5] = c_.net.C(W, S, guitar.c);
        c_.net.R(W, 0, 1e6);
        c_.net.C(W, B, 100e-9);
        c_.net.C(B, 0, 150e-12);
        c_.net.R(B, 0, 680e3);
        c_.net.R(B, X, 820e3);
        c_.net.R(X, Bat, 180e3);
        c_.net.C(X, 0, 33e-6);
        c_.net.R(E1, Y, 1e3);
        c_.net.R(Y, C3, 47e3);
        c_.net.C(Y, F, 100e-6);
        eFuzz_ = c_.net.R(F, 0, 1e3);            // fuzz pot, 1k: takes the feedback away
        c_.net.R(C1, 0, 220e3);
        c_.net.R(C1, Z, 220.0);
        c_.net.C(Z, 0, 1e-9);
        c_.net.R(E2, 0, 22e3);
        c_.net.R(E3, 0, 470.0);
        c_.net.C(E3, 0, 220e-6);
        c_.net.R(Bat, C3, 1.2e3);
        c_.net.C(C3, T1, 33e-6);
        c_.net.R(T1, T2, 45.0);                  // the transformer, its 600 ohm winding
        c_.net.L(T2, 0, kIron);
        c_.net.C(C1, B, 5e-12);                  // of the first transistor
        c_.net.port(E1, B);
        c_.net.port(C1, B);
        c_.net.follower(C1, Bat, E2, 1.0 / (1.0 + OctaveTransistors::kBfN));
        c_.net.port(E2, E3);
        c_.net.port(E2, C3);
        c_.net.outVoltage(T2);
        c_.net.outVoltage(C3);
        c_.core.setTolerance(1e-4);
        c_.core.setPredictor(1);
        c_.core.setDamping(true);
        c_.core.setSubSteps(fs < 150e3 ? 1 : 2);
        step_.gate.setup(1.0 / fs, 1.0);
        rest_ = false;
        ok_ = true;
        stale_ = true;
        const double v[6] = { guitar.r, guitar.l, guitar.cp, guitar.top, guitar.bottom, guitar.c };
        std::copy(v, v + 6, src_);
        g_ = fs * kCable;
    }

    // to the operating point: a pedal that has been on for a while
    void reset() noexcept
    {
        const double u[2] = { 0.0, kSupply };
        rest_ = c_.core.compiled() && c_.core.initDC(c_.dev, u);
        step_.reset(c_);
        charge_ = 0.0;
    }

    void setSource(const PedalSource& s) noexcept
    {
        const double v[6] = { s.r, s.l, s.cp, s.top, s.bottom, s.c };
        for (int k = 0; k < 6; ++k) {
            if (std::fabs(v[k] - src_[k]) <= 1e-4 * v[k]) continue;
            c_.net.setValue(eSrc_[k], v[k]);
            src_[k] = v[k];
            stale_ = true;
        }
    }

    // fuzz, volume: 0..1 ; ramp in samples, 0 at the start
    void set(double fuzz, double volume, bool octave, int ramp) noexcept
    {
        const bool first = fuzz_ < 0.0;
        if (fuzz != fuzz_) {   // no direct current flows through this pot
            c_.net.setValue(eFuzz_, std::fmax(1.0, 1e3 * (1.0 - fuzz)));
            fuzz_ = fuzz;
            stale_ = true;
        }
        if (stale_) ok_ = c_.core.compile(c_.net, 1.0 / fs_) && ok_;
        stale_ = false;
        if (volume != volume_) {
            share_.setTarget(potShare(volume, kTaperA), first ? 0 : ramp);
            volume_ = volume;
        }
        const double both = octave ? 1.0 : 0.0;
        if (first || ramp == 0) both_.snap(both);
        else if (both_.target != both) both_.setTarget(both, static_cast<int>(kSwitch * fs_));
    }

    inline double process(double x) noexcept { return diodes(step_.process(c_, x, kSupply)); }

    bool ok() const noexcept { return ok_ && rest_; }
    double collectorVoltage() const noexcept { return c_.core.dcOutput(1); }   // at rest
    const auto& solver() const noexcept { return c_.core; }

    static constexpr double kSupply = 9.26;      // a 9.4 V supply behind its Schottky diode, as in the pedal measured

private:
    static constexpr double kIron = 0.195;       // H at 1 kHz
    static constexpr double kRatio = 0.5 * 1.725;   // to each half of the other winding
    static constexpr double kSwitch = 0.008;     // s for a switch that does not click
    static constexpr double kPot = 500e3, kCable = 300e-12;

    // The two diodes and the volume pot. Where both currents add up,
    //   Is (exp((v - vo) / Vn) - 1) + Is (exp((-v - vo) / Vn) - 1) = 2 Is (exp((|v|~ - vo) / Vn) - 1),  |v|~ = Vn ln cosh(v / Vn),
    // so they act as one diode. The cable at the wiper is charged through them and empties through the pot
    inline double diodes(double t) noexcept
    {
        constexpr double kVn = ped::kGeN * ped::kVt, kInv = 1.0 / kVn;
        const double v = kRatio * t, a = std::fabs(v) * kInv;
        const double both = both_.next();   // 1 with the octave; in between only while it is switched
        const double top = v + both * (kVn * (a - 0.6931471805599453 + std::log1p(std::exp(-2.0 * a))) - v);
        const double is = (1.0 + both) * ped::kGeIs;
        const double share = share_.next();
        const double upper = kPot * (1.0 - share) + ped::kGeRs, gw = 1.0 / (kPot * share + 1.0) + g_;
        const double r = upper + 1.0 / gw, e = charge_ / gw;   // what the diode sees: a resistor and a voltage
        // j + ln j = q for the current j in units of Vn / r
        const double k = r * is * kInv, q = (top - e) * kInv + k + std::log(k);
        const double w = e + (omega(q) - k) * kVn / (r * gw);
        charge_ = g_ * w;   // backward Euler: the trapezoidal rule overshoots at steep edges, and the diodes would keep that
        return w;
    }
    // x + ln x = q
    static inline double omega(double q) noexcept
    {
        double x = q > 1.0 ? q - std::log(q) : std::exp(q - (q > -2.0 ? 0.3 * (q + 2.0) : 0.0));
        for (int n = 0; n < 2; ++n) {   // Fritsch, Shafer and Crowley: fourth order
            const double r = q - x - std::log(x), s = 1.0 + x, m = 2.0 * s * (s + r * (2.0 / 3.0));
            x *= 1.0 + r / s * (m - r) / (m - 2.0 * r);
        }
        return x;
    }

    double fs_ = 48000.0, fuzz_ = -1.0, volume_ = -1.0;
    double src_[6] = {}, g_ = 1.0, charge_ = 0.0;
    bool stale_ = true, ok_ = false, rest_ = false;
    Circuit c_;
    ckt::Stepper<Circuit> step_;
    int eSrc_[6] = {}, eFuzz_ = 0;
    Ramp share_, both_;
};

} // namespace bf
