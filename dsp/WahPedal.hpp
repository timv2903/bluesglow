// Bluesglow – "Blues Wah": the inductor wah of the late sixties as a circuit (8.1)
//
//   in --10n--68k--+--1k5--+-- base Q1            Q1: collector 22k, emitter 390 ohms
//                  |       L 500 mH || 33k        collector --0.22u-- pedal pot 100k -- Q2 (follower)
//                 10n      |                      Q2's emitter --> the 10n on the left
//                  |       +-- 4.7u, bias
//            Q2's emitter
//
// Coil and 10n are a resonator. The more of its own amplified output Q1 gets back over that capacitor, the larger it
// seems: the pedal moves the peak from 1.8 kHz (toe) down to 430 Hz (heel). What makes it sound alive comes with that:
//   * the peak is up to 18 dB high, and bass below it gets lost
//   * Q1 works at 9 V. A loud note at the peak reaches both ends, and because Q1 drives the resonator, the peak itself
//     gives way: it blooms and barks instead of ringing
//   * the input has only 68k: straight behind the guitar the pickup loses treble (PedalSource)
// The transistor's equation is solved exactly in every sample (one unknown). In "Auto" an envelope moves the pedal
#pragma once

#include "Filters.hpp"
#include "GuitarInput.hpp"
#include "circuit/ClipBlock.hpp"

#include <cmath>

namespace bf {

class Wah {
public:
    void prepare(double fs) noexcept
    {
        rates(fs);
        // operating point: the collector feeds the bias, the coil the base. Always found with the same
        // settings, so that nothing of what was played before remains
        const PedalSource source = src_;
        const double target = posTarget_, gq = gq_;
        const bool automatic = auto_;
        src_ = PedalSource {};
        posTarget_ = 0.5; gq_ = 1.0 / 33e3; auto_ = false;
        prepareSource();
        rest_ = State {};
        double b = 0.7;
        for (int k = 0; k < 200; ++k) {
            const double most = kSupply / kCollector + b / kFeed, i = collector(b), c = (most - i) / (1.0 / kCollector + kAlways);
            b += 0.1 * ((c / kFeed - i / kBeta) / (1.0 / kFeed + 1.0 / kBias) - b);
            rest_.bias = b; rest_.c5 = c; rest_.coil = -i / kBeta; rest_.e1 = -b; rest_.e7 = -b;
        }
        reset();
        for (int k = 0; k < static_cast<int>(1.5 * fs); ++k) process(0.0);
        rest_ = st_;   // to the last millivolt
        restC_ = c_;
        src_ = source;
        posTarget_ = target; gq_ = gq; auto_ = automatic;
        prepareSource();
        reset();
    }
    // once prepared: another sample rate. The operating point stays the same, so this is quick enough for the audio thread
    void setRate(double fs) noexcept
    {
        rates(fs);
        prepareSource();
        reset();
    }

    void reset() noexcept
    {
        env_ = 0.0;
        pos_ = posTarget_;
        back_ = kFollow * share(pos_);
        step_ = 0.0;
        left_ = 0;
        inHp_.reset();
        outHp_.reset();
        st_ = rest_;
        b_ = st_.bias;
        i_ = collector(b_);
        area_ = area(i_);
        c_ = hold_ = restC_;
        meet_.reset();
    }

    void setSource(const PedalSource& s) noexcept
    {
        const double v[6] = { s.r, s.l, s.cp, s.top, s.bottom, s.c }, w[6] = { src_.r, src_.l, src_.cp, src_.top, src_.bottom, src_.c };
        bool same = true;
        for (int k = 0; k < 6; ++k) same = same && std::fabs(v[k] - w[k]) <= 1e-4 * v[k];
        if (same) return;
        src_ = s;
        prepareSource();
    }

    // pedal 0..1 (heel..toe), autoMode, sens 0..1, resonance 0..1
    void set(double pedal, bool autoMode, double sens, double reso) noexcept
    {
        posTarget_ = clamp(pedal, 0.0, 1.0);
        auto_ = autoMode;
        sens_ = sens;
        // the resistor across the coil: 33k in the middle, as in the original
        gq_ = std::pow(3.0, 1.0 - 2.0 * reso) / 33e3;
    }

