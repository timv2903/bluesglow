// Bluesglow – "Bucket Echo": the analogue echo of the early eighties as a circuit (13.0)
//
// A bucket brigade chip passes the signal as charge from one capacitor to the next, one step per clock pulse. The number
// of buckets is fixed, TIME sets the clock. What such a pedal sounds like follows from that, and from what the designers
// put round the chip to hide its noise. The way of the echo, part by part:
//   * an op-amp lifts the treble by 15 dB (pre-emphasis), the last op-amp takes it back
//   * a compressor halves all level differences (NE570: the mean of its own output sets its gain, 2 ms), an expander
//     behind the chip undoes that. Before the mean has caught up with a sharp attack, the compressor and the chip run into
//     their limits: the attacks of the repeats come back rounded, the more so the harder one plays
//   * three filters from transistors, ten kilo-ohm resistors and capacitors, eight poles altogether. They do not only cut
//     from 2.5 kHz on, but also lift the range round 1.6 kHz a little, and what compressor and expander do doubles that
//   * TIME bends the pitch while one turns it: the notes in the chain come out at the new clock rate
//   * REPEATS goes back into the compressor, so every repeat passes all of this again, but not the pre-emphasis.
//     From just below the middle on it feeds itself: the lifted mids no longer die away
//   * the dry signal never touches the chip
// The chip holds 2048 samples: at 300 ms the clock is down to 6.8 kHz, and what the filters leave above half of that
// folds back, the grain of the longest setting. The original ends there. Up to 600 ms the chain gets longer instead of the
// clock slower, like a second chip behind the first one. The hiss of the chips is left out: the amp would turn it up.
//
// Runs at the rate of the pedal section; the clock is not tied to it, so the fold-back is that of the chip at every
// quality setting. Values of the parts: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "circuit/ClipBlock.hpp"
#include "circuit/Netlist.hpp"

namespace bf {

class BucketEcho {
public:
    static constexpr int kBuckets = 4096;          // two chips
    static constexpr double kMinMs = 40.0, kMaxMs = 600.0, kOneChipMs = 300.0;

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        const double T = 1.0 / fs;
        ckt::Netlist n;
        {   // pre-emphasis: 47.5k, across it 6.8 nF and 10k, into an op-amp with 47.5k and 100 pF
            enum { In = 1, A, M, Out };
            n.clear(Out);
            n.port(0, 0);
            n.V(In, 0, 0);
            n.R(In, M, 47.5e3);
            n.C(In, A, 6.8e-9);
            n.R(A, M, 10e3);
            n.opAmp(0, M, Out);
            n.R(M, Out, 47.5e3);
            n.C(M, Out, 100e-12);
            n.outVoltage(Out);
            ok_ = lift_.compile(n, T);
        }
        {   // and back: the feedback of the last op-amp is the same network
            enum { In = 1, A, M, Out };
            n.clear(Out);
            n.port(0, 0);
            n.V(In, 0, 0);
            n.R(In, M, 47.5e3);
            n.opAmp(0, M, Out);
            n.R(M, Out, 47.5e3);
            n.C(M, A, 6.8e-9);
            n.R(A, Out, 10e3);
            n.C(M, Out, 100e-12);
            n.outVoltage(Out);
            ok_ = drop_.compile(n, T) && ok_;
        }
        // Three resistors and a transistor as a follower, the middle capacitor goes to its output. An ideal follower would
        // give the filters a peak of 12 dB at 2 kHz. This one has about 85 ohms at its output (0.38 mA), and that halves it
        const auto follower = [&](int base, int inner, int emitter) {
            n.opAmp(base, inner, inner);
            n.R(inner, emitter, 85.0);
            n.R(emitter, 0, 10e3);
        };
        {
            enum { In = 1, A, B, C, X, Out };
            n.clear(Out);
            n.port(0, 0);
            n.V(In, 0, 0);
            n.R(In, A, 10e3);
            n.C(A, 0, 6.8e-9);
            n.R(A, B, 10e3);
            n.C(B, Out, 100e-9);
            n.R(B, C, 10e3);
            n.C(C, 0, 330e-12);
            follower(C, X, Out);
            n.R(Out, 0, 100e3);                  // the input of the chip
            n.outVoltage(Out);
            ok_ = in_.compile(n, T) && ok_;
        }
        {
            enum { In = 1, A, B, C, X, E1, D, F, Y, Out };
            n.clear(Out);
            n.port(0, 0);
            n.V(In, 0, 0);
            n.R(In, A, 10e3 + kChipOut);
            n.C(A, 0, 2.2e-9);
            n.R(A, B, 10e3);
            n.C(B, E1, 33e-9);
            n.R(B, C, 10e3);
            n.C(C, 0, 1e-9);
            follower(C, X, E1);
            n.R(E1, D, 10e3);
            n.C(D, Out, 39e-9);
            n.R(D, F, 10e3);
            n.C(F, 0, 330e-12);
            follower(F, Y, Out);
            n.R(Out, 0, 6.67e3);                 // both inputs of the expander
            n.outVoltage(Out);
            ok_ = out_.compile(n, T) && ok_;
        }
        rectK_ = 1.0 - std::exp(-T / kRectTime);
        glideK_ = 1.0 - std::exp(-T / 0.050);
        setTime(130.0);
        inc_ = target_;
        len_ = lenTarget_;
        repeatShare_ = -1.0;
        valid_ = false;
        reset();
    }

    void reset() noexcept
    {
        lift_.reset(); drop_.reset(); in_.reset(); out_.reset(); back_.reset(); rails_.reset();
        for (float& b : bucket_) b = 0.0f;
        for (double& h : hist_) h = 0.0;
        pos_ = 0;
        phase_ = hold_ = wet_ = echo_ = compressed_ = expanded_ = 0.0;
        inc_ = target_;
        len_ = lenTarget_;
    }

