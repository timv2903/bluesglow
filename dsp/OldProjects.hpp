// Bluesglow – settings of projects and presets from older versions
//
// Twice the knobs got other scales, because they turned differently from those of the originals:
//   1  up to 8.1
//   2  9.0 to 12.x: Blackface, Tweed, Gold and Brit have the gain of the originals, the Gold its tone stack
//   3  from 13.0 on: every pot opens as the real one does (Knobs.hpp). Tremolo, spring reverb and MIDDLE of the
//      Blackface follow the drawings. BOOST of the Pure Boost is a volume pot, MIX of the Bucket Echo that of the
//      original. The BB voice of the Green Screamer is a pedal of its own: the Velvet Breaker takes its place
// The settings themselves say which scales they are on. The engine turns old ones into those of today as they come, so
// that a project sounds as before. The window does it once for good when it opens: what one sees is what one hears.
#pragma once

#include "BucketEcho.hpp"
#include "Knobs.hpp"
#include "Params.hpp"
#include "PedalOrder.hpp"
#include "PureBoost.hpp"
#include "circuit/OptoTremolo.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace bf {

constexpr int kScalesNow = 3;

// Written in two parameters without a control. Projects up to 6.3 only know the first one
inline int scalesOf(const AmpParams& p) noexcept
{
    if (p[kLegacyEngine] < 1.5f || p[kLegacyCircuit] < 1.5f) return 1;
    return p[kLegacyCircuit] < 2.5f ? 2 : 3;
}
inline bool onOldScales(const AmpParams& p) noexcept { return scalesOf(p) < kScalesNow; }
inline void setScales(AmpParams& p, int scales) noexcept
{
    p[kLegacyEngine] = scales < 2 ? 1.0f : 2.0f;
    p[kLegacyCircuit] = static_cast<float>(scales);
}

// how the knobs turned from 9.0 to 12.x: smooth exponential curves, 0 for a linear one
namespace scales2 {

struct Curves { double volume, treble, middle, bass; };
inline const Curves& curves(int model) noexcept
{
    static constexpr Curves kCurves[kNumAmps] = {
        { 3.8, 2.0, 1.5, 3.5 }, { 2.8, 2.0, 1.5, 3.5 }, { 3.5, 0.0, 3.5, 3.5 }, { 2.6, 2.0, 1.5, 3.5 },
        { 3.8, 2.0, 1.5, 3.5 }, { 3.8, 2.0, 1.5, 3.5 }, { 2.0, 2.0, 1.5, 3.5 }, { 3.8, 2.0, 0.0, 2.2 },
    };
    return kCurves[model];
}
inline double share(double x, double k) noexcept { return k > 0.0 ? audioTaper(x, k) : x; }
inline double master(double x, int model) noexcept { return hasMaster(model) ? audioTaper(x, 3.0) : masterShare(x, model); }
inline double tremoloHz(double x) noexcept { return 1.5 + 8.0 * x; }
// gain with the lamp fully lit
inline double tremoloGain(double x) noexcept
{
    const double light = std::pow(x, 3.5), r = 1.0 / (1e-7 + std::pow(light, 0.8) / 8e3);
    return r / (r + 82e3) * (1.0 + 82e3 * 1e-7);
}

} // namespace scales2

namespace scales {

// where f, which rises (or falls) all the way, is y. Its ends if it does not get there
template <class F>
inline double inverse(const F& f, double y) noexcept
{
    const bool rises = f(1.0) > f(0.0);
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 30; ++i) {
        const double x = 0.5 * (lo + hi);
        ((f(x) < y) == rises ? lo : hi) = x;
    }
    return hi < 1e-6 ? 0.0 : (lo > 1.0 - 1e-6 ? 1.0 : 0.5 * (lo + hi));
}

// The GAIN with which an amp distorts as much as that of 8.1 did with this one: 5 there is about 8 on the scales of
// 9.0. The factors are fitted to the input at which the presets reach 10 % distortion; what is left is a
// few tenths on the knob. From 8 or so on the old amps had more than the originals can give
inline double matchedGain(int model, double gain, double master) noexcept
{
    if (model >= 4) return gain;   // these have not changed
    if (model == 2) {
        // the clean channel stays the clean channel: the original has less gain there, too
        constexpr double kOld[] = { 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.5, 6.0, 7.0, 8.0, 8.6 };
        constexpr double kNew[] = { 0.0, 2.0, 3.3, 4.4, 4.8, 5.0, 5.9, 6.5, 7.8, 9.2, 10.0 };
        constexpr int kPoints = sizeof kOld / sizeof kOld[0];
        int i = 1;
        while (i < kPoints - 1 && gain > kOld[i]) ++i;
        return kNew[i - 1] + (kNew[i] - kNew[i - 1]) * std::min((gain - kOld[i - 1]) / (kOld[i] - kOld[i - 1]), 1.0);
    }
    const double k = scales2::curves(model).volume, m = std::max(0.01, 0.1 * master);
    const double ratio = (model == 0 ? 8.15 : (model == 1 ? 4.2 : 5.75)) * audioTaper(m, 3.0) / masterShare(m, model);
    const double share = audioTaper(0.1 * gain, k) * ratio;
    return clamp(10.0 * std::log(share * (std::exp(k) - 1.0) + 1.0) / k, 0.0, 10.0);
}

