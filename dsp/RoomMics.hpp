// Bluesglow – two room microphones: plays the responses of RoomResponse.hpp
//
// The sound needs a few milliseconds to get to these microphones, and that time is enough to
// calculate a convolution in blocks without adding any latency:
//   * lags of 128 .. 1023 samples in blocks of 64, each one ready 64 samples before it is needed
//   * everything later in blocks of 512. Their work is spread evenly over the eight small blocks
//     of the next 512 samples, so that no audio buffer has to carry much of it
//
// The blocks count from reset() on, so the sound does not depend on how the host splits its buffers.
#pragma once

#include "RoomResponse.hpp"

namespace bf {

class RoomMics {
public:
    // not on the audio thread (calculates the responses when the sample rate is new)
    void prepare(double fs)
    {
        set_ = &RoomResponses::get(fs);
        farMost_ = set_->farParts();
        farSpectra_.assign(static_cast<size_t>(farMost_) * 2 * kFarStride, 0.0f);
        startLength_ = static_cast<int>(0.010 * fs);
        response_ = &set_->response(0, kRoomMedium);
        reset();
    }
    void reset() noexcept
    {
        for (float& v : nearInput_) v = 0.0f;
        for (float& v : farInput_) v = 0.0f;
        for (auto& t : near_) for (auto& s : t) for (float& v : s) v = 0.0f;
        for (auto& t : far_) for (auto& s : t) for (float& v : s) v = 0.0f;
        nearFilled_ = farFilled_ = 0;   // older spectra are not used
        nearNewest_ = farNewest_ = 0;
        pos_ = farPos_ = 0;
        nearNow_ = farNow_ = 0;
        farHeard_ = farNext_ = 1.0f;
        nearGain_.snap(1.0);
        nearBlocks_ = farBlocks_ = 0;
        started_ = 0;
    }

    // cab: index as in RoomResponses. While the output is silent or before start()
    void setRoom(int cab, int size) noexcept
    {
        const RoomResponses::Response* r = &set_->response(cab, size);
        if (r == response_) return;
        response_ = r;
        // the past of the input stays. The two halves in the making belong to the old room
        for (auto& t : near_) for (auto& s : t) for (float& v : s) v = 0.0f;
        nearGain_.snap(0.0);
        farHeard_ = farNext_ = 0.0f;
        nearBlocks_ = farBlocks_ = 2;
    }

    // mono in, stereo out
    inline void process(double x, double& left, double& right) noexcept
    {
        if (started_ < startLength_) x *= static_cast<double>(started_++) / startLength_;   // no edge where it starts
        const float in = static_cast<float>(x);
        nearInput_[B + pos_] = in;
        farInput_[F + farPos_] = in;
        const float gain = farHeard_ + (farNext_ - farHeard_) * (static_cast<float>(farPos_) * (1.0f / F));
        const double close = nearGain_.next();
        left = close * near_[nearNow_][0][pos_] + gain * far_[farNow_][0][farPos_];
        right = close * near_[nearNow_][1][pos_] + gain * far_[farNow_][1][farPos_];
        ++farPos_;
        if (++pos_ == B) {
            pos_ = 0;
            nearBlock();
            farBlock();
        }
    }

private:
    static constexpr int B = RoomResponses::kNear, F = RoomResponses::kFar;
    static constexpr int kNearParts = RoomResponses::kNearParts;
    static constexpr int kNearStride = RoomResponses::kNearStride, kFarStride = RoomResponses::kFarStride;
    static constexpr int kSteps = F / B;   // small blocks per large one

    // sum of the products of spectra and response, parts from .. to - 1, for both microphones
    static void multiply(const float* spectra, int parts, int newest, const float* left, const float* right, int from, int to,
                         int stride, float* __restrict sumL, float* __restrict sumR) noexcept
    {
        for (int p = from; p < to; ++p) {
            int at = newest + p;
            if (at >= parts) at -= parts;
            const float *__restrict sr = spectra + static_cast<size_t>(at) * 2 * static_cast<size_t>(stride), *__restrict si = sr + stride;
            const float *__restrict lr = left + static_cast<size_t>(p) * 2 * static_cast<size_t>(stride), *__restrict li = lr + stride;
            const float *__restrict rr = right + static_cast<size_t>(p) * 2 * static_cast<size_t>(stride), *__restrict ri = rr + stride;
            float *__restrict lre = sumL, *__restrict lim = sumL + stride, *__restrict rre = sumR, *__restrict rim = sumR + stride;
            for (int k = 0; k < stride; ++k) {
                lre[k] += sr[k] * lr[k] - si[k] * li[k];
                lim[k] += sr[k] * li[k] + si[k] * lr[k];
                rre[k] += sr[k] * rr[k] - si[k] * ri[k];
                rim[k] += sr[k] * ri[k] + si[k] * rr[k];
            }
        }
    }
    template <int M>
    static void forward(const float* input, float* spectrum, int stride) noexcept
    {
        alignas(32) float zero[2 * M] = {}, re[2 * M], im[2 * M];
        FixedFft<2 * M>::get().template run<false>(input, zero, re, im);
        for (int k = 0; k <= M; ++k) { spectrum[k] = re[k]; spectrum[stride + k] = im[k]; }
    }
    template <int M>
    static void inverse(const float* a, const float* b, int stride, float* left, float* right) noexcept
    {
        // two real signals in one transform: the first plus j times the second
        alignas(32) float yr[2 * M], yi[2 * M], re[2 * M], im[2 * M];
        for (int k = 0; k <= M; ++k) { yr[k] = a[k] - b[stride + k]; yi[k] = a[stride + k] + b[k]; }
        for (int k = 1; k < M; ++k) { yr[2 * M - k] = a[k] + b[stride + k]; yi[2 * M - k] = b[k] - a[stride + k]; }
        FixedFft<2 * M>::get().template run<true>(yr, yi, re, im);
        for (int i = 0; i < M; ++i) { left[i] = re[M + i]; right[i] = im[M + i]; }
    }

