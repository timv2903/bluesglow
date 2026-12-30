// Bluesglow – speaker cabinet with one or two microphones in front of it
//
// The loudspeaker and what a microphone hears of it are calculated from physics
// (SpeakerMics.hpp, CabinetResponse.hpp). Here that is mixed:
//   * mic type, position (centre of the cone .. edge) and distance (close .. far,
//     where the early reflections of the room fade in and make it wider)
//   * body: how full the bass is
//   * level and pan
//   * the room microphones further away get their sound from here as well (RoomMics.hpp)
// Two microphones hear the speaker at the same time whatever their distance, as
// if their tracks had been aligned: they add up instead of cancelling each other.
// The second one does not make it louder (see setMix()).
// "User IR" convolves with your own impulse response instead (zero latency,
// see IrConvolver.hpp); the microphone is part of such an IR, only the distance
// of the first one still adds the room. Without a loaded IR it sounds like the 1x12.
#pragma once

#include "Filters.hpp"
#include "IrConvolver.hpp"
#include "Params.hpp"
#include "RoomResponse.hpp"
#include "SpeakerMics.hpp"

namespace bf {

class Cabinet {
public:
    enum Type { kOff = 0, k1x12 = 1, k2x12 = 2, k4x10 = 3, k1x12Closed = 4, kUser = kCabUserIr, k2x12Oval = 6, k4x12Closed = 7, k1x15 = 8, kNumTypes = 9 };
    enum Mic { kDynamic = kMicDynamic, kRibbon = kMicRibbon, kCondenser = kMicCondenser, kNumMics = kNumMicTypes };

    void prepare(double fs)
    {
        fs_ = fs;
        room_.allocate(static_cast<size_t>(0.040 * fs) + 4);
        roomR_.allocate(static_cast<size_t>(0.040 * fs) + 4);
        roomLength_ = static_cast<int>(0.036 * fs);
        roomLp_.setLowpass(fs, 4500.0);
        roomHp_.setHighpass(fs, 160.0);
        roomLpR_ = roomLp_;
        roomHpR_ = roomHp_;
        static constexpr double tapsL[kTaps] = { 3.1, 7.3, 11.9, 17.3, 23.0, 31.0 };
        static constexpr double tapsR[kTaps] = { 4.3, 8.9, 13.1, 19.7, 26.5, 34.0 };
        for (int i = 0; i < kTaps; ++i) {
            tapL_[i] = static_cast<size_t>(tapsL[i] * 0.001 * fs);
            tapR_[i] = static_cast<size_t>(tapsR[i] * 0.001 * fs);
            tapGain_[i] = (i & 1 ? -1.0 : 1.0) * std::pow(0.72, i);
        }
        glideK_ = 1.0 - std::exp(-1.0 / (0.020 * fs));
        type_ = -1;
        now_ = to_ = Mix();
        speaker_.prepare(fs);
        setType(k1x12);
        for (int k = 0; k < 2; ++k) setMic(k, kDynamic, 0.3, 0.2);
        setMix(1.0, 0.0, 0.0, 0.0);
        bodyAt_ = -1.0;
        setBody(1.0);
        snapMic();
    }

    void reset() noexcept
    {
        roomLp_.reset(); roomHp_.reset();
        room_.clear();
        roomLpR_.reset(); roomHpR_.reset();
        roomR_.clear();
        roomRings_ = 0;
        speaker_.reset();
        body_.reset();
        ir_.clear();
    }

    IrConvolver& ir() noexcept { return ir_; }

    void setType(int type, bool as131 = false) noexcept
    {
        if (type == type_ && as131 == as131_)
            return;
        type_ = type;
        as131_ = as131;
        if (type != kOff) speaker_.setCabinet(responses(type));
        speaker_.reset();
    }

