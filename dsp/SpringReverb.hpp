// Bluesglow – spring reverb tank
//
// A tank is a set of helical springs in parallel, with a small magnet on each end: one is
// moved by the driver, the other one induces the output. A bending wave on a helix is
// dispersive. The coils act like a chain of curved beams, for which
//
//     w = k b |q^2 - b^2| / sqrt(q^2 + b^2),    q = 1 / coil radius, k ~ wire radius
//
// (w angular frequency, b wave number). From low notes to the transition frequency, where
// w(b) has its maximum, the wave gets slower and slower: every echo is a chirp from low to
// high, the "drip" of a real tank, and each passage stretches it further. Nothing gets
// through above the transition frequency.
//
// A spring is not perfect: small irregularities of the winding and the joint in its middle, where
// the two halves of a transmission spring hang in each other, reflect a part of every wave, the
// more the shorter it is. So the chirps lose energy to a wash between them, and what is left after
// half a second is mostly wash. Here a spring is a chain of pieces with weak reflectors between
// them; from its reflections R1, R2 and its transmission T follows the transfer function
//
//     H = T / ((1 - R1) (1 - R2) - T^2)
//
// All values are chosen after measurements of real tanks, see docs/amps.md. No recording is used.
// A tank is linear and does not change, so its impulse response says all. It is calculated once
// per sample rate and applied as a partitioned convolution at about 12 kHz, enough for tanks
// that fall by 15 dB up to 5.5 kHz. The first echo needs over 20 ms, so the blocks of the
// convolution add no latency, and its work is spread evenly over the samples.
#pragma once

#include "Filters.hpp"
#include "IrConvolver.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>
#include <mutex>
#include <vector>

namespace bf {

enum SpringTank : int { kTankTwoLong = 0, kTankThreeLong, kTankThreeShort, kNumSpringTanks };

// ---------------------------------------------------------------------------
// impulse responses of all tanks as spectra of partitions, shared by all engines
class SpringTankSet {
public:
    static constexpr int B = 64, N = 2 * B, K = B + 1, kStride = 68;   // K bins, padded for SIMD
    static constexpr int kSkip = 2;   // partitions without taps: before the first echo

    struct Spring { double delay, fc; };   // passage of low notes in s, transition frequency in Hz
    struct Tank {
        int springs;
        Spring spring[3];
        double t60;           // decay at low frequencies, s
        double highLoss;      // at 4 kHz it is shorter by 1 / (1 + highLoss)
        double wash;          // strength of the irregularities at 0.6 of the transition frequency
        double top, order;    // roll-off of the two transducers: -3 dB at top Hz, slope 3 dB * order per octave
        double length;        // s
    };
    // Two long springs: a 4AB3C1B, the tank of the classic combos, measured from recordings: 29.9 and
    // 37.2 ms (another one, a 4EB2C1B: 28.7 and 35.9 ms). Data sheets say 33 and 41 ms, which is when the
    // middle of the chirp arrives. Three springs in a tank of 9": a type 8, read from published diagrams.
    // Three long springs: one spring of a type 9 is published (25.2 ms, 4.3 kHz), the other two follow in
    // the ratio of the data sheet, 33 : 37 : 41
    static const Tank& tank(int type) noexcept
    {
        static constexpr Tank t[kNumSpringTanks] = {
            { 2, { { 0.0299, 6300.0 }, { 0.0372, 6500.0 } }, 2.3, 0.6, 0.5, 4650.0, 18.0, 2.6 },
            { 3, { { 0.0252, 4300.0 }, { 0.0283, 4300.0 }, { 0.0313, 4300.0 } }, 2.5, 0.85, 0.2, 3500.0, 4.0, 2.6 },
            { 3, { { 0.0230, 4250.0 }, { 0.0263, 4250.0 }, { 0.0282, 4250.0 } }, 2.0, 0.85, 0.2, 3500.0, 4.0, 2.0 },
        };
        return t[type];
    }

    // spectra for this rate; `lead` (s) is taken off the delay: the filters around the
    // convolution need as long. Not on the audio thread
    static const SpringTankSet& get(double rate, double lead)
    {
        static std::mutex mutex;
        static std::vector<std::unique_ptr<const SpringTankSet>> sets;
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& s : sets)
            if (s->rate_ == rate && s->lead_ == lead) return *s;
        sets.push_back(std::unique_ptr<const SpringTankSet>(new SpringTankSet(rate, lead)));
        return *sets.back();
    }

