// Bluesglow – chromatic tuner (pitch detection)
//
// McLeod pitch method (normalised square difference function) on a decimated
// copy of the input (~11-12 kHz). The analysis of each frame is spread over
// many audio blocks, so the CPU load per block stays tiny and constant.
// Only runs while the tuner is switched on. Result: frequency in Hz (0 = none).
#pragma once

#include "Filters.hpp"

namespace bf {

class Tuner {
public:
    static constexpr int kWindow = 1024;   // analysis window (decimated samples, ~90 ms)
    static constexpr int kHop = 512;       // new frame every ~45 ms
    static constexpr int kMinLag = 4;      // highest pitch ~2 kHz
    static constexpr int kMaxLag = 600;    // ~19 Hz
    static constexpr int kRing = 2048;

    void prepare(double fs) noexcept
    {
        decim_ = static_cast<int>(fs / 11025.0);
        if (decim_ < 1) decim_ = 1;
        rate_ = fs / decim_;
        // 4th order Butterworth anti-alias filter
        const double fc = 0.2 * rate_;   // well below the new Nyquist
        aa1_.setLowpass(fs, fc, 0.5412);
        aa2_.setLowpass(fs, fc, 1.3066);
        reset();
    }

    void reset() noexcept
    {
        aa1_.reset(); aa2_.reset();
        for (float& v : ring_) v = 0.0f;
        w_ = 0; phase_ = 0; fresh_ = 0; lag_ = -1;
        freq_ = 0.0f; misses_ = 0;
        hist_[0] = hist_[1] = hist_[2] = 0.0;
    }

    inline void push(double x) noexcept
    {
        const double y = aa2_.process(aa1_.process(x));
        if (++phase_ >= decim_) {
            phase_ = 0;
            ring_[w_] = static_cast<float>(y);
            w_ = (w_ + 1) & (kRing - 1);
            ++fresh_;
        }
    }

    // call once per audio block: does a bounded amount of analysis work
    void work(int budgetLags) noexcept
    {
        if (lag_ < 0) {
            if (fresh_ < kHop)
                return;
            fresh_ = 0;
            startFrame();
            if (lag_ < 0)
                return;
        }
        for (int n = 0; n < budgetLags && lag_ <= kMaxLag; ++n, ++lag_) {
            const int len = kWindow - lag_;
            double r = 0.0;
            for (int i = 0; i < len; ++i)
                r += static_cast<double>(frame_[i]) * frame_[i + lag_];
            const double m = (cum_[len] - cum_[0]) + (cum_[kWindow] - cum_[lag_]);
            nsdf_[lag_] = m > 1e-12 ? 2.0 * r / m : 0.0;
        }
        if (lag_ > kMaxLag) {
            finishFrame();
            lag_ = -1;
        }
    }

    float frequency() const noexcept { return freq_; }
    double analysisRate() const noexcept { return rate_; }

private:
    void startFrame() noexcept
    {
        double e = 0.0;
        cum_[0] = 0.0;
        for (int i = 0; i < kWindow; ++i) {
            const float v = ring_[(w_ - kWindow + i) & (kRing - 1)];
            frame_[i] = v;
            e += static_cast<double>(v) * v;
            cum_[i + 1] = e;
        }
        // too quiet (or silence): no pitch
        if (e / kWindow < 1e-7) {
            noPitch();
            return;
        }
        lag_ = kMinLag;
    }

    void noPitch() noexcept
    {
        if (++misses_ >= 3) {
            freq_ = 0.0f;
            hist_[0] = hist_[1] = hist_[2] = 0.0;
        }
    }

    void finishFrame() noexcept
    {
        // key maxima: highest point of every positive lobe after the first negative zero crossing
        int keys[64];
        int numKeys = 0;
        double best = 0.0;
        int i = kMinLag;
        while (i <= kMaxLag && nsdf_[i] > 0.0) ++i;   // skip the lobe around lag 0
        while (i <= kMaxLag && numKeys < 64) {
            while (i <= kMaxLag && nsdf_[i] <= 0.0) ++i;
            if (i > kMaxLag) break;
            int peak = i;
            while (i <= kMaxLag && nsdf_[i] > 0.0) {
                if (nsdf_[i] > nsdf_[peak]) peak = i;
                ++i;
            }
            if (i > kMaxLag && peak >= kMaxLag) break;   // lobe cut off at the end of the range
            keys[numKeys++] = peak;
            if (nsdf_[peak] > best) best = nsdf_[peak];
        }
        if (numKeys == 0 || best < 0.6) {
            noPitch();
            return;
        }
        const double thr = 0.9 * best;
        int k = keys[0];
        for (int j = 0; j < numKeys; ++j) {
            if (nsdf_[keys[j]] >= thr) { k = keys[j]; break; }
        }
        double tau = interpolate(k);
        // precision: the peak at the largest multiple of the period has the same
        // interpolation error, divided by the multiple
        for (int m = static_cast<int>((kMaxLag - 2) / tau); m >= 2; --m) {
            const int c = static_cast<int>(m * tau + 0.5);
            int pk = c;
            for (int j = c - 2; j <= c + 2; ++j)
                if (j > kMinLag && j < kMaxLag && nsdf_[j] > nsdf_[pk]) pk = j;
            if (pk <= kMinLag || pk >= kMaxLag || nsdf_[pk] < 0.8 * nsdf_[k])
                continue;
            const double t = interpolate(pk) / m;
            if (std::fabs(t / tau - 1.0) < 0.02)
                tau = t;
            break;
        }
        const double f = rate_ / tau;
        misses_ = 0;

        // median of the last three detections removes single octave slips
        hist_[2] = hist_[1];
        hist_[1] = hist_[0];
        hist_[0] = f;
        double a = hist_[0], b = hist_[1], c = hist_[2];
        if (b <= 0.0 || c <= 0.0) { freq_ = static_cast<float>(f); return; }
        if (a > b) { const double t = a; a = b; b = t; }
        if (b > c) { const double t = b; b = c; c = t; }
        if (a > b) { const double t = a; a = b; b = t; }
        // only use the median when the newest value is an outlier, so the display reacts quickly
        const double med = b;
        freq_ = static_cast<float>(std::fabs(f / med - 1.0) > 0.03 ? med : f);
    }

    // parabolic interpolation of the NSDF peak at integer lag k
    double interpolate(int k) const noexcept
    {
        if (k <= kMinLag || k >= kMaxLag)
            return k;
        const double a = nsdf_[k - 1], b = nsdf_[k], c = nsdf_[k + 1];
        const double den = a - 2.0 * b + c;
        return std::fabs(den) > 1e-12 ? k + 0.5 * (a - c) / den : k;
    }

    Biquad aa1_, aa2_;
    int decim_ = 4, phase_ = 0, fresh_ = 0, lag_ = -1, misses_ = 0;
    double rate_ = 12000.0;
    float ring_[kRing] {};
    int w_ = 0;
    float frame_[kWindow] {};
    double cum_[kWindow + 1] {};
    double nsdf_[kMaxLag + 2] {};
    double hist_[3] {};
    float freq_ = 0.0f;
};

} // namespace bf
