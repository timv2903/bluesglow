// Bluesglow – noise gate with two stages and one detector
//
// The detector listens to the clean guitar at the input, where notes and noise
// are furthest apart. It controls two gain stages:
//  * behind the preamp: this one shapes the fade. A distorting amp squeezes
//    the level, so turning down its input fades slowly and unevenly; behind
//    the distortion the fade follows the RELEASE knob at any gain setting
//    (a power amp in deep saturation still delays it a little)
//  * at the input: closes once the second stage is 30 dB down, so that no
//    noise gets into the pedals and the amp any more
// The spring reverb, delay and studio reverb come later and ring out freely.
// While the Bucket Echo (in front of the amp) is on, the input stage shapes the
// fade instead and the second one stays open as long as echoes are sounding.
#pragma once

#include "Filters.hpp"

namespace bf {

class NoiseGate {
public:
    static constexpr double kOff = -89.5;            // dB, threshold at or below: gate off
    static constexpr double kMinDb = -90.0, kMaxDb = -30.0;
    static constexpr double kChunk = 0.25;           // s, see noiseDb()
    // LEARN: the gate closes 6 dB below its threshold; 3 dB on top of that
    // keep the noise from ever holding it open
    static constexpr double kLearnMargin = 9.0;
    static constexpr double kLearnLoud = -42.0;      // dB: louder than this is playing, not noise
    static double learnedThreshold(double noiseDb) noexcept { return clamp(noiseDb + kLearnMargin, -85.0, kMaxDb); }

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        att_ = 1.0 - std::exp(-1.0 / (0.001 * fs));
        rel_ = 1.0 - std::exp(-1.0 / (0.015 * fs));   // follows a muted string quickly
        openK_ = 1.0 - std::exp(-1.0 / (0.001 * fs));
        holdLen_ = static_cast<int>(0.050 * fs);      // longer than a period of the lowest note
        chunkLen_ = static_cast<int>(kChunk * fs);
        reset();
    }

    void reset() noexcept
    {
        env_ = 0.0;
        open_ = true;
        hold_ = holdLen_;
        pre_ = post_ = 1.0;
        chunkMax_ = noise_ = 0.0;
        chunkPos_ = 0;
    }

    // releaseMs: time of the fade down to -60 dB
    void set(double thresholdDb, double releaseMs) noexcept
    {
        on_ = thresholdDb > kOff;
        thr_ = dbToGain(thresholdDb);
        closeMul_ = std::pow(10.0, -3.0 / (0.001 * releaseMs * fs_));
    }

    // one input sample; true = open
    inline bool detect(double x) noexcept
    {
        const double a = std::fabs(x);
        env_ += (a > env_ ? att_ : rel_) * (a - env_);
        if (env_ > chunkMax_) chunkMax_ = env_;
        if (++chunkPos_ >= chunkLen_) { noise_ = chunkMax_; chunkMax_ = env_; chunkPos_ = 0; }
        // opens at the threshold, closes 6 dB below it and 50 ms later
        if (!on_ || env_ > thr_) { open_ = true; hold_ = holdLen_; }
        else if (env_ > 0.5 * thr_) hold_ = holdLen_;
        else if (hold_ > 0) --hold_;
        else open_ = false;
        return open_;
    }

    // gain of the input stage. echo 0..1: how much the input stage shapes the fade
    inline double inputGain(bool open, double echo) noexcept
    {
        fade(pre_, open);
        if (pre_ == 1.0) return 1.0;
        const double k = pre_ >= kLate ? 1.0 : pre_ * (1.0 / kLate);
        const double late = k * k;
        return late + echo * (pre_ - late);
    }

    // gain of the stage behind the preamp
    inline double ampGain(bool open) noexcept { fade(post_, open); return post_; }

    double threshold() const noexcept { return thr_; }
    bool on() const noexcept { return on_; }
    bool isOpen() const noexcept { return open_; }
    // loudest detector level of the last completed 0.25 s, for the noise
    // display and LEARN
    double noiseDb() const noexcept { return 20.0 * std::log10(noise_ + 1e-6); }

private:
    static constexpr double kLate = 0.0316;   // -30 dB

    inline void fade(double& g, bool open) const noexcept
    {
        if (open) {
            if (g < 1.0) { g += openK_ * (1.0 - g); if (g > 0.9999) g = 1.0; }
        } else if (g > 0.0) {
            g *= closeMul_;          // straight line in dB
            if (g < 1e-5) g = 0.0;
        }
    }

    double fs_ = 48000.0;
    bool on_ = false, open_ = true;
    double thr_ = 0.0, env_ = 0.0, att_ = 0.0, rel_ = 0.0, openK_ = 0.0, closeMul_ = 0.999;
    double pre_ = 1.0, post_ = 1.0;
    int hold_ = 0, holdLen_ = 2400;
    double chunkMax_ = 0.0, noise_ = 0.0;
    int chunkPos_ = 0, chunkLen_ = 12000;
};

} // namespace bf
