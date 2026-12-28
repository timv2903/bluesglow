// Bluesglow – "Studio Comp": an optical compressor as a circuit (8.1)
//
// A light-emitting diode shines on a photocell, and the photocell takes the signal down. That is all of the
// compression, and its feel comes from the two parts that cannot follow quickly:
//   * the detector: two transistors, one for each half of the wave, pull a capacitor down on every peak; it
//     recovers through the light-emitting diode. The attack of the pick gets through before that
//   * the photocell: in the light, its charge carriers appear with the brightness; in the dark they vanish in
//     pairs, the fewer are left, the slower. So the first half of the compression is gone after some 20 ms,
//     while the rest takes tenths of a second
// The detector listens behind the amplifier: SUSTAIN sets how much the signal is amplified, and the photocell
// takes back what is too much. That is why the pedal needs no automatic level.
//
// Values of the parts and comparison with ngspice: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "MinMax.hpp"
#include "circuit/ClipBlock.hpp"
#include "circuit/FastExp.hpp"

#include <cmath>

namespace bf {

// ---------------------------------------------------------------------------
// light-emitting diode and photocell in one case (small light memory, 10 MOhm in the dark)
class LightCell {
public:
    void prepare(double fs) noexcept { step_ = kRate / fs; }
    void reset() noexcept { n_ = 0.0; }

    // current of the diode in mA -> conductance of the cell in siemens
    inline double process(double mA) noexcept
    {
        n_ += step_ * (mA * mA - n_ * n_);
        return conductance(n_);
    }
    double carriers() const noexcept { return n_; }

    // n: carriers, as the current of the diode that holds them. Data sheet: 42k at 1 mA, 16k at 2 mA
    static inline double conductance(double n) noexcept
    {
        if (n < 1e-4) return kDark;
        return kDark + 30e-6 * ckt::fastExp(1.62 * std::log(n)) / (1.0 + n * (1.0 / 4.5));
    }
    static constexpr double kDark = 1e-7;
    static constexpr double kLedIs = 3.3e-17, kLedVn = 1.8 * 0.02585, kLedR = 3.0;   // the diode: 1.5 V at 2 mA

private:
    static constexpr double kRate = 80.0;   // 1/(mA s): the resistance after switching off grows evenly with time
    double step_ = 0.0, n_ = 0.0;
};

// ---------------------------------------------------------------------------
class OptoCompressor {
public:
    void prepare(double fs) noexcept
    {
        // the diode behind its resistor: current against the voltage across both
        for (int k = 0; k < kLedSize; ++k) {
            const double u = k * (kSupply / (kLedSize - 1));
            double lo = 0.0, hi = u / kR24;
            for (int i = 0; i < 60; ++i) {
                const double m = 0.5 * (lo + hi);
                (LightCell::kLedVn * std::log(1.0 + m / LightCell::kLedIs) + m * (kR24 + LightCell::kLedR) < u ? lo : hi) = m;
            }
            led_[k] = lo;
        }
        setRate(fs);
    }
    // once prepared: another sample rate, quick enough for the audio thread
    void setRate(double fs) noexcept
    {
        const double T = 1.0 / fs;
        cell_.prepare(fs);
        in_.setHighpass(fs, 1.0 / (2.0 * kPi * 475e3 * 100e-9));
        r3_ = T / (2.0 * 330e-9); g1_ = 1.0 / (kSeries + r3_);
        r4_ = T / (2.0 * 100e-9); g2_ = 1.0 / (kLoad + 1e3 + r4_);
        r6_ = T / (2.0 * 1e-6); g9_ = 1.0 / (3.32e3 + r6_);
        g5_ = 2.0 * 100e-12 / T;
        side_[0].setHighpass(fs, 1.0 / (2.0 * kPi * 475e3 * 3.3e-9));
        side_[1].setHighpass(fs, 1.0 / (2.0 * kPi * 100e3 * 15e-9));
        out_.setHighpass(fs, 1.0 / (2.0 * kPi * 110e3 * 100e-9));
        charge_ = 10e-9 / T;
        pull_ = T / 2.2e-6;
        valid_ = false;
        reset();
    }

    void reset() noexcept
    {
        in_.reset(); out_.reset(); side_[0].reset(); side_[1].reset();
        cell_.reset(); rails_.reset();
        e3_ = e4_ = e6_ = j5_ = last_ = 0.0;
        q_[0] = q_[1] = 0.0;
        vk_ = kSupply - 1.2;   // the diode is dark
        g_ = LightCell::kDark;
    }

    // all 0..1
    void set(double sustain, double level, double blend, int ramp) noexcept
    {
        const int r = valid_ ? ramp : 0;
        gf_.setTarget(1.0 / (6.81e3 + 100e3 * sustain), r);
        level_.setTarget(kLevel * audioTaper(level, 2.0), r);
        blend_.setTarget(blend, r);
        valid_ = true;
    }

