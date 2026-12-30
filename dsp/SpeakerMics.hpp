// Bluesglow – two microphones in front of the calculated loudspeaker
//
// Plays the impulse responses of CabinetResponse.hpp without latency: the first 64 samples as
// a direct FIR, the rest as a partitioned FFT convolution (overlap-save, blocks of 64). Both
// microphones hear the same speaker, so they share the spectra of the input and one inverse FFT.
//
// Between the places the responses were calculated for, the neighbours are blended. A
// microphone that moves gets a new response with every block and is crossfaded over that block.
// The blocks count from reset() on, so the sound does not depend on how the host splits its buffers.
#pragma once

#include "CabinetResponse.hpp"

namespace bf {

class SpeakerMics {
public:
    static constexpr int kMics = 2;

    // not on the audio thread (calculates the responses when the sample rate is new)
    void prepare(double fs)
    {
        set_ = &CabinetResponses::get(fs);
        parts_ = set_->parts();
        spectra_.assign(static_cast<size_t>(parts_) * 2 * kStride, 0.0f);
        for (Mic& m : mic_) for (auto& r : m.response) r.assign(static_cast<size_t>(set_->stride()), 0.0f);
        reset();
        for (Mic& m : mic_) { m.type = -1; m.heard = false; }
    }
    void reset() noexcept
    {
        std::fill(spectra_.begin(), spectra_.end(), 0.0f);
        for (float& v : history_) v = 0.0f;
        for (float& v : input_) v = 0.0f;
        for (Mic& m : mic_) {
            for (auto& t : m.tail) for (float& v : t) v = 0.0f;
            if (m.moves) land(m);
            if (m.heard && m.type >= 0 && !(m.at == m.to)) { m.at = m.to; blend(m, m.response[m.now]); }
        }
        pos_ = newest_ = 0;
    }

    // while the output is silent
    void setCabinet(int which) noexcept
    {
        if (which == cabinet_) return;
        cabinet_ = which;
        for (Mic& m : mic_) if (m.heard) place(m);
    }
    // another type only while this microphone is not heard
    void setMic(int k, int type, double position, double distance) noexcept
    {
        Mic& m = mic_[k];
        m.to = { std::min(1.0, std::max(0.0, position)), std::min(1.0, std::max(0.0, distance)) };
        if (type != m.type) { m.type = type; if (m.heard) place(m); }
    }

    // a microphone that is not heard costs nothing and is at its place at once when it is needed
    bool heard(int k) const noexcept { return mic_[k].heard; }
    void setHeard(int k, bool heard) noexcept
    {
        Mic& m = mic_[k];
        if (heard == m.heard) return;
        m.heard = heard;
        if (heard) place(m);
        else m.moves = false;
    }

    // out: microphone 1 and 2
    inline void process(double x, double* out) noexcept
    {
        const float in = static_cast<float>(x);
        history_[pos_] = history_[pos_ + B] = in;
        const float* past = history_ + pos_ + 1;
        for (int k = 0; k < kMics; ++k) {
            const Mic& m = mic_[k];
            if (!m.heard) { out[k] = 0.0; continue; }
            const float now = direct(m.response[m.now].data(), past) + m.tail[0][pos_];
            if (m.moves) {
                const float next = direct(m.response[1 - m.now].data(), past) + m.tail[1][pos_];
                out[k] = now + (next - now) * ((static_cast<float>(pos_) + 0.5f) * (1.0f / B));
            } else {
                out[k] = now;
            }
        }
        input_[B + pos_] = in;
        if (++pos_ == B) {
            pos_ = 0;
            nextBlock();
        }
    }

private:
    static constexpr int B = CabinetResponses::B, N = CabinetResponses::N, K = CabinetResponses::K, kStride = CabinetResponses::kStride;
    struct Place {
        double position, distance;
        bool operator==(const Place& o) const noexcept { return position == o.position && distance == o.distance; }
    };
    struct Mic {
        int type = -1, now = 0;        // now: which of the two responses is heard
        bool heard = false;
        Place at { 0.3, 0.2 }, to { 0.3, 0.2 };
        bool moves = false;            // in this block, from one response to the other
        std::vector<float> response[2];
        alignas(32) float tail[2][B] {};
    };

    static inline float direct(const float* h, const float* x) noexcept
    {
        float s[8] = {};
        for (int i = 0; i < B; i += 8)
            for (int l = 0; l < 8; ++l) s[l] += h[i + l] * x[i + l];
        return ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
    }