    int parts(int type) const noexcept { return parts_[type]; }
    int maxParts() const noexcept { return *std::max_element(parts_, parts_ + kNumSpringTanks); }
    const float* re(int type) const noexcept { return re_[type].data(); }
    const float* im(int type) const noexcept { return im_[type].data(); }

    // impulse response from t = 0 on (also for the tests)
    static std::vector<double> response(int type, double rate, double lead)
    {
        using cd = std::complex<double>;
        const Tank& tk = tank(type);
        const int len = static_cast<int>(tk.length * rate);
        int n = 1;
        while (n < len + len / 2) n <<= 1;   // the response has faded away before it wraps around
        std::vector<cd> h(static_cast<size_t>(n), cd());
        const double df = rate / n;
        for (int s = 0; s < tk.springs; ++s) addSpring(h, tk, s, df, lead);
        // equally loud tanks: the same power for a guitar (its spectrum falls with 1/f) from 100 Hz on
        double power = 0.0, weight = 0.0;
        for (int k = 1; k <= n / 2; ++k) {
            const double f = k * df;
            if (f < 100.0 || f > 5000.0) continue;
            // the current of the coil: rises up to about 300 Hz, falls from 900 Hz on (see ReverbDriverBlock)
            const double lo = 300.0 / f, hi = f / 900.0;
            const double w = 1.0 / (f * (1.0 + lo * lo) * (1.0 + hi * hi));
            power += std::norm(h[k]) * w;
            weight += w;
        }
        const double g = std::sqrt(weight / power) / n;
        for (int k = 1; k < n / 2; ++k) { h[k] *= g; h[n - k] = std::conj(h[k]); }
        h[0] = h[n / 2] = cd();
        inverseFft(h);
        std::vector<double> r(static_cast<size_t>(len));
        const int fade = len / 6;
        for (int i = 0; i < len; ++i) {
            const double w = i < len - fade ? 1.0 : 0.5 + 0.5 * std::cos(kPi * (i - len + fade) / fade);
            r[i] = h[i].real() * w;
        }
        return r;
    }

private:
    SpringTankSet(double rate, double lead) : rate_(rate), lead_(lead)
    {
        for (int t = 0; t < kNumSpringTanks; ++t) {
            const std::vector<double> h = response(t, rate, lead);
            const int len = static_cast<int>(h.size());
            const int parts = parts_[t] = std::max(0, (len - kSkip * B + B - 1) / B);
            re_[t].assign(static_cast<size_t>(parts) * kStride, 0.0f);
            im_[t].assign(static_cast<size_t>(parts) * kStride, 0.0f);
            for (int p = 0; p < parts; ++p) {
                std::complex<float> x[N];
                for (int i = 0; i < B; ++i) {
                    const int k = (p + kSkip) * B + i;
                    if (k < len) x[i] = static_cast<float>(h[k] / N);   // 1/N of the inverse FFT
                }
                FixedFft<N>::get().run(x, false);
                for (int k = 0; k < K; ++k) {
                    re_[t][static_cast<size_t>(p) * kStride + k] = x[k].real();
                    im_[t][static_cast<size_t>(p) * kStride + k] = x[k].imag();
                }
            }
        }
    }

    // law of the helix for q = 1: w = b (1 - b^2) / sqrt(1 + b^2), maximum at b = 0.48587
    static double helix(double b, double& slope) noexcept
    {
        const double b2 = b * b, r = 1.0 / std::sqrt(1.0 + b2);
        slope = ((1.0 - 3.0 * b2) * (1.0 + b2) - b2 * (1.0 - b2)) * r * r * r;
        return b * (1.0 - b2) * r;
    }

