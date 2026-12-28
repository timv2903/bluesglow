// Bluesglow – transpose (pitch shifter) and doubler
//
// PitchShifter: time-domain shifter for a guitar in front of the amp. A read
// tap runs through a short delay line at the pitch ratio; when it drifts out
// of its window it is crossfaded to a new position one or more waveform
// periods away, chosen by cross-correlation (WSOLA idea), so the splice keeps
// the phase and does not warble. Only the shifted signal is delayed (about
// 10 .. 15 ms on average); the dry signal stays at zero latency.
//
// Doubler: turns one take into two, left and right. The second take is a copy
// that comes `time` ms later, drifts by a fraction of a millisecond like a
// player who never hits exactly the same spot twice, and has its phases
// scrambled by two all-passes so it is not a plain copy.
//
//   left  = x - g * copy        right = copy + g * x        g = 1/4
//
// A plain "original left, copy right" cancels single notes completely in mono
// and leans towards the side that comes first. The small crossfeed bounds
// both: no frequency dips by more than 2.8 dB on either side or by more than
// 9 dB (below the average) in the mono sum, and the pick attack is on both
// sides. Larger g is safer in mono but moves single notes to one side.
//
// With the dual amp the second amp is delayed instead (TakeDelay alone).
#pragma once

#include "Filters.hpp"

#include <cmath>
#include <cstdint>

namespace bf {

class PitchShifter {
public:
    void prepare(double fs)
    {
        fs_ = fs;
        line_.allocate(static_cast<size_t>(0.08 * fs) + 64);
        dMin_ = 0.002 * fs;
        jMin_ = 0.006 * fs;    // splice distance: covers one period down to ~55 Hz
        jMax_ = 0.019 * fs;
        fadeLen_ = 0.005 * fs;
        win_ = static_cast<int>(0.005 * fs);
        step_ = fs > 36000.0 ? static_cast<int>(fs / 24000.0) : 1;
        setRatio(ratio_);
        reset();
    }

    void reset() noexcept
    {
        line_.clear();
        restart();
    }

    // while switched off: keep the line filled, so that switching on does not
    // start with silence and a step when the first delayed sample arrives
    void feed(double x) noexcept { line_.push(x); }

    void restart() noexcept
    {
        dA_ = 0.010 * fs_;
        fading_ = false;
        fadePos_ = 0;
    }

    void setRatio(double r) noexcept
    {
        ratio_ = r;
        dLow_ = dMin_ + (r > 1.0 ? (r - 1.0) * fadeLen_ : 0.0);   // the old tap must not overtake the input
        dHigh_ = dMin_ + jMax_;
    }

    inline double process(double x) noexcept
    {
        line_.push(x);
        const double inc = 1.0 - ratio_;   // the delay of a tap changes by this per sample
        double y = line_.read(dA_);
        if (fading_) {
            const double t = (fadePos_ + 0.5) / fadeLen_;
            const double g = 0.5 - 0.5 * std::cos(kPi * t);
            y += g * (line_.read(dB_) - y);
            dB_ += inc;
            if (++fadePos_ >= static_cast<int>(fadeLen_)) {
                dA_ = dB_;
                fading_ = false;
                return y;
            }
        }
        dA_ += inc;
        if (!fading_) {
            if (ratio_ > 1.0 && dA_ < dLow_) splice(1);
            else if (ratio_ < 1.0 && dA_ > dHigh_) splice(-1);
        }
        return y;
    }

    double averageDelayMs() const noexcept
    {
        const double lo = ratio_ > 1.0 ? dLow_ : dHigh_ - 0.5 * (jMin_ + jMax_);
        const double hi = ratio_ > 1.0 ? dLow_ + 0.5 * (jMin_ + jMax_) : dHigh_;
        return 500.0 * (lo + hi) / fs_;
    }

private:
    // correlation of the recent history at the current tap with the history
    // dir * J samples further (up: older, down: newer), normalised by energy
    double score(double dNew, int stride) const noexcept
    {
        // a tap can run past the input for a moment if the ratio rises during a crossfade; like
        // DelayLine::read(), take the newest sample then
        const size_t from = static_cast<size_t>(dA_ > 1.0 ? dA_ : 1.0), to = static_cast<size_t>(dNew > 1.0 ? dNew : 1.0);
        double ab = 0.0, bb = 1e-12;
        for (int k = 0; k < win_; k += stride) {
            const double a = line_.tap(from + static_cast<size_t>(k));
            const double b = line_.tap(to + static_cast<size_t>(k));
            ab += a * b;
            bb += b * b;
        }
        return ab / std::sqrt(bb);
    }

    void splice(int dir) noexcept
    {
        const int j0 = static_cast<int>(jMin_), j1 = static_cast<int>(jMax_);
        int best = (j0 + j1) / 2;
        double bestScore = -1e300;
        for (int j = j0; j <= j1; j += step_) {   // coarse search
            const double s = score(dA_ + dir * j, step_);
            if (s > bestScore) { bestScore = s; best = j; }
        }
        if (step_ > 1) {                          // refine at full resolution
            const int c = best;
            for (int j = c - step_ + 1; j < c + step_; ++j) {
                if (j < j0 || j > j1 || j == c) continue;
                const double s = score(dA_ + dir * j, 1);
                if (s > bestScore) { bestScore = s; best = j; }
            }
        }
        dB_ = dA_ + dir * best;
        fading_ = true;
        fadePos_ = 0;
    }

