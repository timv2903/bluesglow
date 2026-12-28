// Bluesglow – zero-latency convolution for user cabinet impulse responses
//
// Partitioned convolution without latency: the first kIrBlock taps run as a
// direct-form FIR (sample by sample), the rest as uniformly partitioned
// overlap-save FFT convolution (frequency-domain delay line). The tail
// partitions are delayed by at least one block, so their output is always
// ready in time. IRs up to kIrMaxSeconds (1 s) at any sample rate.
//
// A new IR is prepared in a second slot from a non-audio thread (all memory is
// allocated there) and switched in by the audio thread (try-lock, never
// blocks) while the output is faded out, so loading never clicks or glitches.
#pragma once

#include <atomic>
#include <cmath>
#include <complex>
#include <mutex>
#include <vector>

namespace bf {

constexpr double kIrMaxSeconds = 1.0;
constexpr int kIrBlock = 128;                 // head length = partition size
inline int irMaxTaps(double fs) noexcept { return static_cast<int>(fs * kIrMaxSeconds); }

// ---------------------------------------------------------------------------
// radix-2 complex FFT of a fixed size (tables built once), real and imaginary parts apart
// so that the compiler can work on several bins at a time
template <int N>
class FixedFft {
public:
    using cf = std::complex<float>;
    FixedFft()
    {
        int bits = 0;
        while ((1 << bits) < N) ++bits;
        for (int i = 0; i < N; ++i) {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev_[i] = r;
        }
        // twiddle factors of the stage with butterflies `half` apart: at half .. 2 half - 1
        for (int half = 1; half < N; half <<= 1)
            for (int k = 0; k < half; ++k) {
                const double a = -2.0 * 3.141592653589793 * (k * (N / (2 * half))) / N;
                twRe_[half + k] = static_cast<float>(std::cos(a));
                twIm_[half + k] = static_cast<float>(std::sin(a));
            }
    }
    // in: inRe, inIm; out: re, im (other arrays). Inverse without the 1/N scaling
    template <bool inverse>
    void run(const float* __restrict inRe, const float* __restrict inIm, float* __restrict re, float* __restrict im) const noexcept
    {
        // the first two stages: factors 1 and -j (inverse: j)
        for (int s = 0; s < N; s += 4) {
            const int *r = rev_ + s;
            const float ar = inRe[r[0]] + inRe[r[1]], br = inRe[r[0]] - inRe[r[1]], cr = inRe[r[2]] + inRe[r[3]], dr = inRe[r[2]] - inRe[r[3]];
            const float ai = inIm[r[0]] + inIm[r[1]], bi = inIm[r[0]] - inIm[r[1]], ci = inIm[r[2]] + inIm[r[3]], di = inIm[r[2]] - inIm[r[3]];
            const float tr = inverse ? -di : di, ti = inverse ? dr : -dr;
            re[s] = ar + cr; re[s + 1] = br + tr; re[s + 2] = ar - cr; re[s + 3] = br - tr;
            im[s] = ai + ci; im[s + 1] = bi + ti; im[s + 2] = ai - ci; im[s + 3] = bi - ti;
        }
        stages<4, inverse>(re, im);
    }
    void run(cf* x, bool inverse) const noexcept   // in place
    {
        float ar[N], ai[N], br[N], bi[N];
        for (int i = 0; i < N; ++i) { ar[i] = x[i].real(); ai[i] = x[i].imag(); }
        if (inverse) run<true>(ar, ai, br, bi); else run<false>(ar, ai, br, bi);
        for (int i = 0; i < N; ++i) x[i] = cf(br[i], bi[i]);
    }
    static const FixedFft& get() { static const FixedFft f; return f; }

private:
    template <int half, bool inverse>
    void stages(float* __restrict re, float* __restrict im) const noexcept
    {
        if constexpr (half < N) {
            const float *__restrict c = twRe_ + half, *__restrict d = twIm_ + half;
            for (int s = 0; s < N; s += 2 * half)
                for (int g = s; g < s + half; g += 4) {
                    float tr[4], ti[4];   // four at a time
                    const float *kc = c + (g - s), *kd = d + (g - s);
                    for (int l = 0; l < 4; ++l) {
                        const float x = re[g + half + l], y = im[g + half + l], w = inverse ? -kd[l] : kd[l];
                        tr[l] = x * kc[l] - y * w;
                        ti[l] = x * w + y * kc[l];
                    }
                    for (int l = 0; l < 4; ++l) re[g + half + l] = re[g + l] - tr[l];
                    for (int l = 0; l < 4; ++l) im[g + half + l] = im[g + l] - ti[l];
                    for (int l = 0; l < 4; ++l) re[g + l] += tr[l];
                    for (int l = 0; l < 4; ++l) im[g + l] += ti[l];
                }
            stages<2 * half, inverse>(re, im);
        }
    }

