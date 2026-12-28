// Bluesglow – two boosters as circuits (12.0): "London Treble" and "Radio Boost"
//
// London Treble, after the treble booster of the middle sixties: one germanium transistor and nine parts.
//   * its input capacitor is tiny and works into the low resistance of the base, so only the treble is
//     amplified fully (some 30 dB), the lows hardly at all. RANGE makes the capacitor larger, as later versions do
//   * the pickup, the volume pot and the cable are a part of the circuit, as with the fuzz: turned down a
//     little at the guitar, it cleans up
//   * the transistor does not rest in the middle: one half of the wave has twice the room of the other. So
//     it bends softly on one side first, and that is most of its tone
//
// Radio Boost, after the audio part of the first good wireless system (1976): a guitarist liked what it did to
// his sound so much that he used it in the studio, without any need for a wireless. An op-amp, whose gain a
// photocell takes back when it gets loud, and a small power amplifier chip that clips at the ends of its supply.
// The radio link itself (compress, send, receive, expand) is not simulated: it was made not to be heard
//
// Values of the parts and comparison with ngspice: docs/pedals.md
#pragma once

#include "DrivePedals.hpp"
#include "Filters.hpp"
#include "GuitarInput.hpp"
#include "MinMax.hpp"
#include "OptoCompressor.hpp"
#include "circuit/ClipBlock.hpp"
#include "circuit/DKBlock.hpp"
#include "circuit/FastExp.hpp"
#include "circuit/SmallSteps.hpp"

#include <algorithm>
#include <cmath>

namespace bf {

// A PNP germanium transistor with the equations of Gummel and Poon, all voltages turned round. The values are those
// that Holmes, Holters and van Walstijn measured on an OC44 (DAFx 2017). Ports: base-emitter and base-collector
struct GermaniumTransistor {
    static constexpr double kVt = 0.02585;
    static constexpr double kIs = 1.423e-6, kBetaF = 307.0, kBetaR = 20.27, kNf = 1.022, kNr = 1.025;
    static constexpr double kVaf = 8.167, kVar = 14.84, kIkf = 43.82e-3, kIkr = 611.7e-3;   // Early voltages, knee currents
    static constexpr double kIse = 30.54e-9, kNe = 1.316, kIsc = 213.5e-9, kNc = 1.258;     // leakage
    static constexpr double kRb = 32.83, kRe = 0.969, kCbe = 410e-12, kCbc = 10e-12;        // in the netlist

    static constexpr double kLinear = 0.27;      // V: from here on the exponential functions go on as straight lines
    static constexpr double kShut = -1.0;        // V: nothing flows below
    static constexpr double kBaseVolts = 20.0;   // what a volt at the grid is for a tube, 50 mV are for a base

    static constexpr bool nz(int, int) noexcept { return true; }
    void reset() noexcept {}
    void commit(const double*) noexcept {}
    double stepSize(const double* d) const noexcept { return kBaseVolts * maxOf(std::fabs(d[0]), std::fabs(d[1])); }

    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        using ckt::all;
        using ckt::Vec2;
        const Vec2 u = { v[0], v[1] }, c = { minOf(maxOf(v[0], kShut), kLinear), minOf(maxOf(v[1], kShut), kLinear) };
        const Vec2 kMain = { 1.0 / (kNf * kVt), 1.0 / (kNr * kVt) }, kLeak = { 1.0 / (kNe * kVt), 1.0 / (kNc * kVt) };
        const Vec2 x = ckt::fastExp(c * kMain), g = x * kMain, l = ckt::fastExp(c * kLeak), h = l * kLeak;
        const Vec2 main = all(kIs) * ((x - all(1.0)) + g * (u - c)), dMain = all(kIs) * g;
        const Vec2 leak = Vec2 { kIse, kIsc } * ((l - all(1.0)) + h * (u - c)), dLeak = Vec2 { kIse, kIsc } * h;
        // charge in the base: the collector voltage changes its width, a large current floods it
        const double be = minOf(v[0], kLinear), bc = minOf(v[1], kLinear);
        const double q1 = 1.0 / (1.0 - bc * (1.0 / kVaf) - be * (1.0 / kVar));
        const double root = std::sqrt(maxOf(1.0 + 4.0 * (main[0] * (1.0 / kIkf) + main[1] * (1.0 / kIkr)), 0.01));
        const double qb = 0.5 * q1 * (1.0 + root), inv = 1.0 / qb, through = (main[0] - main[1]) * inv;
        const double dBe = (v[0] < kLinear ? q1 * qb * (1.0 / kVar) : 0.0) + q1 * dMain[0] * (1.0 / kIkf) / root;
        const double dBc = (v[1] < kLinear ? q1 * qb * (1.0 / kVaf) : 0.0) + q1 * dMain[1] * (1.0 / kIkr) / root;
        const double tBe = (dMain[0] - through * dBe) * inv, tBc = (-dMain[1] - through * dBc) * inv;
        i[0] = through + main[0] * (1.0 / kBetaF) + leak[0];
        i[1] = main[1] * (1.0 / kBetaR) + leak[1] - through;
        J[0] = tBe + dMain[0] * (1.0 / kBetaF) + dLeak[0];
        J[1] = tBc;
        J[2] = -tBe;
        J[3] = dMain[1] * (1.0 / kBetaR) + dLeak[1] - tBc;
    }
};

