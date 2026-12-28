// Bluesglow – basic filter building blocks
// All filters run in double precision for stability at oversampled rates.
#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

namespace bf {

constexpr double kPi = 3.14159265358979323846;

// sin(2 pi x) for x >= 0, x in cycles, for the LFOs (delay and reverb
// modulation call it up to 14 times per sample). Error below 1e-9
inline double sinCycle(double x) noexcept
{
    x -= static_cast<int>(x + 0.5);              // -0.5 .. 0.5
    if (x > 0.25) x = 0.5 - x;                   // sin(pi - a) = sin(a)
    else if (x < -0.25) x = -0.5 - x;
    const double a = 2.0 * kPi * x, a2 = a * a;
    return a * (1.0 + a2 * (-1.0 / 6 + a2 * (1.0 / 120 + a2 * (-1.0 / 5040 + a2 * (1.0 / 362880
             + a2 * (-1.0 / 39916800 + a2 * (1.0 / 6227020800.0)))))));
}

// ---------------------------------------------------------------------------
// Second order section (transposed direct form II), RBJ cookbook designs
struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    inline double process(double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }
    // settled state for a constant input x (no step response when it starts)
    void resetTo(double x) noexcept
    {
        const double y = x * (b0 + b1 + b2) / (1.0 + a1 + a2);
        z2 = b2 * x - a2 * y;
        z1 = y - b0 * x;
    }

    void setIdentity() noexcept
    {
        b0 = 1.0; b1 = b2 = a1 = a2 = 0.0;
    }

