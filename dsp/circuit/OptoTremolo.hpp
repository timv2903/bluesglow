// Bluesglow – optical tremolo ("roach"), circuit engine
//
// The Blackface tremolo: a phase-shift oscillator (12AX7) drives a neon lamp
// that sits in a light-proof tube with a CdS photo resistor. The resistor
// shunts the signal to ground, through the INTENSITY pot. Three things shape
// the typical throb, and they are what this model reproduces:
//   - the neon lamp strikes only above its striking voltage and goes out
//     below its (lower) maintaining voltage: it is lit for part of the
//     cycle only -> choppy at high intensity
//   - the photo resistor reacts fast to light (a few ms) but recovers
//     slowly in the dark (tens of ms): fast tremolo gets shallower and
//     rounder, slow tremolo stays deep
//   - its resistance follows the light with a power law (gamma ~0.8)
// The oscillator itself is a slightly flattened sine (a phase-shift
// oscillator runs a little into its tube's curvature).
//
// Both knobs after the factory drawing (13.0). SPEED: 3 M reverse audio and 100k in the phase-shift network; the
// speeds are those the network oscillates at. INTENSITY: 50k reverse audio from the signal to ground, the photo
// resistor sits between its wiper and ground
#pragma once

#include "../Filters.hpp"
#include "../MinMax.hpp"
#include "../Pots.hpp"

#include <cmath>

namespace bf {
namespace ckt {

class OptoTremolo {
public:
    // Hz, x: knob 0..1. The original begins at 3.1. Below 1 on the knob it goes on down to 1.5 here
    static double speedHz(double x) noexcept
    {
        constexpr double kHz[] = { 1.5, 3.2, 3.9, 4.7, 5.8, 7.4, 8.0, 8.8, 9.9, 10.6, 10.8 };
        const double p = 10.0 * clamp(x, 0.0, 1.0);
        const int k = p < 9.0 ? static_cast<int>(p) : 9;
        return kHz[k] + (p - k) * (kHz[k + 1] - kHz[k]);
    }
    // how much of the INTENSITY pot the photo resistor lies across
    static double wiper(double intensity) noexcept { return 1.0 - potShare(1.0 - clamp(intensity, 0.0, 1.0), kTaperJ); }
    // gain with the photo resistor at r (ohms), 1 = in the dark
    static inline double gain(double wiper, double r) noexcept { return level(wiper, r) / level(wiper, 1.0 / kGDark); }
    static constexpr double kLit = 5e3;        // photo resistor at full light (measured ones: 1k .. 10k)

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        kAttack_ = 1.0 - std::exp(-1.0 / (0.0025 * fs));   // photo resistor: lit
        kRelease_ = 1.0 - std::exp(-1.0 / (0.012 * fs));   // photo resistor: dark
        valid_ = false;
        reset();
    }
    void reset() noexcept
    {
        phase_ = 0.0;
        lit_ = false;
        light_ = 0.0;
    }

    // speed and intensity: 0..1 (knob positions) ; ramp in samples
    void set(double speed, double intensity, int ramp) noexcept
    {
        inc_ = speedHz(speed) / fs_;
        wiper_.setTarget(wiper(intensity), valid_ ? ramp : 0);
        valid_ = true;
    }

    // gain for this sample (1 = no attenuation)
    inline double process() noexcept
    {
        phase_ += inc_;
        if (phase_ >= 1.0) phase_ -= 1.0;
        if (wiper_.remaining == 0 && wiper_.value <= 0.0) {   // INTENSITY at 0: nobody hears the lamp
            lit_ = false;
            light_ = 0.0;
            return 1.0;
        }
        const double w = wiper_.next();
        const double s = std::sin(2.0 * 3.141592653589793 * phase_);
        const double osc = std::tanh(1.3 * s) * (1.0 / 0.86172315931);   // tanh(1.3)
        const double v = kBias + kSwing * osc;
        // neon lamp: strikes at kStrike, keeps burning down to kMaintain
        if (lit_) { if (v < kMaintain) lit_ = false; }
        else if (v > kStrike) lit_ = true;
        const double current = lit_ ? (v - kMaintain + 4.0) / 70.0 : 0.0;   // ~0..1
        // photo resistor memory: fast when lit, slow when dark
        light_ += (current > light_ ? kAttack_ : kRelease_) * (current - light_);
        // R = R0 * light^-gamma, in parallel with the dark resistance
        return gain(w, 1.0 / (kGDark + (light_ > 1e-9 ? std::pow(light_, kGamma) : 0.0) / kLit));
    }

    double lightLevel() const noexcept { return light_; }

private:
    static constexpr double kBias = 42.0;      // DC at the lamp (oscillator plate side)
    static constexpr double kStrike = 70.0;    // neon striking voltage
    static constexpr double kMaintain = 56.0;  // neon maintaining voltage
    static constexpr double kGamma = 0.8;
    static constexpr double kSwing = 80.0;     // oscillator swing at the lamp (peak)
    static constexpr double kGDark = 1.0 / 10e6;
    static constexpr double kPot = 50e3, kSource = 38e3, kLoad = 425e3;   // the plate in front of it, the grid behind

    static inline double level(double w, double r) noexcept
    {
        const double low = w * kPot, shunt = kPot - low + low * r / (low + r);
        const double g = 1.0 / shunt + 1.0 / kLoad;
        return 1.0 / (1.0 + kSource * g);
    }

    double fs_ = 48000.0, inc_ = 0.0;
    double phase_ = 0.0, light_ = 0.0;
    double kAttack_ = 0.0, kRelease_ = 0.0;
    Ramp wiper_;
    bool lit_ = false, valid_ = false;
};

} // namespace ckt
} // namespace bf