class TrebleBooster {
    // the circuit as SmallSteps.hpp wants it
    struct Circuit {
        ckt::Netlist net;
        ckt::DKBlock<9, 2, 2, 2> core;
        GermaniumTransistor dev;

        using Saved = ckt::DKBlock<9, 2, 2, 2>::Saved;
        void save(Saved& o) const noexcept { core.save(o); }
        void restore(const Saved& o) noexcept { core.restore(o); }
        void setFine(bool on) noexcept { core.setFine(on, net); }
        int subSteps() const noexcept { return core.subSteps(); }
        double bend() const noexcept { return core.bend(); }
        double current() const noexcept { return 0.0; }
        const ckt::DKBlock<9, 2, 2, 2>& dk() const noexcept { return core; }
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
        T_ = 1.0 / fs;
        boost_ = -1.0;
        range_ = 0;
        const PedalSource guitar;
        enum { S = 1, L, E, W, B, Bi, C, X, Bat, M, Ei, Out, N = Out };
        c_.net.clear(N);
        c_.net.V(S, 0, 0);
        c_.net.V(Bat, 0, 1);
        eIn_ = c_.net.C(W, B, kInput[0]);        // the first state, see keepInput()
        eSrc_[0] = c_.net.R(S, L, guitar.r);     // the source, as in FuzzPedal.hpp
        eSrc_[1] = c_.net.L(L, E, guitar.l);
        eSrc_[2] = c_.net.C(S, E, guitar.cp);
        eSrc_[3] = c_.net.R(E, W, guitar.top);
        eSrc_[4] = c_.net.R(W, S, guitar.bottom);
        eSrc_[5] = c_.net.C(W, S, guitar.c);
        c_.net.R(Bat, B, 470e3);
        c_.net.R(B, 0, 68e3);
        c_.net.R(M, 0, 3.9e3);
        c_.net.C(M, 0, 47e-6);
        eBoost_[0] = c_.net.R(Bat, X, 5e3);      // boost pot, 10k: the load of the collector
        eBoost_[1] = c_.net.R(X, C, 5e3);
        c_.net.C(X, Out, 10e-9);
        c_.net.R(Out, 0, 1e6);
        c_.net.R(B, Bi, GermaniumTransistor::kRb);
        c_.net.R(Ei, M, GermaniumTransistor::kRe);
        c_.net.C(Bi, Ei, GermaniumTransistor::kCbe);
        c_.net.C(Bi, C, GermaniumTransistor::kCbc);
        c_.net.port(Bi, Ei);
        c_.net.port(Bi, C);
        c_.net.outVoltage(Out);
        c_.net.outVoltage(C);
        c_.core.setTolerance(1e-4);
        c_.core.setPredictor(1);
        c_.core.setDamping(true);
        c_.core.setSubSteps(fs < 150e3 ? 1 : (fs < 300e3 ? 4 : 2));
        step_.gate.setup(T_, 1.0);
        rest_ = false;
        ok_ = true;
        stale_ = true;
        const double v[6] = { guitar.r, guitar.l, guitar.cp, guitar.top, guitar.bottom, guitar.c };
        std::copy(v, v + 6, src_);
    }