    DelayLine line_;
    double fs_ = 48000.0, ratio_ = 1.0;
    double dA_ = 480.0, dB_ = 480.0;
    double dMin_ = 96.0, dLow_ = 96.0, dHigh_ = 1000.0, jMin_ = 288.0, jMax_ = 912.0, fadeLen_ = 240.0;
    int win_ = 240, step_ = 2, fadePos_ = 0;
    bool fading_ = false;
};

// ---------------------------------------------------------------------------
// the timing of a second take: delay with an irregular slow drift
class TakeDelay {
public:
    void prepare(double fs, uint32_t seed)
    {
        fs_ = fs;
        seed0_ = seed;
        line_.allocate(static_cast<size_t>(0.045 * fs) + 16);
        depth_ = 0.0006 * fs;
        holdLen_ = static_cast<int>(0.35 * fs);
        smoothK_ = 1.0 - std::exp(-2.0 * kPi * 0.6 / fs);
        timeK_ = 1.0 - std::exp(-1.0 / (0.06 * fs));
        reset();
    }

    void reset() noexcept
    {
        line_.clear();
        m1_ = m2_ = rnd_ = 0.0;
        hold_ = 0;
        seed_ = seed0_;
        t1_ = t2_ = target_;
    }

    void setTime(double ms) noexcept { target_ = ms * 0.001 * fs_; }
    void snap() noexcept { t1_ = t2_ = target_; }
    void feed(double x) noexcept { line_.push(x); }   // while switched off (see PitchShifter)

    inline double process(double x) noexcept
    {
        line_.push(x);
        // a new random target now and then, smoothed twice (~0.6 Hz)
        if (--hold_ <= 0) {
            seed_ = seed_ * 1664525u + 1013904223u;
            rnd_ = (static_cast<double>(seed_ >> 8) / 8388608.0) - 1.0;
            hold_ = holdLen_ / 2 + static_cast<int>((seed_ >> 20) % static_cast<uint32_t>(holdLen_));
        }
        m1_ += smoothK_ * (rnd_ - m1_);
        m2_ += smoothK_ * (m1_ - m2_);
        t1_ += timeK_ * (target_ - t1_);
        t2_ += timeK_ * (t1_ - t2_);
        return line_.read(t2_ + depth_ * m2_);
    }

private:
    DelayLine line_;
    double fs_ = 48000.0, target_ = 960.0, t1_ = 960.0, t2_ = 960.0;
    double depth_ = 29.0, smoothK_ = 1e-4, timeK_ = 1e-3;
    double m1_ = 0.0, m2_ = 0.0, rnd_ = 0.0;
    int holdLen_ = 16800, hold_ = 0;
    uint32_t seed_ = 1u, seed0_ = 1u;
};

class Doubler {
public:
    void prepare(double fs)
    {
        take_.prepare(fs, 12345u);
        apA_.set(fs, 650.0, 0.7);
        apB_.set(fs, 2400.0, 0.7);
        reset();
    }

    void reset() noexcept { take_.reset(); apA_.reset(); apB_.reset(); }
    void setTime(double ms) noexcept { take_.setTime(ms); }
    void snap() noexcept { take_.snap(); }

    // while switched off: keep the line filled; restart() when switched on
    void feed(double l, double r) noexcept { take_.feed(0.5 * (l + r)); }
    void restart() noexcept { take_.snap(); apA_.reset(); apB_.reset(); }

    // stereo in/out; an existing side signal (room, dual amp) is kept
    inline void process(double& l, double& r) noexcept
    {
        const double x = 0.5 * (l + r), side = 0.5 * (l - r);
        const double c = apB_.process(apA_.process(take_.process(x)));
        l = kNorm * (x - kCross * c) + side;
        r = kNorm * (c + kCross * x) - side;
    }

private:
    struct Allpass2 {
        double b0 = 1.0, b1 = 0.0, x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        void set(double fs, double f, double q) noexcept
        {
            const double w = 2.0 * kPi * OnePole::clampF(fs, f) / fs, al = std::sin(w) / (2.0 * q);
            b0 = (1.0 - al) / (1.0 + al);
            b1 = -2.0 * std::cos(w) / (1.0 + al);
        }
        void reset() noexcept { x1 = x2 = y1 = y2 = 0.0; }
        inline double process(double x) noexcept
        {
            const double y = b0 * (x - y2) + b1 * (x1 - y1) + x2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };

    static constexpr double kCross = 0.25;
    static constexpr double kNorm = 0.97014250014533188;     // 1 / sqrt(1 + g^2): same power as the input
    TakeDelay take_;
    Allpass2 apA_, apB_;
};

} // namespace bf
