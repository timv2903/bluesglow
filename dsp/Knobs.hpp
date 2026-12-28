// Bluesglow – how the knobs of the amps turn (settings of older projects and presets: OldProjects.hpp)
#pragma once

#include "Filters.hpp"
#include "Params.hpp"
#include "Pots.hpp"

#include <cmath>

namespace bf {

// The pots of each amp: how far they are open in the middle. From the parts lists and drawings of the originals, checked
// against recordings of real ones where there are any (docs/real-devices.md): Fender names the tapers of Blackface and
// Texas (volume and treble 30 %, bass 10 %), the drawings of Tweed, Brit and Gold which pots are linear. Stack: as
// measured on a real one. Steel: the pots of the tone stack it has. Carbon: only the treble pot is known.
// MIDDLE of Blackface and Texas is an addition, see blackfaceMiddle()
struct AmpPots { double volume, treble, middle, bass; };
inline const AmpPots& ampPots(int model) noexcept
{
    static constexpr AmpPots kPots[kNumAmps] = {
        { kTaperJ, kTaperJ, kLinear, kTaperA },   // Blackface
        { kTaperA, kLinear, kLinear, kTaperA },   // Tweed
        { kTaperA, kLinear, kTaperA, kTaperA },   // Gold
        { kTaperA, kLinear, kLinear, kTaperA },   // Brit
        { kTaperA, kTaperA, kLinear, kTaperA },   // Steel
        { kTaperA, kTaperH, kLinear, kTaperA },   // Carbon
        { kTaperJ, kTaperJ, kLinear, kTaperA },   // Texas
        { kTaperA, kTaperJ, kLinear, kTaperJ },   // Stack
    };
    return kPots[model];
}
// The originals of Blackface and Texas have a fixed resistor of 6.8k in the place of a middle pot: that is 5 here.
// 10 is what the usual modification with a larger pot gives (share of 21.2k)
inline double blackfaceMiddle(double x) noexcept { return audioTaper(x, 1.5); }

// The pots of the Gold ODS behind the one knob GAIN. Up to 5 it is the Volume of the clean channel.
// There the relay switches the overdrive channel in, Volume goes to where one plays it, and the rest
// of the way is the pot Level between the overdrive stages, up to fully open. At 5 both channels are
// equally loud and equally close to distortion
struct GoldPots {
    double volume, level, overdrive;   // shares of the pots, position of the relay (0 clean .. 1 overdrive)
};
inline GoldPots goldPots(double x) noexcept
{
    constexpr double kPlayed = 0.3, kLowest = 0.055;
    const double t = clamp((x - 0.5) / 0.5, 0.0, 1.0);
    const double relay = smoothstep(t / 0.08);
    const double volume = potShare(clamp(x / 0.5, 0.0, 1.0), kTaperA);
    return { volume * std::pow(kPlayed, relay), std::pow(kLowest, (1.0 - t) * (1.0 - 0.4 * t)), relay };
}

// The MASTER knob. The originals of Blackface, Tweed, Brit, Texas and Stack have none: 10 is the amp as it was built,
// 5 takes 3 dB away in front of the power amp and 2 already 10. The others have one, an audio pot
constexpr bool hasMaster(int model) noexcept { return model == 2 || model == 4 || model == 5; }
inline double masterShare(double x, int model) noexcept
{
    return hasMaster(model) ? potShare(x, kTaperA) : 1.0 - std::pow(1.0 - x, 1.8);
}

// REVERB lies behind the springs and is a linear pot in the original: a little of it is plenty. 5 is as loud as it was
// up to 12.0
inline double reverbShare(double x) noexcept { return 0.7 * x; }

} // namespace bf
