// Bluesglow – "Pure Boost": a clean boost with two field-effect transistors as a circuit (13.0)
//
// Two equal amplifier stages with JFETs run on twice the voltage of the pedal supply, and a volume pot behind them. That
// is all, and it is why it sounds as it does:
//   * a JFET follows a square law: a little second harmonic that grows with the level, no edge anywhere
//   * the resistor at each source is not bridged. It takes gain, and with it most of the distortion
//   * the stages work at full gain whatever the knob says: BOOST only decides how much of it goes on. A hot signal
//     bends in the second stage even with the knob low
//   * FAT is the switch on the knob of the original. It bridges the source resistor of the first stage, and lays a
//     capacitor across the output: more gain, fewer highs
//
// Values of the parts and comparison with ngspice: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "circuit/DKBlock.hpp"
#include "circuit/FastExp.hpp"
#include "circuit/SmallSteps.hpp"

#include <cmath>

namespace bf {

// Two N-channel JFETs, model of Shichman and Hodges (as in SPICE). Ports: gate-source and drain-source of the first
// one, then of the second one. The values are those of a 2N5458 in the middle of its data sheet: 6 mA, 4 mS, -3 V
struct JfetPair {
    static constexpr double kBeta = 0.666e-3, kVto = -3.0, kLambda = 3.2e-3;
    static constexpr double kIs = 1e-14, kVt = 0.02585;   // the gate is a diode towards the channel
    static constexpr double kCgs = 3e-12, kCgd = 6e-12;   // in the netlist

    static constexpr bool nz(int k, int b) noexcept { return k / 2 == b / 2; }
    void reset() noexcept {}
    void commit(const double*) noexcept {}
    // a volt at the gate is about a volt at the grid of a tube; at the drain it means little
    double stepSize(const double* d) const noexcept
    {
        return maxOf(maxOf(std::fabs(d[0]), std::fabs(d[2])), 0.05 * maxOf(std::fabs(d[1]), std::fabs(d[3])));
    }

    // the channel, for v >= 0
    static inline void channel(double g, double v, double& i, double& ig, double& iv) noexcept
    {
        i = ig = iv = 0.0;
        const double u = g - kVto;
        if (u <= 0.0) return;
        const double early = kBeta * (1.0 + kLambda * v);
        if (v >= u) {   // pinched off: the voltage across it hardly matters
            i = early * u * u;
            ig = 2.0 * early * u;
            iv = kBeta * kLambda * u * u;
        } else {
            const double q = v * (2.0 * u - v);
            i = early * q;
            ig = 2.0 * early * v;
            iv = 2.0 * early * (u - v) + kBeta * kLambda * q;
        }
    }
    static inline void diode(double v, double& i, double& g) noexcept
    {
        constexpr double kLinear = 0.72;   // V: from here on a straight line
        const double c = minOf(maxOf(v, -1.0), kLinear), e = kIs * ckt::fastExp(c * (1.0 / kVt));
        g = e * (1.0 / kVt);
        i = e - kIs + g * (v - c);
    }
    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        for (int t = 0; t < 2; ++t) {
            const double gs = v[2 * t], ds = v[2 * t + 1], gd = gs - ds;
            const int p = 2 * t, q = p + 1;
            double id, g, d;
            if (ds >= 0.0) {
                channel(gs, ds, id, g, d);
            } else {   // it works both ways round
                channel(gd, -ds, id, g, d);
                id = -id;
                d += g;
                g = -g;
            }
            double is, gSource, ig, gDrain;
            diode(gs, is, gSource);
            diode(gd, ig, gDrain);
            i[p] = is + ig;
            i[q] = id - ig;
            J[p * 4 + p] = gSource + gDrain; J[p * 4 + q] = -gDrain;
            J[q * 4 + p] = g - gDrain; J[q * 4 + q] = d + gDrain;
        }
    }
};

class PureBoost {
    // the circuit as SmallSteps.hpp wants it
    struct Circuit {
        ckt::Netlist net;
        ckt::DKBlock<9, 4, 2, 2> core;
        JfetPair dev;

