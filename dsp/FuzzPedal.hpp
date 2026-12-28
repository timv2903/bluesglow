// Bluesglow – "Round Fuzz": the two-transistor fuzz of the sixties as a circuit (8.0)
//
// Two germanium transistors, eleven parts, no op-amp and no diode. All of its behaviour comes
// from how these few parts depend on each other, so it is solved as one circuit, the
// transistors with the equations of Ebers and Moll (circuit/DKBlock.hpp):
//   * the second transistor sits directly on the collector of the first one, and feeds back to its base
//   * the input has almost no resistance: pickup, volume pot and cable of the guitar are a part of the
//     circuit. Turned down a little at the guitar, it cleans up
//   * loud notes charge the capacitors and shift the operating point. The note blooms when they recover
//   * BIAS is the resistor at the collector of the second transistor, set by ear on the real ones: the
//     further its operating point gets to one end, the earlier it cuts off a dying note
//
// Values of the parts: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "GuitarInput.hpp"
#include "circuit/DKBlock.hpp"
#include "circuit/FastExp.hpp"
#include "circuit/SmallSteps.hpp"

#include <algorithm>
#include <cmath>

namespace bf {

// two PNP germanium transistors, with all voltages turned round. Ports: base-emitter and
// base-collector of the first one, then of the second one (current into the base)
struct GermaniumPair {
    double is[2] = { 5e-6, 5e-6 };        // saturation current (A)
    double betaF[2] = { 80.0, 120.0 };    // current gain, the usual choice for the two places
    double betaR = 10.0;                  // current gain the wrong way round

    static constexpr double kVt = 0.02585;
    static constexpr double kLinear = 0.21;   // V: the exponential function goes on as a straight line from here
    static constexpr double kShut = -1.0;     // V: and below this one, where nothing flows (fastExp() has an end, too)

    static constexpr double kBaseVolts = 20.0;   // what a volt at the grid is for a tube, 50 mV are for a base

    static constexpr bool nz(int k, int b) noexcept { return k / 2 == b / 2; }
    static inline double limited(double v) noexcept { return minOf(maxOf(v, kShut), kLinear); }
    void reset() noexcept {}
    void commit(const double*) noexcept {}
    double stepSize(const double* d) const noexcept
    {
        double m = 0.0;
        for (int k = 0; k < 4; ++k) m = maxOf(m, std::fabs(d[k]));
        return kBaseVolts * m;
    }

    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        using ckt::all;
        using ckt::Vec2;
        for (int t = 0; t < 2; ++t) {
            const double be = v[2 * t], bc = v[2 * t + 1];
            const Vec2 c = { limited(be), limited(bc) };
            const Vec2 x = ckt::fastExp(c * all(1.0 / kVt)), g = x * all(1.0 / kVt);
            const Vec2 e = (x - all(1.0)) + g * (Vec2 { be, bc } - c);
            const double s = is[t], a = 1.0 + 1.0 / betaF[t], b = 1.0 + 1.0 / betaR;
            const int p = 2 * t, q = p + 1;
            i[p] = s * (a * e[0] - e[1]);
            i[q] = s * (b * e[1] - e[0]);
            J[p * 4 + p] = s * a * g[0]; J[p * 4 + q] = -s * g[1];
            J[q * 4 + p] = -s * g[0]; J[q * 4 + q] = s * b * g[1];
        }
    }
};

class Fuzz {
    // the circuit as SmallSteps.hpp wants it
    struct Circuit {
        ckt::Netlist net;
        ckt::DKBlock<10, 4, 2, 2> core;
        GermaniumPair dev;