    static_assert(N >= 8 && (N & (N - 1)) == 0, "a power of two");
    int rev_[N];
    float twRe_[N], twIm_[N];
};

// ---------------------------------------------------------------------------
class IrConvolver {
public:
    static constexpr int B = kIrBlock, N = 2 * kIrBlock, K = kIrBlock + 1;   // K: bins 0..B
    using cf = std::complex<float>;

    IrConvolver() { FixedFft<N>::get(); }

    // non-audio thread: install a new IR (len 0 = remove). It becomes active with flip().
    void install(const float* h, int len)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Slot& s = slot_[1 - active_];
        if (len < 0) len = 0;
        s.len = len;
        // head, stored reversed so the direct part is a forward dot product
        for (int i = 0; i < B; ++i) s.head[i] = 0.0f;
        const int nh = len < B ? len : B;
        for (int i = 0; i < nh; ++i) s.head[B - 1 - i] = h[i];
        // tail partitions: spectra of [h_k, 0 .. 0]
        s.parts = len > B ? (len - B + B - 1) / B : 0;
        s.H.assign(static_cast<size_t>(s.parts) * K, cf());
        s.fdl.assign(static_cast<size_t>(s.parts) * K, cf());
        cf buf[N];
        for (int k = 0; k < s.parts; ++k) {
            for (int i = 0; i < N; ++i) buf[i] = cf();
            for (int i = 0; i < B; ++i) {
                const int t = (k + 1) * B + i;
                if (t < len) buf[i] = cf(h[t] / static_cast<float>(N), 0.0f);   // 1/N of the inverse FFT
            }
            FixedFft<N>::get().run(buf, false);
            for (int b = 0; b < K; ++b) s.H[static_cast<size_t>(k) * K + b] = buf[b];
        }
        pending_.store(true, std::memory_order_release);
    }

    bool pending() const noexcept { return pending_.load(std::memory_order_acquire); }

    // audio thread, while the output is silent. false: try again on the next block.
    bool flip() noexcept
    {
        if (!mutex_.try_lock())
            return false;
        active_ = 1 - active_;
        pending_.store(false, std::memory_order_release);
        mutex_.unlock();
        clear();
        return true;
    }

    void clear() noexcept
    {
        for (float& v : hist_) v = 0.0f;
        for (float& v : xin_) v = 0.0f;
        for (float& v : tail_) v = 0.0f;
        Slot& s = slot_[active_];
        for (cf& v : s.fdl) v = cf();
        for (cf& v : acc_) v = cf();
        w_ = pos_ = fdlPos_ = done_ = 0;
    }

    bool hasIr() const noexcept { return slot_[active_].len > 0; }

    inline double process(double x) noexcept
    {
        Slot& s = slot_[active_];
        if (s.len == 0)
            return x;
        const float xf = static_cast<float>(x);
        // direct head
        hist_[w_] = xf;
        hist_[w_ + B] = xf;
        const float* a = s.head;
        const float* b = hist_ + w_ + 1;
        float s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;
        for (int i = 0; i < B; i += 8) {
            s0 += a[i] * b[i];         s1 += a[i + 1] * b[i + 1];
            s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3];
            s4 += a[i + 4] * b[i + 4]; s5 += a[i + 5] * b[i + 5];
            s6 += a[i + 6] * b[i + 6]; s7 += a[i + 7] * b[i + 7];
        }
        if (++w_ >= B) w_ = 0;
        float y = ((s0 + s1) + (s2 + s3)) + ((s4 + s5) + (s6 + s7));
        if (s.parts == 0)
            return static_cast<double>(y);