    // adds the transfer function of one spring to the bins below its transition frequency
    static void addSpring(std::vector<std::complex<double>>& h, const Tank& tk, int s, double df, double lead)
    {
        using cd = std::complex<double>;
        // products without the checks for infinities of the standard library, which take most of the time
        const auto mul = [](cd a, cd c) { return cd(a.real() * c.real() - a.imag() * c.imag(), a.real() * c.imag() + a.imag() * c.real()); };
        const auto inverse = [](cd a) { const double m = 1.0 / (a.real() * a.real() + a.imag() * a.imag()); return cd(a.real() * m, -a.imag() * m); };
        const Spring& sp = tk.spring[s];
        const double nyquist = 0.5 * df * static_cast<double>(h.size());
        double unused;
        const double w0 = 2.0 * kPi * sp.fc / helix(0.485868271, unused);   // rad/s for w = 1 of the law

        // irregularities at random places with random strength; one more reflector is the joint in the middle
        constexpr int kSpots = 16, kPieces = kSpots + 2;
        struct Spot { double at, strength; } spot[kSpots + 1];
        unsigned seed = 2463534242u + 7919u * static_cast<unsigned>(s + 1);
        const auto random = [&seed] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed / 4294967296.0; };
        for (int i = 0; i < 20; ++i) random();
        double sum = 0.0;
        for (int i = 0; i < kSpots; ++i) {
            spot[i].at = (i + random()) / kSpots;
            double g = 0.0;
            for (int k = 0; k < 6; ++k) g += random() - 0.5;
            spot[i].strength = g;
            sum += g * g;
        }
        for (int i = 0; i < kSpots; ++i) spot[i].strength /= std::sqrt(sum);
        int joint = 0;
        while (joint < kSpots && spot[joint].at < 0.5) ++joint;
        for (int i = kSpots; i > joint; --i) spot[i] = spot[i - 1];
        spot[joint] = { 0.5, 0.0 };

        double b = 0.0;
        for (size_t k = 1; k < h.size() / 2; ++k) {
            const double f = static_cast<double>(k) * df;
            if (f >= sp.fc * 0.9999) break;
            const double w = 2.0 * kPi * f / w0;
            double slope = 1.0;
            for (int i = 0; i < 30; ++i) {   // Newton, from the previous bin; the law is concave: from below
                const double e = w - helix(b, slope);
                b += e / slope;
                if (std::fabs(e) < 1e-13) break;
            }
            helix(b, slope);
            const double loss = 6.9078 / tk.t60 * (1.0 + tk.highLoss * f * f / 16e6);   // 1/s
            const cd passage(-loss * sp.delay / slope, -b * w0 * sp.delay);
            // wave number relative to that at 0.6 of the transition frequency
            const double y = b / 0.214, y2 = y * y;
            const double spots = tk.wash * y, middle = 0.03 + 0.12 * y2;

            cd T = 1.0, R1 = 0.0, R2 = 0.0;   // of the pieces so far, seen from the start and from the end
            double at = 0.0;
            for (int i = 0; i < kPieces; ++i) {
                const double to = i < kPieces - 1 ? spot[i].at : 1.0;
                const cd p = std::polar(std::exp(passage.real() * (to - at)), passage.imag() * (to - at));
                at = to;
                T = mul(T, p);
                R2 = mul(R2, mul(p, p));
                if (i == kPieces - 1) break;
                // a small extra mass or gap: reflects the same to both sides, and nothing is lost
                const double e = i == joint ? middle : spots * spot[i].strength;
                const cd t = inverse(cd(1.0, -e)), r = mul(t, cd(0.0, e));
                const cd d = inverse(1.0 - mul(r, R2)), td = mul(t, d);
                R1 += mul(mul(T, T), mul(r, d));
                T = mul(T, td);
                R2 = r + mul(mul(t, td), R2);
            }
            const double edge = std::min(1.0, std::max(0.0, (f / nyquist - 0.9) / 0.1));   // ends softly at the low rate
            const double mag = std::cos(0.5 * kPi * edge) / std::sqrt(1.0 + std::pow(f / tk.top, tk.order));
            const cd all = mul(T, inverse(mul(1.0 - R1, 1.0 - R2) - mul(T, T)));
            h[k] += mul(all, std::polar(mag, 2.0 * kPi * f * lead));
        }
    }

    static void inverseFft(std::vector<std::complex<double>>& x)
    {
        const size_t n = x.size();
        for (size_t i = 1, j = 0; i < n; ++i) {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(x[i], x[j]);
        }
        std::vector<std::complex<double>> tw(n / 2);
        for (size_t i = 0; i < n / 2; ++i) tw[i] = std::polar(1.0, 2.0 * kPi * static_cast<double>(i) / static_cast<double>(n));
        for (size_t half = 1; half < n; half <<= 1) {
            const size_t step = n / (2 * half);
            for (size_t s = 0; s < n; s += 2 * half)
                for (size_t k = 0; k < half; ++k) {
                    const double wr = tw[k * step].real(), wi = tw[k * step].imag();
                    const std::complex<double> a = x[s + k], c = x[s + k + half];
                    const std::complex<double> d(c.real() * wr - c.imag() * wi, c.real() * wi + c.imag() * wr);
                    x[s + k] = a + d;
                    x[s + k + half] = a - d;
                }
        }
    }

    double rate_, lead_;
    int parts_[kNumSpringTanks] = {};
    std::vector<float> re_[kNumSpringTanks], im_[kNumSpringTanks];
};

