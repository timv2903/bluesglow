// Bluesglow - how real potentiometers open while one turns them
//
// An "audio" pot is not a smooth exponential curve. Its track is printed from a few pieces of different resistance: next
// to nothing on the first seventh of the way, then an almost straight line up to the middle, then a steeper curve. How far
// it is open in the middle is its taper. Read from the curves CTS publishes for its series 450G; the factory lists of the
// amps name the same tapers: "10A" is open to 10 % in the middle, "30A J" to 30 %. Linear ones are taken as exactly linear.
#pragma once

#include "Filters.hpp"

#include <cmath>

namespace bf {

constexpr double kLinear = 0.5;   // share in the middle of the way
constexpr double kTaperA = 0.10, kTaperH = 0.25, kTaperJ = 0.30;

// share of the resistance between the lower end and the wiper, p: position of the knob 0..1
inline double potShare(double p, double middle) noexcept
{
    if (p <= 0.0) return 0.0;
    if (middle >= kLinear) return p < 1.0 ? p : 1.0;
    if (p >= 0.97) return 1.0;     // the end of the way lies on the contact
    constexpr double kDead = 0.14, kRound = 0.02;
    if (p < 0.5) {
        const auto soft = [](double x) { return kRound * std::log1p(std::exp((x - kDead) / kRound)); };
        const double low = soft(0.0);
        return middle * (soft(p) - low) / (soft(0.5) - low);
    }
    // the upper piece reaches 93.4 % at 11/12 of the way, and then the contact
    constexpr double kEnd = 0.917, kShare = 0.934;
    if (p <= kEnd) {
        const double k = 0.65 * std::pow(kTaperJ / middle, 0.54);
        return middle + (kShare - middle) * std::expm1(k * (p - 0.5) / (kEnd - 0.5)) / std::expm1(k);
    }
    const double u = 1.0 - (p - kEnd) / (0.97 - kEnd);
    return kShare + (1.0 - kShare) * (1.0 - u * u);
}

// the position in which a pot is open that far
inline double potPosition(double share, double middle) noexcept
{
    if (share <= 0.0) return 0.0;
    if (share >= 1.0) return 1.0;
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 40; ++i) {
        const double p = 0.5 * (lo + hi);
        (potShare(p, middle) < share ? lo : hi) = p;
    }
    return 0.5 * (lo + hi);
}

} // namespace bf