        using Saved = ckt::DKBlock<9, 4, 2, 2>::Saved;
        void save(Saved& o) const noexcept { core.save(o); }
        void restore(const Saved& o) noexcept { core.restore(o); }
        void setFine(bool on) noexcept { core.setFine(on, net); }
        int subSteps() const noexcept { return core.subSteps(); }
        double bend() const noexcept { return core.bend(); }
        double current() const noexcept { return 0.0; }
        const ckt::DKBlock<9, 4, 2, 2>& dk() const noexcept { return core; }
        inline double process(double x, double supply) noexcept
        {
            const double u[2] = { x, supply };
            double y[2];
            core.process(dev, u, y);
            return y[0];
        }
    };

public:
    void prepare(double fs) noexcept
    {
        fs_ = fs;
        volume_ = fat_ = -1.0;
        enum { In = 1, Bat, G1, D1, S1, K1, G2, D2, S2, Out, F, N = F };
        c_.net.clear(N);
        c_.net.V(In, 0, 0);
        c_.net.V(Bat, 0, 1);
        c_.net.C(In, G1, 220e-9);
        c_.net.R(G1, 0, 1e6);
        c_.net.R(Bat, D1, 4.7e3);
        c_.net.R(S1, 0, 680.0);
        eFat_[0] = c_.net.R(S1, K1, kOpen);
        c_.net.C(K1, 0, 10e-6);
        c_.net.C(D1, G2, 220e-9);
        c_.net.R(G2, 0, 1e6);
        c_.net.R(Bat, D2, 4.7e3);
        c_.net.R(S2, 0, 680.0);
        c_.net.C(D2, Out, 220e-9);
        c_.net.C(Out, 0, 1e-9);
        eFat_[1] = c_.net.R(Out, F, kOpen);
        c_.net.C(F, 0, 15e-9);
        c_.net.R(Out, 0, 250e3);         // the pot
        c_.net.port(G1, S1);
        c_.net.port(D1, S1);
        c_.net.port(G2, S2);
        c_.net.port(D2, S2);
        // of the transistors. Those of the first gate only load the guitar, as 1.5 m more of cable: left out
        c_.net.C(G2, S2, JfetPair::kCgs);
        c_.net.C(D2, G2, JfetPair::kCgd);
        c_.net.outVoltage(Out);
        c_.net.outVoltage(D1);
        c_.core.setTolerance(1e-4);
        c_.core.setPredictor(1);
        c_.core.setDamping(true);
        c_.core.setSubSteps(fs < 150e3 ? 1 : 2);
        step_.gate.setup(1.0 / fs, 1.0);
        rest_ = false;
        ok_ = true;
    }

    // to the operating point: a pedal that has been on for a while
    void reset() noexcept
    {
        cable_.reset();
        const double u[2] = { 0.0, kSupply };
        rest_ = c_.core.compiled() && c_.core.initDC(c_.dev, u);
        step_.reset(c_);
    }

    // volume: 0..1 ; fat: 0..1, on its way in between ; ramp in samples, 0 at the start
    void set(double volume, double fat, int ramp) noexcept
    {
        const bool first = volume_ < 0.0;
        if (fat != fat_) {
            // both capacitors are charged as they will be, so nothing thumps
            const double r = std::pow(kOpen, 1.0 - fat);
            for (int e : eFat_) c_.net.setValue(e, r);
            ok_ = c_.core.compile(c_.net, 1.0 / fs_) && ok_;
            fat_ = fat;
            full_ = dbToGain(kGainDb + fat * (kFatDb - kGainDb));
        }
        if (volume != volume_) {
            out_.setTarget(volume, first ? 0 : ramp);
            // the pot and the cable to the next pedal: darker in between
            const double rOut = 250e3 * volume * (1.0 - volume) + 1e3;
            OnePole p;
            p.setLowpass(fs_, 1.0 / (2.0 * kPi * rOut * kCable));
            cable_.glideTo(p, first ? 0 : ramp);
            volume_ = volume;
        }
    }

    inline double process(double x) noexcept { return cable_.process(step_.process(c_, x, kSupply)) * out_.next(); }

    double gain() const noexcept { return full_ * out_.value; }   // of a small signal in the mids
    // the knob that gives this gain (decibels), without FAT
    static double volumeFor(double db) noexcept { return clamp(dbToGain(db - kGainDb), 0.0, 1.0); }
    bool ok() const noexcept { return ok_ && rest_; }
    double drainVoltage() const noexcept { return c_.core.dcOutput(1); }   // at rest
    const auto& solver() const noexcept { return c_.core; }

    static constexpr double kSupply = 17.2;      // 9 V doubled, less two Schottky diodes and what the converter loses
    static constexpr double kGainDb = 24.5, kFatDb = 31.7;   // of the stages at 500 Hz (tests/circuit_test.cpp)

private:
    static constexpr double kOpen = 10e6;        // ohms of the open switch: keeps the capacitors charged
    static constexpr double kCable = 100e-12;    // a short one, and the wiring

    double fs_ = 48000.0, volume_ = -1.0, fat_ = -1.0, full_ = 1.0;
    bool ok_ = false, rest_ = false;
    Circuit c_;
    ckt::Stepper<Circuit> step_;
    int eFat_[2] = {};
    GlidingOnePole cable_;
    Ramp out_;
};

} // namespace bf