    // to the operating point: a pedal that has been on for a while
    void reset() noexcept
    {
        const double u[2] = { 0.0, kBattery };
        rest_ = c_.core.compiled() && c_.core.initDC(c_.dev, u);
        step_.reset(c_);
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

    // boost: 0..1, range: 0..2 ; ramp in samples, 0 at the start
    void set(double boost, int range, int ramp) noexcept
    {
        const bool shift = boost_ >= 0.0 && ramp > 0 && boost != boost_;
        if (range != range_) {
            c_.net.setValue(eIn_, kInput[range]);
            range_ = range;
            stale_ = true;
        }
        if (boost != boost_) {
            const double r = 10e3 * audioTaper(boost, kTaper);
            c_.net.setValue(eBoost_[0], std::fmax(1.0, r));
            c_.net.setValue(eBoost_[1], std::fmax(1.0, 10e3 - r));
            boost_ = boost;
            stale_ = true;
        }
        if (!stale_) return;
        const auto compile = [this] {
            // a larger input capacitor gets the voltage of the old one: no thump
            const double v = c_.core.compiled() ? c_.core.capVoltage(0) : 0.0;
            ok_ = c_.core.compile(c_.net, T_) && ok_;
            c_.core.chargeCap(0, v - c_.core.capVoltage(0));
        };
        // direct current flows through the pot. The real one crackles, here the output capacitor goes along
        const double u[2] = { 0.0, kBattery };
        if (shift) c_.core.rebias(c_.dev, u, compile);
        else compile();
        stale_ = false;
    }

    // PNP: the signal goes in and comes out the other way round
    inline double process(double x) noexcept { return -step_.process(c_, -x, kBattery); }
    bool ok() const noexcept { return ok_ && rest_; }
    double collectorVoltage() const noexcept { return -c_.core.dcOutput(1); }   // at rest
    const auto& solver() const noexcept { return c_.core; }

    static constexpr double kBattery = 9.0;
    static constexpr double kTaper = 3.5;     // "A": 15 % in the middle
    static constexpr double kInput[3] = { 4.7e-9, 11.5e-9, 26.7e-9 };   // 4.7 nF, with 6.8 nF or 22 nF next to it

private:
    double T_ = 1.0, boost_ = -1.0, src_[6] = {};
    int range_ = 0;
    bool stale_ = true, ok_ = false, rest_ = false;
    Circuit c_;
    ckt::Stepper<Circuit> step_;
    int eSrc_[6] = {}, eIn_ = 0, eBoost_[2] = {};
};

// ---------------------------------------------------------------------------
class RadioBooster {
public:
    void prepare(double fs) noexcept
    {
        T_ = 1.0 / fs;
        input_ = -1.0;
        // light-emitting diode, two Schottky diodes and 1k: current against the voltage across all of them
        for (int k = 0; k < kLedSize; ++k) {
            const double u = k * (kLedMost / (kLedSize - 1));
            double lo = 0.0, hi = u / 1e3;
            for (int i = 0; i < 60; ++i) {
                const double m = 0.5 * (lo + hi);
                const double schottky = 0.02585 * std::log(1.0 + m / 8.8e-8) + 10.0 * m;   // BAT42: 0.28 V at 2 mA, 0.4 V at 10 mA
                (LightCell::kLedVn * std::log(1.0 + m / LightCell::kLedIs) + 2.0 * schottky + m * (1e3 + LightCell::kLedR) < u ? lo : hi) = m;
            }
            led_[k] = lo;
        }
        cell_.prepare(fs);
        r3_ = T_ / (2.0 * 10e-6);
        g3_ = 1.0 / (kR3 + r3_);
        g4_ = 2.0 * 120e-12 / T_;
        const PedalSource guitar;
        {
            enum { S = 1, L, E, W, T, A, P, N = P };
            in_.clear(N);
            in_.port(0, 0);
            in_.V(S, 0, 0);
            eSrc_[0] = in_.R(S, L, guitar.r);    // the source, as in FuzzPedal.hpp
            eSrc_[1] = in_.L(L, E, guitar.l);
            eSrc_[2] = in_.C(S, E, guitar.cp);
            eSrc_[3] = in_.R(E, W, guitar.top);
            eSrc_[4] = in_.R(W, S, guitar.bottom);
            eSrc_[5] = in_.C(W, S, guitar.c);
            in_.R(W, T, 2e3);
            eInput_[0] = in_.R(T, A, 50e3);      // input pot, 100k
            eInput_[1] = in_.R(A, 0, 50e3);
            in_.C(A, P, 1e-6);
            in_.R(P, 0, 1e6);
            in_.outVoltage(P);
        }
        {
            ckt::Netlist net;
            enum { O = 1, A, B, C, D, N = D };
            net.clear(N);
            net.port(0, 0);
            net.V(O, 0, 0);
            net.C(O, A, 1e-6);
            net.R(A, B, 2e3);
            net.C(B, 0, 1e-9);
            net.R(B, C, 8.2e3);
            net.R(C, 0, 2e3);
            net.C(C, D, 100e-9);
            net.R(D, 0, 50e3);                   // input of the power amplifier
            net.outVoltage(D);
            ok_ = between_.compile(net, T_);
        }
        out_.setHighpass(fs, 1.0 / (2.0 * kPi * 1010.0 * 10e-6));
        stale_ = true;
        valid_ = false;
        const double v[6] = { guitar.r, guitar.l, guitar.cp, guitar.top, guitar.bottom, guitar.c };
        std::copy(v, v + 6, src_);
        reset();
    }