    // timeMs, repeats and mix 0..1. `ramp` = samples to glide
    void set(double timeMs, double repeats, double mix, int ramp) noexcept
    {
        setTime(clamp(timeMs, kMinMs, kMaxMs));
        const int r = valid_ ? ramp : 0;
        repeats_.setTarget(repeatGain(repeats), r);
        mix_.setTarget(mixGain(mix), r);
        if (repeats != repeatShare_) {
            repeatShare_ = repeats;
            back_.setHighpass(fs_, 1.0 / (2.0 * kPi * 220e-9 * (22e3 + 50e3 * repeats * (1.0 - repeats))));
        }
        if (!valid_) { inc_ = target_; len_ = lenTarget_; }
        valid_ = true;
    }

    // both pots are 50k and linear, but what follows loads them: 22k into the compressor (20k is its own input), and 47.5k
    // into the last op-amp
    static double repeatGain(double x) noexcept { return x * 20.0 / (22.0 + 50.0 * x * (1.0 - x)); }
    static double mixGain(double x) noexcept { return x * 47.5 / (47.5 + 50.0 * x * (1.0 - x)); }

    inline double process(double x) noexcept
    {
        inc_ += glideK_ * (target_ - inc_);   // the clock capacitor recharges
        len_ += glideK_ * (lenTarget_ - len_);

        double y[1];
        lift_.process({ x }, y);
        // compressor: its gain is the inverse of the mean of what comes out. An op-amp with two inputs, here at last
        // with the sign turned back
        const double sum = y[0] - back_.process(repeats_.next() * wet_);
        const double c = rails_.mean(-sum * kUnity / maxOf(compressed_, kFloor));
        compressed_ += rectK_ * (std::fabs(c) - compressed_);
        in_.process({ c }, y);
        hist_[3] = hist_[2]; hist_[2] = hist_[1]; hist_[1] = hist_[0];
        hist_[0] = y[0];

        // clock pulses within this sample period. The chip output is a
        // staircase; its exact mean over the period goes on to the filter
        phase_ += inc_;
        double mean = 0.0, from = 0.0;
        while (phase_ >= 1.0) {
            phase_ -= 1.0;
            const double at = clamp(1.0 - phase_ / inc_, from, 1.0);   // moment of the pulse, 0..1
            mean += hold_ * (at - from);
            from = at;
            hold_ = pulse(between(at));
        }
        mean += hold_ * (1.0 - from);

        out_.process({ mean }, y);
        // expander: the mean of its input is its gain
        expanded_ += rectK_ * (std::fabs(y[0]) - expanded_);
        wet_ = -y[0] * maxOf(expanded_, kFloor) * (1.0 / kUnity);
        drop_.process({ mix_.next() * wet_ }, y);
        echo_ = y[0];
        return x + echo_;
    }

    double wet() const noexcept { return echo_; }   // for the tests
    bool ok() const noexcept { return ok_; }

private:
    static constexpr double kUnity = 0.7;     // V: a mean of that and compressor and expander amplify by 1 (NE570: 140 uA, 10k)
    static constexpr double kFloor = 0.002;   // V: the mean never gets below, some 50 dB under that
    static constexpr double kRectTime = 10e3 * 220e-9;
    static constexpr double kRails = 3.3;     // V: of the op-amp in the compressor
    static constexpr double kHeadroom = 1.1;  // V: the chip bends 0.8 % at 0.25 V and 2.5 % at 0.42 V (data sheet: at least 0.36)
    static constexpr double kChipOut = 5e3;   // ohms: of its outputs and the trimmer between them
    static constexpr double kFilterMs = 0.31; // delay of the filters, part of TIME

    void setTime(double ms) noexcept
    {
        const double s = 0.001 * (ms - kFilterMs), slowest = 0.5 * kBuckets / (0.001 * (kOneChipMs - kFilterMs));
        lenTarget_ = minOf(maxOf(std::floor(slowest * s + 0.5), 0.5 * kBuckets), static_cast<double>(kBuckets));
        target_ = lenTarget_ / (s * fs_);
    }

    // one clock pulse: v goes into the first bucket, the last one comes out
    inline double pulse(double v) noexcept
    {
        const double y = bucket_[(pos_ - static_cast<int>(len_ + 0.5)) & (kBuckets - 1)];
        bucket_[pos_] = static_cast<float>(kHeadroom * fastTanh((v + 0.02 * v * v) * (1.0 / kHeadroom)));
        pos_ = (pos_ + 1) & (kBuckets - 1);
        return y;
    }

    // filtered input at the fraction t between the last but two and the last but one sample
    inline double between(double t) const noexcept
    {
        const double y0 = hist_[3], y1 = hist_[2], y2 = hist_[1], y3 = hist_[0];
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    double fs_ = 192000.0;
    bool ok_ = false, valid_ = false;
    ckt::LinearBlock<2, 1, 1> lift_, drop_;
    ckt::LinearBlock<3, 1, 1> in_;
    ckt::LinearBlock<5, 1, 1> out_;
    ckt::OpAmpRails rails_ { kRails };
    OnePole back_;
    float bucket_[kBuckets] = {};
    int pos_ = 0;
    double hist_[4] = {};
    double phase_ = 0.0, inc_ = 0.1, target_ = 0.1, len_ = 2048.0, lenTarget_ = 2048.0, glideK_ = 0.001;   // clock pulses per sample
    double hold_ = 0.0, wet_ = 0.0, echo_ = 0.0, compressed_ = 0.0, expanded_ = 0.0, rectK_ = 0.01, repeatShare_ = -1.0;
    Ramp repeats_, mix_;
};

} // namespace bf