// ---------------------------------------------------------------------------
class SpringReverb {
public:
    void prepare(double fs)
    {
        fs_ = fs;
        setReturn(0.0);
        factor_ = std::max(1, static_cast<int>(std::lround(fs / 12000.0)));
        const double rate = fs / factor_;
        // low-pass for both changes of the rate: windowed sinc, half its value at half the low rate
        const int len = kTaps * factor_;
        fir_.assign(static_cast<size_t>(len), 0.0f);
        double sum = 0.0;
        std::vector<double> h(static_cast<size_t>(len));
        for (int i = 0; i < len; ++i) {
            const double t = (i - 0.5 * (len - 1)) / factor_, u = 2.0 * t / kTaps;
            const double sinc = std::fabs(t) < 1e-9 ? 1.0 : std::sin(kPi * t) / (kPi * t);
            h[i] = sinc * bessel0(6.5 * std::sqrt(std::max(0.0, 1.0 - u * u)));
            sum += h[i];
        }
        for (int i = 0; i < len; ++i) fir_[i] = static_cast<float>(h[i] / sum);   // symmetric
        in_.assign(static_cast<size_t>(2 * len), 0.0f);
        set_ = &SpringTankSet::get(rate, (len - 1) / fs);
        maxParts_ = set_->maxParts();
        xr_.assign(static_cast<size_t>(maxParts_) * S::kStride, 0.0f);
        xi_.assign(xr_.size(), 0.0f);
        muteLen_ = static_cast<int>(0.010 * fs);
        reset();
    }

    void reset() noexcept
    {
        outHp_.reset();
        std::fill(in_.begin(), in_.end(), 0.0f);
        for (float& v : low_) v = 0.0f;
        for (float& v : block_) v = 0.0f;
        for (float& v : y_) v = 0.0f;
        for (float& v : accR_) v = 0.0f;
        for (float& v : accI_) v = 0.0f;
        inPos_ = phase_ = lowPos_ = w_ = newest_ = filled_ = done_ = 0;
        tank_ = want_;
        wait_ = 0;
        mute_.snap(1.0);
    }

    // another tank: the springs fade out for a moment, then what was played before rings in the new one
    void setTank(int type) noexcept { want_ = type; }

    // coupling capacitor behind the tank: corner in Hz (first order), 0 = a gentle low cut at 180 Hz
    void setReturn(double hz) noexcept
    {
        if (hz <= 0.0) { outHp_.setHighpass(fs_, 180.0, 0.707); return; }
        const double k = std::tan(kPi * hz / fs_), n = 1.0 / (1.0 + k);
        outHp_.b0 = n; outHp_.b1 = -n; outHp_.b2 = 0.0;
        outHp_.a1 = (k - 1.0) * n; outHp_.a2 = 0.0;
    }

    // the tank driven by the simulated 12AT7 driver stage
    inline double processDriven(double drive) noexcept
    {
        const int len = kTaps * factor_;
        if (--inPos_ < 0) inPos_ = len - 1;
        in_[inPos_] = in_[inPos_ + len] = static_cast<float>(drive);
        if (phase_ == 0) {   // once per sample of the low rate
            if (--lowPos_ < 0) lowPos_ = kTaps - 1;
            low_[lowPos_] = low_[lowPos_ + kTaps] = tick(dot(fir_.data(), in_.data() + inPos_, len));
        }
        float v = 0.0f;
        const float* f = fir_.data() + phase_;
        const float* y = low_ + lowPos_;
        for (int k = 0; k < kTaps; ++k) v += f[k * factor_] * y[k];
        if (++phase_ == factor_) phase_ = 0;
        if (want_ != tank_ && wait_ == 0 && mute_.target != 0.0) mute_.setTarget(0.0, muteLen_);
        return outHp_.process(mute_.next() * factor_ * static_cast<double>(v));
    }

private:
    using S = SpringTankSet;
    static constexpr int kTaps = 20;   // of the low-pass, in samples of the low rate