        using Saved = ckt::DKBlock<10, 4, 2, 2>::Saved;
        void save(Saved& o) const noexcept { core.save(o); }
        void restore(const Saved& o) noexcept { core.restore(o); }
        void setFine(bool on) noexcept { core.setFine(on, net); }
        int subSteps() const noexcept { return core.subSteps(); }
        double bend() const noexcept { return core.bend(); }
        double current() const noexcept { return 0.0; }
        const ckt::DKBlock<10, 4, 2, 2>& dk() const noexcept { return core; }
        inline double process(double x, double battery) noexcept
        {
            const double u[2] = { x, battery };
            double y[2];
            core.process(dev, u, y);
            return y[0];
        }
    };

public:
    using Source = PedalSource;

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        bias_ = fuzz_ = volume_ = -1.0;
        const Source guitar;
        enum { S = 1, L, E, W, B, C1, E2, C2, X, Bat, Y, F, Out, N = Out };
        c_.net.clear(N);
        c_.net.V(S, 0, 0);
        c_.net.V(Bat, 0, 1);
        eSrc_[0] = c_.net.R(S, L, guitar.r);     // the source: a pickup, the volume pot and the cable. The signal is
        eSrc_[1] = c_.net.L(L, E, guitar.l);     // the voltage they give without the fuzz, so that everything that
        eSrc_[2] = c_.net.C(S, E, guitar.cp);    // goes to ground in the guitar goes to the source here
        eSrc_[3] = c_.net.R(E, W, guitar.top);
        eSrc_[4] = c_.net.R(W, S, guitar.bottom);
        eSrc_[5] = c_.net.C(W, S, guitar.c);
        c_.net.C(W, B, 2.2e-6);
        c_.net.R(Bat, C1, 33e3);
        c_.net.R(Bat, X, kTap);
        eBias_ = c_.net.R(X, C2, 12.5e3);
        c_.net.R(B, E2, 100e3);
        eFuzz_[0] = c_.net.R(E2, F, 500.0);      // fuzz pot, 1k: the capacitor takes the feedback away
        eFuzz_[1] = c_.net.R(F, 0, 500.0);
        c_.net.C(F, Y, 20e-6);
        c_.net.R(Y, 0, 1.0);
        c_.net.C(X, Out, 10e-9);
        c_.net.R(Out, 0, 500e3);
        c_.net.port(B, 0);
        c_.net.port(B, C1);
        c_.net.port(C1, E2);
        c_.net.port(C1, C2);
        c_.net.C(B, C1, 100e-12);                // of the transistors
        c_.net.C(C1, C2, 100e-12);
        c_.net.C(B, 0, 1e-9);
        c_.net.outVoltage(Out);
        c_.net.outVoltage(C2);
        c_.core.setTolerance(1e-4);
        c_.core.setPredictor(1);
        c_.core.setDamping(true);
        c_.core.setSubSteps(fs < 150e3 ? 1 : (fs < 300e3 ? 4 : 2));
        step_.gate.setup(1.0 / fs, 1.0);
        rest_ = false;
        ok_ = true;
        stale_ = true;
        const double v[6] = { guitar.r, guitar.l, guitar.cp, guitar.top, guitar.bottom, guitar.c };
        std::copy(v, v + 6, src_);
    }

    // to the operating point: a pedal that has been on for a while
    void reset() noexcept
    {
        cable_.reset();
        const double u[2] = { 0.0, kBattery };
        rest_ = c_.core.compiled() && c_.core.initDC(c_.dev, u);
        step_.reset(c_);
    }

    void setSource(const Source& s) noexcept
    {
        const double v[6] = { s.r, s.l, s.cp, s.top, s.bottom, s.c };
        for (int k = 0; k < 6; ++k) {
            if (std::fabs(v[k] - src_[k]) <= 1e-4 * v[k]) continue;
            c_.net.setValue(eSrc_[k], v[k]);
            src_[k] = v[k];
            stale_ = true;
        }
    }

    // fuzz, volume, bias: 0..1 ; ramp in samples
    void set(double fuzz, double volume, double bias, int ramp) noexcept
    {
        const bool first = bias_ < 0.0, shift = !first && ramp > 0 && (fuzz != fuzz_ || bias != bias_);
        if (fuzz != fuzz_) {
            c_.net.setValue(eFuzz_[0], std::fmax(1.0, 1e3 * (1.0 - fuzz)));
            c_.net.setValue(eFuzz_[1], std::fmax(1.0, 1e3 * fuzz));
            stale_ = true;
        }
        if (bias != bias_) {
            // collector at about half the battery at 0.5; at 0 it hangs near the end where the
            // transistor is open: gated, like a dying battery
            rBias_ = 12.5e3 * std::pow(2.24, 1.0 - 2.0 * bias);
            c_.net.setValue(eBias_, rBias_);
            stale_ = true;
        }
        if (stale_) {
            const auto compile = [this] { ok_ = c_.core.compile(c_.net, 1.0 / fs_) && ok_; };
            // both pots carry direct current: on the real pedal, turning them thumps and crackles. Here the
            // capacitors go to the new operating point together with the knob, the signal on them is kept
            const double u[2] = { 0.0, kBattery };
            if (shift) c_.core.rebias(c_.dev, u, compile);
            else compile();
            stale_ = false;
        }
        if (first || volume != volume_ || bias != bias_) {
            const double share = kVolume * audioTaper(volume, 3.0);
            // the tap of the collector resistor gives the less, the larger the rest of it is
            out_.setTarget(share * (rBias_ + kTap) / (12.5e3 + kTap), first ? 0 : ramp);
            // volume pot (500k) and the cable to the next pedal or the amp: darker in between
            const double a = clamp(share, 0.0, 1.0), rOut = 500e3 * a * (1.0 - a) + 1e3;
            OnePole p;
            p.setLowpass(fs_, 1.0 / (2.0 * kPi * rOut * kCable));
            cable_.glideTo(p, first ? 0 : ramp);
        }
        fuzz_ = fuzz; volume_ = volume; bias_ = bias;
    }

    inline double process(double x) noexcept
    {
        return cable_.process(step_.process(c_, x, kBattery)) * out_.next();
    }
    bool ok() const noexcept { return ok_ && rest_; }
    double collectorVoltage() const noexcept { return c_.core.dcOutput(1); }   // at rest
    const auto& solver() const noexcept { return c_.core; }

    static constexpr double kBattery = 9.0;
    static constexpr double kVolume = 7.0;       // the original ends at 1, VOLUME 4.4

private:
    static constexpr double kTap = 330.0;        // part of the collector resistor the output is taken from
    static constexpr double kCable = 300e-12;

    double fs_ = 48000.0, fuzz_ = -1.0, volume_ = -1.0, bias_ = -1.0, rBias_ = 12.5e3;
    double src_[6] = {};
    bool stale_ = true, ok_ = false, rest_ = false;
    Circuit c_;
    ckt::Stepper<Circuit> step_;
    int eSrc_[6] = {}, eFuzz_[2] = {}, eBias_ = 0;
    GlidingOnePole cable_;
    Ramp out_;
};

} // namespace bf