    void nearBlock() noexcept
    {
        nearNow_ = 1 - nearNow_;   // calculated one block ago
        if (nearBlocks_ > 0 && --nearBlocks_ == 0) nearGain_.setTarget(1.0, F);   // the new room fades in
        nearNewest_ = nearNewest_ == 0 ? kNearParts - 1 : nearNewest_ - 1;
        if (nearFilled_ < kNearParts) ++nearFilled_;
        forward<B>(nearInput_, nearSpectra_ + nearNewest_ * 2 * kNearStride, kNearStride);
        for (int i = 0; i < B; ++i) nearInput_[i] = nearInput_[B + i];
        alignas(32) float sum[2][2 * kNearStride] = {};
        multiply(nearSpectra_, kNearParts, nearNewest_, response_->nearPart(0), response_->nearPart(1), 0, nearFilled_, kNearStride, sum[0], sum[1]);
        inverse<B>(sum[0], sum[1], kNearStride, near_[1 - nearNow_][0], near_[1 - nearNow_][1]);
    }
    // one eighth of the work of a large block
    void farBlock() noexcept
    {
        if (farPos_ == F) {
            farPos_ = 0;
            farNow_ = 1 - farNow_;
            farHeard_ = farNext_;
            if (farBlocks_ > 0 && --farBlocks_ == 0) farNext_ = 1.0f;
            for (int i = 0; i < F; ++i) { farWork_[i] = farInput_[i]; farWork_[F + i] = farInput_[i] = farInput_[F + i]; }
            farNewest_ = farNewest_ == 0 ? farMost_ - 1 : farNewest_ - 1;
            if (farFilled_ < farMost_) ++farFilled_;
            forward<F>(farWork_, &farSpectra_[static_cast<size_t>(farNewest_) * 2 * kFarStride], kFarStride);
            for (auto& s : farSum_) for (float& v : s) v = 0.0f;
            farStep_ = 0;
            return;
        }
        if (farFilled_ == 0) return;
        const int parts = std::min(farFilled_, response_->farParts);
        ++farStep_;
        if (farStep_ < kSteps - 1)
            multiply(farSpectra_.data(), farMost_, farNewest_, response_->farPart(0), response_->farPart(1),
                     parts * (farStep_ - 1) / (kSteps - 2), parts * farStep_ / (kSteps - 2), kFarStride, farSum_[0], farSum_[1]);
        else
            inverse<F>(farSum_[0], farSum_[1], kFarStride, far_[1 - farNow_][0], far_[1 - farNow_][1]);
    }

    const RoomResponses* set_ = nullptr;
    const RoomResponses::Response* response_ = nullptr;
    int pos_ = 0, farPos_ = 0;
    int nearNow_ = 0, farNow_ = 0;                          // which half is heard
    int nearNewest_ = 0, nearFilled_ = 0, farNewest_ = 0, farFilled_ = 0, farMost_ = 1, farStep_ = 0;
    int nearBlocks_ = 0, farBlocks_ = 0;                    // until all of near_ and far_ belongs to the new room
    Ramp nearGain_;
    float farHeard_ = 1.0f, farNext_ = 1.0f;
    int started_ = 0, startLength_ = 1;
    alignas(32) float near_[2][2][B] {}, far_[2][2][F] {};  // [half][microphone]
    alignas(32) float nearInput_[2 * B] {}, farInput_[2 * F] {}, farWork_[2 * F] {};
    alignas(32) float nearSpectra_[kNearParts * 2 * kNearStride] {}, farSum_[2][2 * kFarStride] {};
    std::vector<float> farSpectra_;                         // [part][re, im]
};

} // namespace bf