// 1 -> 2. TREBLE and BASS of the Gold: its treble pot is linear, and its tone stack another one than up to 8.1. With
// these steps the sound is about as full as before
inline void from81(AmpParams& p) noexcept
{
    const auto model = [&](int id) { return static_cast<int>(p[id] + 0.5f); };
    if (model(kAmpModel) == 2) {   // the tone controls follow the first amp
        p[kTreble] = std::max(p[kTreble] - 1.5f, 0.0f);
        p[kBass] = std::min(p[kBass] + 1.0f, 10.0f);
    }
    const double master = static_cast<double>(p[kMaster]);
    p[kGain] = static_cast<float>(matchedGain(model(kAmpModel), static_cast<double>(p[kGain]), master));
    p[kAmpBGain] = static_cast<float>(matchedGain(model(kAmpBModel), static_cast<double>(p[kAmpBGain]), master));
}

// 2 -> 3. Every pot to where it is open as far as before
inline double volume(int model, double gain) noexcept
{
    const double x = 0.1 * gain;
    if (model != 2) return 10.0 * potPosition(scales2::share(x, scales2::curves(model).volume), ampPots(model).volume);
    return x >= 0.5 ? gain : 5.0 * potPosition(scales2::share(2.0 * x, scales2::curves(2).volume), ampPots(2).volume);
}
inline void from12(AmpParams& p) noexcept
{
    const auto model = [&](int id) { return static_cast<int>(p[id] + 0.5f); };
    const auto turn = [&](int id, double x) { p[id] = static_cast<float>(10.0 * x); };
    const auto at = [&](int id) { return 0.1 * static_cast<double>(p[id]); };
    const int amp = model(kAmpModel);
    const scales2::Curves& was = scales2::curves(amp);
    const AmpPots& is = ampPots(amp);
    p[kGain] = static_cast<float>(volume(amp, static_cast<double>(p[kGain])));
    p[kAmpBGain] = static_cast<float>(volume(model(kAmpBModel), static_cast<double>(p[kAmpBGain])));
    p[kGain2] = static_cast<float>(volume(7, static_cast<double>(p[kGain2])));   // only this amp has it
    turn(kTreble, potPosition(scales2::share(at(kTreble), was.treble), is.treble));
    turn(kBass, potPosition(scales2::share(at(kBass), was.bass), is.bass));
    if (amp == 0) turn(kMiddle, inverse(blackfaceMiddle, blackfaceMiddle(at(kMiddle)) * 10.0 / 21.2));   // the pot is larger now
    else if (amp != 6) turn(kMiddle, potPosition(scales2::share(at(kMiddle), was.middle), is.middle));
    if (hasMaster(amp)) turn(kMaster, potPosition(scales2::master(at(kMaster), amp), kTaperA));
    turn(kSpring, std::min(2.0 * at(kSpring) * at(kSpring), 1.0));
    turn(kTremSpeed, inverse(ckt::OptoTremolo::speedHz, scales2::tremoloHz(at(kTremSpeed))));
    const auto depth = [](double x) { return ckt::OptoTremolo::gain(ckt::OptoTremolo::wiper(x), ckt::OptoTremolo::kLit); };
    if (p[kTremDepth] > 0.0f) turn(kTremDepth, inverse(depth, scales2::tremoloGain(at(kTremDepth))));
}

inline void pedalsFrom12(AmpParams& p) noexcept
{
    // up to +24 dB. FAT of the original lifts the whole range below the highs, by 3 dB more than the old one did
    p[kBoostGain] = static_cast<float>(10.0 * PureBoost::volumeFor(2.4 * static_cast<double>(p[kBoostGain]) - (p[kBoostFat] > 0.5f ? 3.0 : 0.0)));
    const double wet = 1.2 * std::pow(0.1 * static_cast<double>(p[kEchoMix]), 1.6);
    p[kEchoMix] = static_cast<float>(10.0 * inverse(BucketEcho::mixGain, wet));
    // The echoes of a chord die away about as fast as before (levels of the third and the fifth compared). What rang on
    // for very long gets shorter: from about 4.5 on this one feeds itself
    p[kEchoRepeats] = std::min(0.87f * p[kEchoRepeats], 4.3f);
    if (p[kLegacyTsMode] <= 0.5f) return;
    static constexpr int kFromTo[][2] = { { kTsOn, kBreakerOn }, { kTsDrive, kBreakerGain }, { kTsTone, kBreakerTone },
                                          { kTsLevel, kBreakerVolume }, { kOrderScreamer, kOrderBreaker } };
    for (const auto& id : kFromTo) p[id[1]] = p[id[0]];
    p[kTsOn] = p[kLegacyTsMode] = 0.0f;
    p[kOrderScreamer] = kOnShelf;
}

} // namespace scales

// The settings on the scales of today; nothing happens if they are on them already
inline void useNewScales(AmpParams& p) noexcept
{
    const int was = scalesOf(p);
    if (was >= kScalesNow) return;
    if (was < 2) scales::from81(p);
    scales::from12(p);
    scales::pedalsFrom12(p);
    setScales(p, kScalesNow);
}
// the same for a sound that is kept: in steps of 0.1, as the display shows them
inline void convertScales(AmpParams& p) noexcept
{
    if (!onOldScales(p)) return;
    const AmpParams was = p;
    useNewScales(p);
    for (int id : { static_cast<int>(kGain), static_cast<int>(kAmpBGain), static_cast<int>(kGain2), static_cast<int>(kTreble),
                    static_cast<int>(kMiddle), static_cast<int>(kBass), static_cast<int>(kMaster), static_cast<int>(kSpring),
                    static_cast<int>(kTremSpeed), static_cast<int>(kTremDepth), static_cast<int>(kEchoMix), static_cast<int>(kEchoRepeats) })
        if (p[id] != was[id]) p[id] = std::round(10.0f * p[id]) / 10.0f;
    p[kBoostGain] = std::round(100.0f * p[kBoostGain]) / 100.0f;   // its display shows decibels
}

} // namespace bf