    void setLowpass(double fs, double f, double q) noexcept
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        norm((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void setHighpass(double fs, double f, double q) noexcept
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        norm((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }

    void setPeak(double fs, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        norm(1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
    }

    void setLowShelf(double fs, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        const double s = 2.0 * std::sqrt(A) * al;
        norm(A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
             (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }

    void setHighShelf(double fs, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.0 * q);
        const double s = 2.0 * std::sqrt(A) * al;
        norm(A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
             (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }

private:
    void norm(double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }
};

// ---------------------------------------------------------------------------
// First order section (bilinear transform), used for coupling caps and RC networks
struct OnePole {
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;
    double x1 = 0.0, y1 = 0.0;

    inline double process(double x) noexcept
    {
        const double y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x;
        y1 = y;
        return y;
    }

    void reset() noexcept { x1 = y1 = 0.0; }

    static double clampF(double fs, double f) noexcept
    {
        const double fmax = 0.49 * fs;
        return f < 1.0 ? 1.0 : (f > fmax ? fmax : f);
    }

    void setLowpass(double fs, double f) noexcept
    {
        const double K = std::tan(kPi * clampF(fs, f) / fs);
        b0 = K / (1.0 + K); b1 = b0; a1 = (K - 1.0) / (K + 1.0);
    }

    void setHighpass(double fs, double f) noexcept
    {
        const double K = std::tan(kPi * clampF(fs, f) / fs);
        b0 = 1.0 / (1.0 + K); b1 = -b0; a1 = (K - 1.0) / (K + 1.0);
    }
};

// ---------------------------------------------------------------------------
// A filter whose coefficients glide to new values sample by sample. Setting them
// at once while a note sounds makes the output jump. The stable region of a
// first or second order section is convex: every step in between is stable too.
template <class Filter, int N>
class Gliding {
public:
    void reset() noexcept { f_.reset(); }
    void snap(const Filter& t) noexcept { t_ = t; land(); }
    // reach the coefficients of t after `samples` samples
    void glideTo(const Filter& t, int samples) noexcept
    {
        t_ = t;
        left_ = samples;
        if (samples <= 0) { land(); return; }
        for (int k = 0; k < N; ++k) d_[k] = (coeff(t_, k) - coeff(f_, k)) / samples;
    }
    inline double process(double x) noexcept
    {
        if (left_ > 0) {
            if (--left_ == 0) land();
            else for (int k = 0; k < N; ++k) coeff(f_, k) += d_[k];
        }
        return f_.process(x);
    }

private:
    static double& coeff(Biquad& f, int k) noexcept
    {
        switch (k) { case 0: return f.b0; case 1: return f.b1; case 2: return f.b2; case 3: return f.a1; default: return f.a2; }
    }
    static double& coeff(OnePole& f, int k) noexcept { return k == 0 ? f.b0 : (k == 1 ? f.b1 : f.a1); }
    void land() noexcept
    {
        for (int k = 0; k < N; ++k) coeff(f_, k) = coeff(t_, k);
        left_ = 0;
    }

    Filter f_, t_;
    double d_[N] = {};
    int left_ = 0;
};
using GlidingBiquad = Gliding<Biquad, 5>;
using GlidingOnePole = Gliding<OnePole, 3>;

// ---------------------------------------------------------------------------
// Linear per-sample ramp for gain-like parameters (avoids zipper noise)
struct Ramp {
    double value = 0.0, step = 0.0, target = 0.0;
    int remaining = 0;

    void snap(double v) noexcept { value = target = v; step = 0.0; remaining = 0; }

    void setTarget(double t, int samples) noexcept
    {
        if (samples <= 0) { snap(t); return; }
        target = t;
        step = (t - value) / samples;
        remaining = samples;
    }

    inline double next() noexcept
    {
        if (remaining > 0) {
            value = (--remaining == 0) ? target : value + step;   // land exactly on the target
        }
        return value;
    }

    // advance by n samples without reading the values
    void skip(int n) noexcept
    {
        if (remaining <= 0) return;
        if (n >= remaining) { value = target; remaining = 0; }
        else { value += step * n; remaining -= n; }
    }
};

// Audio ("log") taper of a potentiometer, p in [0,1]. k controls the steepness.
inline double audioTaper(double p, double k = 4.6) noexcept
{
    return (std::exp(k * p) - 1.0) / (std::exp(k) - 1.0);
}

// Rational (Pade 7/6) tanh approximation: max error 1e-4, monotonic, ~4x faster than std::tanh
inline double fastTanh(double x) noexcept
{
    if (x > 4.97) return 1.0;
    if (x < -4.97) return -1.0;
    const double x2 = x * x;
    return x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)))
             / (135135.0 + x2 * (62370.0 + x2 * (3150.0 + 28.0 * x2)));
}

inline double dbToGain(double db) noexcept { return std::pow(10.0, db / 20.0); }

inline double clamp(double v, double lo, double hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

inline double smoothstep(double x) noexcept
{
    x = clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

// ---------------------------------------------------------------------------
// Ring buffer delay line with 4-point Hermite interpolation.
// allocate() must be called outside the audio thread.
class DelayLine {
public:
    void allocate(size_t maxDelay)
    {
        size_t n = 16;
        while (n < maxDelay + 8) n <<= 1;
        buf_.assign(n, 0.0f);
        mask_ = n - 1;
        w_ = 0;
    }

    void clear() noexcept
    {
        for (auto& v : buf_) v = 0.0f;
        w_ = 0;
    }

    size_t capacity() const noexcept { return buf_.empty() ? 0 : buf_.size() - 8; }

    inline void push(double x) noexcept
    {
        buf_[w_] = static_cast<float>(x);
        w_ = (w_ + 1) & mask_;
    }

    // integer delay: tap(0) is the most recently pushed sample
    inline double tap(size_t d) const noexcept { return buf_[(w_ - 1 - d) & mask_]; }

    // fractional delay in samples (>= 1)
    inline double read(double d) const noexcept
    {
        if (d < 1.0) d = 1.0;
        const double maxD = static_cast<double>(capacity());
        if (d > maxD) d = maxD;
        const size_t D = static_cast<size_t>(d);
        const double f = d - static_cast<double>(D);
        const double y0 = tap(D - 1), y1 = tap(D), y2 = tap(D + 1), y3 = tap(D + 2);
        const double c1 = 0.5 * (y2 - y0);
        const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
        const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

private:
    std::vector<float> buf_;
    size_t mask_ = 0, w_ = 0;
};

} // namespace bf