    void place(Mic& m) noexcept   // there at once
    {
        m.moves = false;
        m.at = m.to;
        if (m.type < 0) return;     // setMic() comes later
        blend(m, m.response[m.now]);
        tails(0);   // of the block we are in
    }
    void land(Mic& m) noexcept
    {
        m.now = 1 - m.now;
        m.moves = false;
    }
    // Weights of the n grid points around x (0 .. 1): a curve of third order through the four nearest
    // ones. A straight line between two would lose up to 4 dB of the treble halfway, because the phase
    // differs from one to the next. x = 1 is the point n - 1, 'behind' more follow after it
    struct Weights { int at[4]; float of[4]; int count; };
    static Weights weights(double x, int n, int behind = 0) noexcept
    {
        const double t = x * (n - 1);
        const int first = std::min(std::max(static_cast<int>(t) - 1, 0), n + behind - 4);
        Weights w {};
        for (int a = first; a < first + 4; ++a) {
            double v = 1.0;
            for (int b = first; b < first + 4; ++b)
                if (b != a) v *= (t - b) / (a - b);
            if (v != 0.0) { w.at[w.count] = a; w.of[w.count++] = static_cast<float>(v); }
        }
        return w;
    }
    // response at the place m.at
    void blend(const Mic& m, std::vector<float>& response) const noexcept
    {
        constexpr int kP = CabinetResponses::kPositions, kD = CabinetResponses::kDistances;
        const Weights p = weights(m.at.position, kP);
        const Weights d = weights(m.at.distance, kD, CabinetResponses::kRows - kD);
        std::fill(response.begin(), response.end(), 0.0f);
        float* o = response.data();
        for (int j = 0; j < d.count; ++j)
            for (int i = 0; i < p.count; ++i) {
                const float w = p.of[i] * d.of[j];
                const float* a = set_->data(cabinet_, m.type, p.at[i], d.at[j]);
                for (int n = 0, size = set_->stride(); n < size; ++n) o[n] += w * a[n];
            }
    }

    // B samples are complete: what they contribute to the next B, and where the microphones go
    void nextBlock() noexcept
    {
        alignas(32) float zero[N] = {}, re[N], im[N];
        FixedFft<N>::get().run<false>(input_, zero, re, im);
        newest_ = newest_ == 0 ? parts_ - 1 : newest_ - 1;
        float* s = &spectra_[static_cast<size_t>(newest_) * 2 * kStride];
        for (int k = 0; k < K; ++k) { s[k] = re[k]; s[kStride + k] = im[k]; }
        for (int i = 0; i < B; ++i) input_[i] = input_[B + i];

        bool moving = false;
        for (Mic& m : mic_) {
            if (m.moves) land(m);
            if (m.heard && m.type >= 0 && !(m.at == m.to)) {
                m.at = m.to;
                blend(m, m.response[1 - m.now]);
                m.moves = moving = true;
            }
        }
        tails(0);
        if (moving) tails(1);
    }
    // tails of both microphones: with the response heard now (0) or the next one (1)
    void tails(int which) noexcept
    {
        alignas(32) float sum[kMics][2 * kStride] = {};
        for (int k = 0; k < kMics; ++k) {
            const Mic& m = mic_[k];
            if (!m.heard || (which == 1 && !m.moves)) continue;
            const float* __restrict h = m.response[which == 0 ? m.now : 1 - m.now].data() + B;
            float *__restrict re = sum[k], *__restrict im = sum[k] + kStride;
            for (int p = 0; p < parts_; ++p, h += 2 * kStride) {
                int at = newest_ + p;
                if (at >= parts_) at -= parts_;
                const float* __restrict s = &spectra_[static_cast<size_t>(at) * 2 * kStride];
                for (int i = 0; i < kStride; ++i) {
                    re[i] += s[i] * h[i] - s[kStride + i] * h[kStride + i];
                    im[i] += s[i] * h[kStride + i] + s[kStride + i] * h[i];
                }
            }
        }
        // two real signals in one transform: the first plus j times the second
        alignas(32) float yr[N], yi[N], re[N], im[N];
        const float *a = sum[0], *b = sum[1];
        for (int k = 0; k < K; ++k) { yr[k] = a[k] - b[kStride + k]; yi[k] = a[kStride + k] + b[k]; }
        for (int k = 1; k < B; ++k) { yr[N - k] = a[k] + b[kStride + k]; yi[N - k] = b[k] - a[kStride + k]; }
        FixedFft<N>::get().run<true>(yr, yi, re, im);
        for (int i = 0; i < B; ++i) { mic_[0].tail[which][i] = re[B + i]; mic_[1].tail[which][i] = im[B + i]; }
    }

    const CabinetResponses* set_ = nullptr;
    int cabinet_ = 0, parts_ = 0;
    int pos_ = 0, newest_ = 0;
    Mic mic_[kMics];
    std::vector<float> spectra_;   // of the last blocks, [parts][re, im]
    alignas(32) float history_[2 * B + 8] {};
    float input_[N] {};
};

} // namespace bf