    // microphone k (0, 1): position 0 (centre) .. 1 (edge), distance 0 (close) .. 1 (far). A different
    // type only while it is not heard: output faded out, or micSilent()
    void setMic(int k, int type, double position, double distance) noexcept
    {
        micType_[k] = type;
        distance_[k] = distance;
        speaker_.setMic(k, type, position, distance);
        setTargets();
    }
    // levels as gains (second 0: off), pan -1 .. +1
    void setMix(double level1, double pan1, double level2, double pan2) noexcept
    {
        level_[0] = level1; pan_[0] = pan1;
        level_[1] = level2; pan_[1] = pan2;
        setTargets();
    }
    // bass of the calculated speaker: 0 lean .. 1 full. glide: samples until it arrives there
    void setBody(double body, int glide = 0) noexcept
    {
        if (std::fabs(body - bodyAt_) < 1e-4) return;
        bodyAt_ = body;
        Biquad b;
        b.setLowShelf(fs_, CabinetResponses::kBodyHz, CabinetResponses::kBodyQ, -CabinetResponses::kBodyDb * (1.0 - body));
        body_.glideTo(b, glide);
    }
    bool micSilent(int k) const noexcept { return !heard(k); }
    int micType(int k) const noexcept { return micType_[k]; }

    // all levels at their targets at once (after a reset)
    void snapMic() noexcept { now_ = to_; hearing(); }

    // mono in, stereo out
    inline void process(double x, double& outL, double& outR) noexcept
    {
        if (type_ == kOff) {
            outL = outR = x;
            return;
        }
        for (int k = 0; k < kMix; ++k) now_.g[k] += glideK_ * (to_.g[k] - now_.g[k]);
        if (type_ == kUser && ir_.hasIr()) userIr(x, outL, outR);
        else calculated(x, outL, outR);
    }

    // for the room microphones (RoomMics.hpp): the room of this cabinet (-1: none), what it hears
    // of the last sample, and how loud the microphones at the speaker are, as a gain
    int room() const noexcept
    {
        if (type_ == kOff) return -1;
        return type_ == kUser && ir_.hasIr() ? RoomResponses::kUser : responses(type_);
    }
    double toRoom() const noexcept { return toRoom_; }
    double loudness() const noexcept
    {
        const int r = room();
        if (r < 0) return 0.0;
        return r >= RoomResponses::kUser ? 1.0 : std::fmax(level_[0], level_[1]) * dbToGain(CabinetResponses::design(r).level);
    }

private:
    static constexpr int kTaps = 6;
    int responses(int type) const noexcept
    {
        return CabinetResponses::set(type == kUser ? 0 : type - (type < kUser ? k1x12 : k1x12 + 1), as131_);
    }
    bool as131_ = false;   // test build of 13.2: the cabinet as in 13.1

    // the IR contains speaker, cabinet and microphone; the room reflects its sound
    inline void userIr(double x, double& outL, double& outR) noexcept
    {
        x = toRoom_ = ir_.process(x);
        speakerStale_ = true;
        room_.push(roomHp_.process(roomLp_.process(x)));
        const double g = now_.g[kIrRoom];
        double l = 0.0, r = 0.0;
        if (g > 5e-5) {
            for (int i = 0; i < kTaps; ++i) {
                l += tapGain_[i] * room_.tap(tapL_[i]);
                r += tapGain_[i] * room_.tap(tapR_[i]);
            }
        }
        outL = now_.g[kIrDirect] * x + g * l;
        outR = now_.g[kIrDirect] * x + g * r;
    }
    // the microphones hear the calculated speaker; the room reflects what they hear
    inline void calculated(double x, double& outL, double& outR) noexcept
    {
        if (speakerStale_) { speaker_.reset(); body_.reset(); speakerStale_ = false; }   // a user IR played in between
        double m[2];
        speaker_.process(toRoom_ = body_.process(x), m);
        const double* g = now_.g;
        outL = g[0] * m[0] + g[2] * m[1];
        outR = g[1] * m[0] + g[3] * m[1];
        const bool on = g[kRoom1L] + g[kRoom1R] + g[kRoom2L] + g[kRoom2R] > 1e-4;
        if (on) roomRings_ = roomLength_;
        else if (roomRings_ == 0) return;
        else --roomRings_;
        room_.push(roomHp_.process(roomLp_.process(g[kRoom1L] * m[0] + g[kRoom2L] * m[1])));
        roomR_.push(roomHpR_.process(roomLpR_.process(g[kRoom1R] * m[0] + g[kRoom2R] * m[1])));
        for (int i = 0; i < kTaps; ++i) {
            outL += tapGain_[i] * room_.tap(tapL_[i]);
            outR += tapGain_[i] * roomR_.tap(tapR_[i]);
        }
    }