    inline double process(double x) noexcept
    {
        double p = posTarget_;
        if (auto_) {
            const double a = std::fabs(inHp_.process(x));
            env_ += (a > env_ ? envAtt_ : envRel_) * (a - env_);
            // sensitivity: how far the envelope opens the wah; PEDAL is the resting position
            const double open = env_ * (2.0 + 60.0 * sens_ * sens_);
            p += (1.0 - p) * (open / (1.0 + open));
        }
        pos_ += posK_ * (p - pos_);
        if (left_-- <= 0) {
            left_ = kEvery - 1;
            step_ = (kFollow * share(pos_) - back_) * (1.0 / kEvery);
            if (gq_ != gqNow_) resonator();
        }
        back_ += step_;

        // the guitar behind its pickup, volume pot and cable, as the 10n and 68k of the input see it
        const double jack = x + z0_ * (st_.sc + kt_ * (st_.scp - st_.sl));
        const double from = (jack - st_.e1) * gin_;
        // base of Q1 = q + a (what Q2 gets from the pot) - rb (base current)
        const double q = kq_ * (from - g7_ * st_.e7) + rb_ * (gb_ * st_.bias - st_.coil), a = kq_ * g7_ * back_;
        const double most = kSupply / kCollector + st_.c5 * kPot + st_.bias / kFeed;   // current with the collector at 0 V
        // Q1: base voltage = Vt ln(i / Is) + Re i. Through collector, pot and Q2 the current moves its own base
        double i = solve(kRe + a * kRc + rb_ * (1.0 / kBeta), q + a * (most * kRc - st_.c5));
        double c = (most - i) * kRc, b = q + a * (c - st_.c5) - rb_ * (1.0 / kBeta) * i;
        if (c < b - kMeet) {   // collector and emitter have met: the collector goes where the base goes
            const double vbe = kVt * std::log((most - 0.25 * kGc) * (1.0 / kIs));
            b = (q - a * (kMeet + st_.c5) + rb_ * (vbe * (1.0 / kRe0) + most + kMeet * kGc)) / (1.0 - a + rb_ * (1.0 / kRe0 + kGc));
            c = b - kMeet;
            i = collector(b);
        }
        // what is heard: the collector's mean since the last sample (antiderivative), against aliasing
        const double s = area(i), db = b - b_;
        const double mean = std::fabs(db) > 1e-7 ? (s - area_) / db : 0.5 * (i + i_);
        const double heard = (most - mean) * kRc + meet_.add((most - i) * kRc - (b - kMeet));
        b_ = b; i_ = i; area_ = s; c_ = c;

        // currents, and what coil and capacitors remember
        const double e2 = back_ * (c - st_.c5);
        const double node = (from + g7_ * (e2 - st_.e7) + kG2 * b) * rs_;
        const double in = from - gin_ * node, i7 = (e2 - st_.e7 - node) * g7_, coil = (b - st_.bias) * gb_ + st_.coil;
        st_.coil += 2.0 * gl_ * (b - st_.bias);
        st_.e1 += 2.0 * r1_ * in;
        st_.e7 += 2.0 * r1_ * i7;
        st_.bias += T_ / 4.7e-6 * (coil + (c - st_.bias) / kFeed - st_.bias / kBias);
        st_.c5 += T_ / (0.22e-6 * 100e3) * (c - st_.c5);
        const double dj = jack - x - z0_ * in, de = (kTop_ * dj + st_.scp - st_.sl) * re_;
        st_.sl = kl_ * (gL_ * de + st_.sl) - st_.sl;
        st_.scp = 2.0 * gCp_ * de - st_.scp;
        st_.sc = 2.0 * gC_ * dj - st_.sc;

        // the mean is half a sample late and loses treble: some of it back. Q1 inverts, which nobody hears
        hold_ += 1.2 * (heard - hold_);
        return outHp_.process(restC_ - hold_);
    }

    double collectorVolts() const noexcept { return c_; }   // for tests

private:
    static constexpr int kEvery = 8;
    static constexpr double kSupply = 9.0, kCollector = 22e3, kFeed = 470e3, kBias = 82e3;
    static constexpr double kBeta = 350.0, kVt = 0.02585, kIs = 1e-14;
    static constexpr double kRe0 = 390.0, kRe = kRe0 * (1.0 + 1.0 / kBeta);
    static constexpr double kMeet = 0.58;                                        // base to collector, transistor wide open
    static constexpr double kG2 = 1.0 / 1.5e3;
    static constexpr double kFollow = 0.99, kFollowerOut = 140.0;
    static constexpr double kPot = 1.0 / 100e3 + 1.0 / 500e3;                    // pot and next pedal, behind capacitors
    static constexpr double kAlways = 1.0 / kFeed + 2.5e-6;                      // bias, Q1's own output resistance
    static constexpr double kGc = 1.0 / kCollector + kPot + kAlways, kRc = 1.0 / kGc;