    static float dot(const float* a, const float* b, int n) noexcept   // n: a multiple of 4
    {
        float s[4] = {};
        for (int i = 0; i < n; i += 4)
            for (int k = 0; k < 4; ++k) s[k] += a[i + k] * b[i + k];
        return (s[0] + s[1]) + (s[2] + s[3]);
    }
    static double bessel0(double x) noexcept
    {
        double sum = 1.0, t = 1.0;
        for (int k = 1; k < 30; ++k) { t *= 0.25 * x * x / (k * k); sum += t; }
        return sum;
    }

    // one sample at the low rate. During a block the partitions add up the spectrum of the
    // next one, a few of them per sample
    inline float tick(float x) noexcept
    {
        const float y = y_[w_];
        block_[S::B + w_] = x;
        const int parts = std::min(set_->parts(tank_), filled_);
        const int due = (parts * (w_ + 1) + S::B - 1) / S::B;
        for (; done_ < due; ++done_) accumulate(done_);
        if (++w_ == S::B) nextBlock();
        return y;
    }

    inline void accumulate(int p) noexcept
    {
        int k = newest_ + p;
        if (k >= maxParts_) k -= maxParts_;
        const float* hr = set_->re(tank_) + static_cast<size_t>(p) * S::kStride;
        const float* hi = set_->im(tank_) + static_cast<size_t>(p) * S::kStride;
        const float* xr = xr_.data() + static_cast<size_t>(k) * S::kStride;
        const float* xi = xi_.data() + static_cast<size_t>(k) * S::kStride;
        for (int i = 0; i < S::kStride; ++i) {
            accR_[i] += hr[i] * xr[i] - hi[i] * xi[i];
            accI_[i] += hr[i] * xi[i] + hi[i] * xr[i];
        }
    }

    void nextBlock() noexcept
    {
        w_ = done_ = 0;
        const auto& fft = FixedFft<S::N>::get();
        std::complex<float> x[S::N];
        for (int i = 0; i < S::K; ++i) x[i] = { accR_[i], accI_[i] };
        for (int i = S::K; i < S::N; ++i) x[i] = std::conj(x[S::N - i]);
        fft.run(x, true);
        for (int i = 0; i < S::B; ++i) y_[i] = x[S::B + i].real();
        for (int i = 0; i < S::kStride; ++i) accR_[i] = accI_[i] = 0.0f;

        for (int i = 0; i < S::N; ++i) x[i] = block_[i];
        fft.run(x, false);
        if (--newest_ < 0) newest_ = maxParts_ - 1;
        float* xr = xr_.data() + static_cast<size_t>(newest_) * S::kStride;
        float* xi = xi_.data() + static_cast<size_t>(newest_) * S::kStride;
        for (int i = 0; i < S::K; ++i) { xr[i] = x[i].real(); xi[i] = x[i].imag(); }
        if (filled_ < maxParts_) ++filled_;
        for (int i = 0; i < S::B; ++i) block_[i] = block_[S::B + i];

        // the block that is played now still comes from the old tank, the next one from the new
        if (wait_ > 0) {
            if (--wait_ == 0) mute_.setTarget(1.0, muteLen_);
        } else if (mute_.target == 0.0 && mute_.value == 0.0) {
            tank_ = want_;   // may be the old one again by now
            wait_ = 1;
        }
    }

    double fs_ = 48000.0;
    Biquad outHp_;
    int factor_ = 4;
    std::vector<float> fir_, in_;
    int inPos_ = 0, phase_ = 0;
    float low_[2 * kTaps] = {};
    int lowPos_ = 0;

    const SpringTankSet* set_ = nullptr;
    int tank_ = 0, want_ = 0, wait_ = 0;
    Ramp mute_;
    int muteLen_ = 480;
    std::vector<float> xr_, xi_;   // spectra of the past input blocks, a ring
    int maxParts_ = 0, newest_ = 0, filled_ = 0;
    float block_[S::N] = {}, y_[S::B] = {};
    alignas(16) float accR_[S::kStride] = {}, accI_[S::kStride] = {};
    int w_ = 0, done_ = 0;
};

} // namespace bf