    // two gains per microphone (left, right), those of the user IR, then the room of the microphones
    enum { kIrDirect = 4, kIrRoom, kRoom1L, kRoom1R, kRoom2L, kRoom2R, kMix };
    struct Mix { double g[kMix] = {}; };

    static double direct(double distance) noexcept { return 1.0 - 0.35 * distance; }
    static double room(double distance) noexcept { return 0.55 * std::pow(distance, 1.3); }
    bool heard(int k) const noexcept
    {
        return now_.g[2 * k] + now_.g[2 * k + 1] + to_.g[2 * k] + to_.g[2 * k + 1] > 1e-5;
    }
    void setTargets() noexcept
    {
        double l[2], r[2];
        for (int k = 0; k < 2; ++k) {   // equal power, 1 in the middle
            const double a = 0.25 * kPi * (1.0 + clamp(pan_[k], -1.0, 1.0));
            l[k] = level_[k] * std::sqrt(2.0) * std::cos(a);
            r[k] = level_[k] * std::sqrt(2.0) * std::sin(a);
        }
        // as loud as the louder one of the two alone: a second microphone, or its
        // level, changes the tone, and what one hears of it is not just "louder"
        const double sumL = l[0] + l[1], sumR = r[0] + r[1];
        const double power = 0.5 * (sumL * sumL + sumR * sumR), most = std::fmax(level_[0], level_[1]);
        const double norm = power > 1e-12 ? most / std::sqrt(power) : 1.0;
        for (int k = 0; k < 2; ++k) {
            to_.g[2 * k] = norm * l[k] * direct(distance_[k]);
            to_.g[2 * k + 1] = norm * r[k] * direct(distance_[k]);
            to_.g[kRoom1L + 2 * k] = norm * l[k] * room(distance_[k]);
            to_.g[kRoom1R + 2 * k] = norm * r[k] * room(distance_[k]);
        }
        to_.g[kIrDirect] = direct(distance_[0]);
        to_.g[kIrRoom] = room(distance_[0]);
        hearing();
    }
    void hearing() noexcept
    {
        for (int k = 0; k < 2; ++k) speaker_.setHeard(k, heard(k));
    }

    double fs_ = 48000.0;
    int type_ = -1;
    double glideK_ = 0.001;
    int micType_[2] = {};
    double distance_[2] = { 0.2, 0.2 };
    double level_[2] = { 1.0, 0.0 }, pan_[2] = {};
    Mix now_, to_;
    OnePole roomLp_, roomHp_;
    DelayLine room_;
    bool speakerStale_ = false;   // a user IR played instead
    SpeakerMics speaker_;
    GlidingBiquad body_;
    double bodyAt_ = -1.0, toRoom_ = 0.0;
    OnePole roomLpR_, roomHpR_;
    DelayLine roomR_;
    int roomLength_ = 0, roomRings_ = 0;   // samples until the room is silent
    IrConvolver ir_;
    size_t tapL_[kTaps] {}, tapR_[kTaps] {};
    double tapGain_[kTaps] {};
};

static_assert(sizeof(kCabLabels) / sizeof(kCabLabels[0]) == Cabinet::kNumTypes, "cabinet labels out of sync");

} // namespace bf