    void rates(double fs) noexcept
    {
        envAtt_ = 1.0 - std::exp(-1.0 / (0.004 * fs));
        envRel_ = 1.0 - std::exp(-1.0 / (0.140 * fs));
        posK_ = 1.0 - std::exp(-1.0 / (0.012 * fs));   // the foot
        inHp_.setHighpass(fs, 50.0);
        outHp_.setHighpass(fs, 3.0);
        T_ = 1.0 / fs;
        r1_ = T_ / (2.0 * 10e-9);
        g7_ = 1.0 / (kFollowerOut + r1_);
        gl_ = T_ / (2.0 * 0.5);
    }

    // w + ln w = x
    static double omega(double x) noexcept
    {
        if (x < -30.0) return std::exp(x);
        double w;
        if (x > 1.0) w = x - std::log(x);
        else { const double e = std::exp(x); w = e / (1.0 + 0.632 * e); }
        for (int k = 0; k < 2; ++k) {   // Fritsch, Shafer, Crowley 1973
            const double z = x - w - std::log(w), g = 2.0 * (1.0 + w) * (1.0 + w + z * (2.0 / 3.0));
            w *= 1.0 + z / (1.0 + w) * (g - z) / (g - 2.0 * z);
        }
        return w;
    }
    // r i + Vt ln(i / Is) = y
    static double solve(double r, double y) noexcept
    {
        const double k = r * (1.0 / kVt);
        return omega(y * (1.0 / kVt) + std::log(k * kIs)) / k;
    }
    static double collector(double base) noexcept { return solve(kRe, base); }
    // integral of the current over the base voltage
    static double area(double i) noexcept { return i * (kVt + 0.5 * kRe * i); }

    // Part of the pot that Q2 gets, for a peak that moves evenly under the foot: the real pot has such a taper, too.
    // Peak ~ 1 / sqrt(1 + gain x share)
    static double share(double pos) noexcept
    {
        const double f = kHeel * std::pow(kToe / kHeel, std::pow(pos, 1.2));
        return ((kNone * kNone) / (f * f) - 1.0) * (1.0 / kGain);
    }
    static constexpr double kHeel = 430.0, kToe = 1850.0, kNone = 2251.0, kGain = 32.0;

    void prepareSource() noexcept
    {
        const double rl = 2.0 * src_.l / T_;
        gL_ = 1.0 / (src_.r + rl);
        kl_ = 2.0 * rl * gL_;
        gCp_ = 2.0 * src_.cp / T_;
        gC_ = 2.0 * src_.c / T_;
        kTop_ = 1.0 / src_.top;
        re_ = 1.0 / (kTop_ + gL_ + gCp_);
        kt_ = kTop_ * re_;
        z0_ = 1.0 / (1.0 / src_.bottom + gC_ + kt_ * (gL_ + gCp_));
        gin_ = 1.0 / (z0_ + 68e3 + r1_);
        resonator();
    }
    void resonator() noexcept
    {
        gqNow_ = gq_;
        gb_ = gl_ + gq_;
        rs_ = 1.0 / (gin_ + g7_ + kG2);
        rb_ = 1.0 / (gb_ + kG2 * rs_ * (gin_ + g7_));
        kq_ = kG2 * rs_ * rb_;
    }

    struct State {
        double bias = 0, coil = 0, e1 = 0, e7 = 0, c5 = 0;   // 4.7u, coil, the two 10n, 0.22u
        double sl = 0, scp = 0, sc = 0;                      // pickup, its capacitance, cable
    };

    double T_ = 1.0 / 48000.0;
    PedalSource src_;
    State st_, rest_;
    double restC_ = 5.0;
    double r1_ = 0, g7_ = 0, gl_ = 0, gq_ = 1.0 / 33e3, gqNow_ = 0;
    double gL_ = 0, kl_ = 0, gCp_ = 0, gC_ = 0, kTop_ = 1, re_ = 0, kt_ = 0, z0_ = 0, gin_ = 0;
    double gb_ = 0, rs_ = 0, rb_ = 0, kq_ = 0;
    double b_ = 0, i_ = 0, area_ = 0, c_ = 0, hold_ = 0;
    ckt::CutOff meet_;
    double back_ = 0, step_ = 0;
    int left_ = 0;
    double env_ = 0, pos_ = 0.5, posTarget_ = 0.5, sens_ = 0.5;
    double envAtt_ = 0, envRel_ = 0, posK_ = 0;
    bool auto_ = false;
    OnePole inHp_, outHp_;
};

} // namespace bf