    void reset() noexcept
    {
        first_.reset(); between_.reset(); out_.reset(); cell_.reset(); rails_.reset(); ends_.reset();
        e3_ = j4_ = last_ = lastAmp_ = 0.0;
        g_ = LightCell::kDark;
    }

    void setSource(const PedalSource& s) noexcept
    {
        const double v[6] = { s.r, s.l, s.cp, s.top, s.bottom, s.c };
        for (int k = 0; k < 6; ++k) {
            if (std::fabs(v[k] - src_[k]) <= 1e-4 * v[k]) continue;
            in_.setValue(eSrc_[k], v[k]);
            src_[k] = v[k];
            stale_ = true;
        }
    }

    // input, limit, output: 0..1 ; ramp in samples
    void set(double input, double limit, double output, int ramp) noexcept
    {
        const int r = valid_ ? ramp : 0;
        if (input != input_) {
            in_.setValue(eInput_[0], ckt::potR(100e3 * (1.0 - input)));
            in_.setValue(eInput_[1], ckt::potR(100e3 * input));
            input_ = input;
            stale_ = true;
        }
        if (stale_) ok_ = first_.compile(in_, T_) && ok_;
        stale_ = false;
        limit_.setTarget(10.0 * audioTaper(limit, TrebleBooster::kTaper), r);   // 100k in the feedback, 10k in front
        output_.setTarget(output * (1000.0 / 1010.0), r);
        valid_ = true;
    }

    // what the limiter takes back, <= 0
    double gainReductionDb() const noexcept
    {
        return 20.0 * std::log10((1.0 + 1.0 / (kR3 * (kG4 + g_))) / (1.0 + 1.0 / (kR3 * (kG4 + LightCell::kDark))));
    }

    inline double process(double x) noexcept
    {
        const double u[1] = { x };
        double p[1];
        first_.process(u, p);
        // op-amp, gain up to 8.5. The photocell lies across the resistor that sets it
        const double gf = kG4 + g_ + g4_;
        double i3 = (p[0] - e3_) * g3_, f = (i3 + j4_) / gf;
        const double ideal = p[0] + f, cut = rails_.mean(ideal) - 0.5 * (ideal + last_);
        const double o = minOf(maxOf(ideal + cut, -kMost), kMost);
        last_ = ideal;
        if (cut != 0.0) {   // at the rails the op-amp no longer holds its inputs together
            const double m = (o * gf - j4_ + e3_ * g3_) / (gf + g3_);
            i3 = (m - e3_) * g3_;
            f = o - m;
        }
        e3_ += 2.0 * r3_ * i3;
        j4_ = 2.0 * g4_ * f - j4_;
        // a second op-amp turns the signal round and amplifies it: between the two, the diode sees both halves of the wave
        const double b = minOf(maxOf(-limit_.next() * o, -ped::kSwing9V), ped::kSwing9V);
        g_ = cell_.process(1e3 * ledCurrent(std::fabs(o - b)));
        const double w[1] = { o };
        double d[1];
        between_.process(w, d);
        // power amplifier, gain 20
        const double a = 20.0 * d[0], y = a + ends_.mean(a) - 0.5 * (a + lastAmp_);
        lastAmp_ = a;
        return out_.process(y) * output_.next();
    }
    bool ok() const noexcept { return ok_; }

    static constexpr double kSwing = 3.75;       // power amplifier with 8.6 V, from its data sheet

private:
    static constexpr double kR3 = 2e3, kG4 = 1.0 / 15e3;
    static constexpr double kMost = 4.5;         // op-amp: 3.3 V, and what the anti-aliasing adds in fast waves
    static constexpr double kLedMost = 8.0;
    static constexpr int kLedSize = 1024;

    inline double ledCurrent(double u) const noexcept
    {
        const double t = u * ((kLedSize - 1) / kLedMost);
        const int k = static_cast<int>(minOf(t, kLedSize - 1.001));
        return led_[k] + (t - k) * (led_[k + 1] - led_[k]);
    }

    double T_ = 1.0, input_ = -1.0, src_[6] = {};
    bool stale_ = true, ok_ = false, valid_ = false;
    ckt::Netlist in_;
    int eSrc_[6] = {}, eInput_[2] = {};
    ckt::LinearBlock<4, 1, 1> first_;
    ckt::LinearBlock<3, 1, 1> between_;
    double r3_ = 0, g3_ = 0, g4_ = 0, e3_ = 0, j4_ = 0, last_ = 0, lastAmp_ = 0, g_ = 0;
    double led_[kLedSize] = {};
    ckt::OpAmpRails rails_ { ped::kSwing9V }, ends_ { kSwing };
    LightCell cell_;
    OnePole out_;
    Ramp limit_, output_;
};

} // namespace bf