        // partitioned tail
        y += tail_[pos_];
        xin_[B + pos_] = xf;
        ++pos_;
        // the older partitions (k >= 1) only need spectra that already exist:
        // they are summed a few per sample during the block, so the work at
        // the block end stays small and the CPU load is even
        const int due = static_cast<int>((static_cast<long long>(pos_) * (s.parts - 1)) / B);
        if (due > done_) {
            macParts(s, done_ + 1, due + 1);
            done_ = due;
        }
        if (pos_ == B) {
            pos_ = 0;
            blockTail(s);
        }
        return static_cast<double>(y);
    }

private:
    struct Slot {
        alignas(32) float head[kIrBlock] {};
        std::vector<cf> H, fdl;
        int parts = 0, len = 0;
    };

    // acc_ += X_(n-k) H_k for k in [k0, k1); X_(n-1) is the newest spectrum
    // in the delay line while block n is collected
    void macParts(const Slot& s, int k0, int k1) noexcept
    {
        float* acc = reinterpret_cast<float*>(acc_);
        for (int k = k0; k < k1; ++k) {
            int slot = fdlPos_ + k - 1;
            if (slot >= s.parts) slot -= s.parts;
            const float* X = reinterpret_cast<const float*>(&s.fdl[static_cast<size_t>(slot) * K]);
            const float* H = reinterpret_cast<const float*>(&s.H[static_cast<size_t>(k) * K]);
            for (int b = 0; b < 2 * K; b += 2) {
                acc[b] += X[b] * H[b] - X[b + 1] * H[b + 1];
                acc[b + 1] += X[b] * H[b + 1] + X[b + 1] * H[b];
            }
        }
    }

    // one input block is complete: its spectrum enters the delay line and,
    // with the partitions summed during the block, gives the tail output of
    // the next block
    void blockTail(Slot& s) noexcept
    {
        if (done_ < s.parts - 1)   // (never: the block end has due = parts - 1)
            macParts(s, done_ + 1, s.parts);
        const FixedFft<N>& fft = FixedFft<N>::get();
        cf buf[N];
        for (int i = 0; i < N; ++i) buf[i] = cf(xin_[i], 0.0f);
        fft.run(buf, false);
        // newest spectrum first; the slot it takes held X_(n-parts), no longer needed
        fdlPos_ = fdlPos_ == 0 ? s.parts - 1 : fdlPos_ - 1;
        cf* newest = &s.fdl[static_cast<size_t>(fdlPos_) * K];
        for (int b = 0; b < K; ++b) newest[b] = buf[b];
        const cf* H0 = &s.H[0];
        for (int b = 0; b < K; ++b) acc_[b] += newest[b] * H0[b];
        // Hermitian spectrum back to the full size
        for (int b = 0; b < K; ++b) buf[b] = acc_[b];
        for (int b = K; b < N; ++b) buf[b] = std::conj(acc_[N - b]);
        fft.run(buf, true);
        for (int i = 0; i < B; ++i) tail_[i] = buf[B + i].real();   // overlap-save: last B samples
        for (int i = 0; i < B; ++i) xin_[i] = xin_[B + i];
        for (int b = 0; b < K; ++b) acc_[b] = cf();
        done_ = 0;
    }

    Slot slot_[2];
    alignas(32) float hist_[2 * kIrBlock + 8] {};
    float xin_[2 * kIrBlock] {};
    float tail_[kIrBlock] {};
    cf acc_[kIrBlock + 1] {};
    int active_ = 0;
    int w_ = 0, pos_ = 0, fdlPos_ = 0, done_ = 0;
    std::mutex mutex_;
    std::atomic<bool> pending_ { false };
};

} // namespace bf
