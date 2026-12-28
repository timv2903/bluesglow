// Bluesglow – post effects: analog-style stereo delay and 5-band EQ
#pragma once

#include "Filters.hpp"

namespace bf {

// ---------------------------------------------------------------------------
// Warm tape/BBD style delay: band limited, softly saturating repeats,
// wow & flutter modulation, smooth (pitch gliding) time changes, ping-pong.
class StereoDelay {
public:
    static constexpr double kMaxMs = 2600.0;   // the longest that fits without a larger buffer at 44.1 and 48 kHz

    void prepare(double fs)
    {
        fs_ = fs;
        const size_t maxLen = static_cast<size_t>(0.001 * (kMaxMs + 100.0) * fs);
        lineL_.allocate(maxLen);
        lineR_.allocate(maxLen);
        timeK_ = 1.0 - std::exp(-1.0 / (0.12 * fs));
        mixK_ = 24.0 / fs;   // 42 ms at every sample rate
        hpL_.setHighpass(fs, 120.0); hpR_.setHighpass(fs, 120.0);
        tone_ = -1.0;
        set(400.0, 0.3, 0.5, 0.2, 0.5, false);
        dly_ = target_;
        reset();
    }

    void reset() noexcept
    {
        lineL_.clear(); lineR_.clear();
        hpL_.reset(); hpR_.reset(); lpL_.reset(); lpR_.reset();
        snap();
        wow_ = flut_ = 0.0;   // modulation from the start: the same output after every reset
        quiet_ = static_cast<int>(lineL_.capacity()) + 1;
    }

    // nothing above -120 dBFS in the lines any more: with a silent input
    // process() could only return silence
    bool empty() const noexcept { return quiet_ > static_cast<int>(lineL_.capacity()); }

    // time, mix and routing at their targets at once (after a reset, once set() has run)
    void snap() noexcept { dly_ = target_; mix_ = mixTarget_; cross_.snap(cross_.target); }

    // timeMs, feedback 0..1, mix 0..1, mod 0..1, tone 0..1, pingpong
    void set(double timeMs, double feedback, double mix, double mod, double tone, bool pingPong) noexcept
    {
        target_ = clamp(timeMs, 20.0, kMaxMs) * 0.001 * fs_;
        fb_ = 0.95 * feedback;
        mixTarget_ = mix;
        mod_ = mod;
        // the routing changes over in 20 ms: a step in what goes into the lines
        // would come back as a click with every repeat
        const double c = pingPong ? 1.0 : 0.0;
        if (cross_.target != c) cross_.setTarget(c, static_cast<int>(0.020 * fs_));
        if (std::fabs(tone - tone_) > 1e-4) {
            tone_ = tone;
            const double fc = 1500.0 * std::pow(6.0, tone);
            lpL_.setLowpass(fs_, fc, 0.6);
            lpR_.setLowpass(fs_, fc, 0.6);
        }
    }

    inline void process(double inL, double inR, double& outL, double& outR) noexcept
    {
        dly_ += timeK_ * (target_ - dly_);
        mix_ += mixK_ * (mixTarget_ - mix_);

        wow_ += 0.55 / fs_; if (wow_ >= 1.0) wow_ -= 1.0;
        flut_ += 5.3 / fs_; if (flut_ >= 1.0) flut_ -= 1.0;
        const double m = mod_ * (0.0018 * fs_ * sinCycle(wow_) + 0.00025 * fs_ * sinCycle(flut_));
        const double m2 = mod_ * (0.0018 * fs_ * sinCycle(wow_ + 0.25) + 0.00025 * fs_ * sinCycle(flut_ + 0.4));

        const double dl = lineL_.read(dly_ + m);
        const double dr = lineR_.read(dly_ + m2);

        const double fl = sat(lpL_.process(hpL_.process(dl))) * fb_;
        const double fr = sat(lpR_.process(hpR_.process(dr))) * fb_;

        const double c = cross_.next();   // 0 straight, 1 ping-pong
        const double toL = inL + fl, toR = inR + fr;
        const double pl = toL + c * (0.5 * (inL + inR) + fr - toL), pr = toR + c * (fl - toR);
        lineL_.push(pl);
        lineR_.push(pr);
        if (std::fabs(pl) + std::fabs(pr) > 1e-6) quiet_ = 0;
        else if (!empty()) ++quiet_;
        outL = inL + mix_ * dl;
        outR = inR + mix_ * dr;
    }

private:
    static inline double sat(double x) noexcept { return fastTanh(x * 1.4) / 1.4; }

    double fs_ = 48000.0;
    DelayLine lineL_, lineR_;
    OnePole hpL_, hpR_;
    Biquad lpL_, lpR_;
    double target_ = 1000.0, dly_ = 1000.0, timeK_ = 0.001, fb_ = 0.3;
    double mix_ = 0.0, mixTarget_ = 0.0, mixK_ = 0.0005, mod_ = 0.2, tone_ = -1.0;
    double wow_ = 0.0, flut_ = 0.0;
    int quiet_ = 0;   // samples since something audible went into the lines
    Ramp cross_;
};

// ---------------------------------------------------------------------------
// 5-band post EQ (low shelf, 3 peaks, high shelf), +-12 dB
class PostEq {
public:
    static constexpr int kBands = 5;
    static constexpr double kFreqs[kBands] = { 80.0, 250.0, 800.0, 2500.0, 6000.0 };

    // the filter of a band; the window draws its curve with it
    static void design(Biquad& b, double fs, int band, double gainDb) noexcept
    {
        if (band == 0) b.setLowShelf(fs, kFreqs[band], 0.7, gainDb);
        else if (band == kBands - 1) b.setHighShelf(fs, kFreqs[band], 0.7, gainDb);
        else b.setPeak(fs, kFreqs[band], 0.9, gainDb);
    }

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        for (double& g : gains_) g = 1e9;   // force recompute
        const double zero[kBands] = { 0, 0, 0, 0, 0 };
        set(zero, 0);
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < kBands; ++i) { l_[i].reset(); r_[i].reset(); }
    }

    // glide: samples until the bands arrive there
    void set(const double* gainsDb, int glide) noexcept
    {
        for (int i = 0; i < kBands; ++i) {
            if (std::fabs(gainsDb[i] - gains_[i]) < 1e-4)
                continue;
            gains_[i] = gainsDb[i];
            Biquad b;
            design(b, fs_, i, gainsDb[i]);
            l_[i].glideTo(b, glide);
            r_[i].glideTo(b, glide);
        }
    }

    inline void process(double& l, double& r) noexcept
    {
        for (int i = 0; i < kBands; ++i) {
            l = l_[i].process(l);
            r = r_[i].process(r);
        }
    }

private:
    double fs_ = 48000.0;
    double gains_[kBands] {};
    GlidingBiquad l_[kBands], r_[kBands];
};

} // namespace bf