    // what the photocell takes away, <= 0
    double gainReductionDb() const noexcept
    {
        const double g = g1_ + g2_;
        return 20.0 * std::log10((g + LightCell::kDark) / (g + g_));
    }

    inline double process(double x) noexcept
    {
        // 100k and the photocell divide the signal
        const double v = in_.process(x);
        const double d = ((v - e3_) * g1_ + e4_ * g2_) / (g1_ + g_ + g2_);
        const double i3 = (v - e3_ - d) * g1_, i4 = (d - e4_) * g2_;
        e3_ += 2.0 * r3_ * i3;
        e4_ += 2.0 * r4_ * i4;
        const double p = i4 * kLoad;
        // op-amp, gain 3 to 33 above 48 Hz
        const double gf = gf_.next() + g5_;
        double i9 = (p - e6_) * g9_, f = (i9 + j5_) / gf;
        const double ideal = p + f, cut = rails_.mean(ideal) - 0.5 * (ideal + last_);
        const double o = minOf(maxOf(ideal + cut, -kMost), kMost);   // a step from one end to the other stays there
        last_ = ideal;
        if (cut != 0.0) {   // at the rails the op-amp no longer holds its inputs together
            const double m = (o * gf - j5_ + e6_ * g9_) / (gf + g9_);
            i9 = (m - e6_) * g9_;
            f = o - m;
        }
        e6_ += 2.0 * r6_ * i9;
        j5_ = 2.0 * g5_ * f - j5_;
        // detector: both halves of the wave
        const double pulses = peak(0, limited(side_[0].process(o))) + peak(1, limited(-side_[1].process(o)));
        const double i = ledCurrent(kSupply - vk_);
        vk_ = maxOf(vk_ + pull_ * (i - pulses), 0.05);
        g_ = cell_.process(1e3 * i);
        const double wet = out_.process(o) * level_.next();
        return x + blend_.next() * (wet - x);
    }

    double detector() const noexcept { return vk_; }
    double carriers() const noexcept { return cell_.carriers(); }

    static constexpr double kLevel = 100.0 / 110.0;   // 10k in front of the volume pot

private:
    static constexpr double kSupply = 8.6;       // 9 V behind the protection diode
    static constexpr double kSeries = 100e3, kLoad = 475e3, kR24 = 3.32e3;
    static constexpr double kMost = 4.5;         // op-amp: 3.3 V, and what the anti-aliasing adds in fast waves
    static constexpr int kLedSize = 1024;

    // the detector's op-amp reaches ground, but only 1.5 V below the supply
    static inline double limited(double v) noexcept { return minOf(maxOf(v, -4.25), 2.8); }

    inline double ledCurrent(double u) const noexcept
    {
        const double t = maxOf(u, 0.0) * ((kLedSize - 1) / kSupply);
        const int k = static_cast<int>(minOf(t, kLedSize - 1.001));
        return led_[k] + (t - k) * (led_[k + 1] - led_[k]);
    }

    // A base behind 10 nF, with 221k and a diode to ground: only the peaks open the transistor, whatever the level
    // of the signal is in between. Returns the current of the collector
    inline double peak(int k, double s) noexcept
    {
        const double a = charge_ + 1.0 / 221e3, rhs = charge_ * (s - q_[k]);
        double v = rhs / a, ic = 0.0;
        if (v > 0.4) {
            constexpr double Vt = 0.02585, isb = 2.6e-14 / kBeta;
            v = minOf(v, Vt * std::log(1.0 + rhs / isb));   // on the far side of the solution, from there Newton is safe
            for (int n = 0; n < 12; ++n) {
                const double e = isb * ckt::fastExp(v / Vt), dv = (a * v + e - rhs) / (a + e / Vt);
                v -= dv;
                if (std::fabs(dv) < 1e-6) break;
            }
            ic = kBeta * maxOf(rhs - a * v, 0.0);
        } else if (v < -0.25) {
            constexpr double Vn = 1.752 * 0.02585, is = 2.52e-9;
            v = maxOf(v, -Vn * std::log(1.0 - rhs / is));
            for (int n = 0; n < 12; ++n) {
                const double e = is * ckt::fastExp(-v / Vn), dv = (a * v - e - rhs) / (a + e / Vn);
                v -= dv;
                if (std::fabs(dv) < 1e-6) break;
            }
        }
        q_[k] = s - v;
        return ic;
    }
    static constexpr double kBeta = 200.0;

    double r3_ = 0, g1_ = 1, r4_ = 0, g2_ = 1, r6_ = 0, g9_ = 0, g5_ = 0, charge_ = 0, pull_ = 0;
    double e3_ = 0, e4_ = 0, e6_ = 0, j5_ = 0, last_ = 0, q_[2] = {}, vk_ = 0, g_ = 0;
    double led_[kLedSize] = {};
    bool valid_ = false;
    OnePole in_, side_[2], out_;
    ckt::OpAmpRails rails_ { 3.3 };
    LightCell cell_;
    Ramp gf_, level_, blend_;
};

} // namespace bf
