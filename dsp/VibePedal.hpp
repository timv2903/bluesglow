// Bluesglow – "Liquid Vibe": the photocell phaser of the late sixties as a circuit (8.1)
//
// A small incandescent lamp glows and fades between four photocells. Each photocell and a capacitor turn the phase of
// the signal in one of four stages; the four capacitors are far apart. The movement is that of the parts:
//   * the filament follows the oscillator late, and its light grows many times faster than its current: most of the
//     time it is dark, then it flares up
//   * the photocells get conductive within milliseconds, and need a tenth of a second and more to forget the light.
//     At high SPEED they no longer get dark: the effect gets flatter by itself
//   * the stages are transistors, not ideal all-passes: 1.14 times as much comes from the collector as from the
//     emitter. The bass breathes with the light
// Lamp and photocells are fitted to measurements of an original (C. Darabundit, R. Wedelich, P. Bischoff:
// "Digital grey box model of the Uni-Vibe effects pedal", DAFx 2019). Values of the parts: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "MinMax.hpp"
#include "circuit/ClipBlock.hpp"

#include <algorithm>
#include <cmath>

namespace bf {

// ---------------------------------------------------------------------------
// the lamp and what four photocells around it make of its light
class LampAndCells {
public:
    static constexpr int kCells = 4;

    void prepare(double seconds) noexcept
    {
        dt_ = seconds;
        // at rest: the lamp glows with its idle current
        th_ = 0.5;
        for (double& g : g_) g = 3e-6;
        for (int i = 0; i < static_cast<int>(1.5 / dt_); ++i) step(0.0);
        th0_ = th_;
        std::copy(g_, g_ + kCells, g0_);
    }
    void reset() noexcept { th_ = th0_; std::copy(g0_, g0_ + kCells, g_); }

    // drive: the oscillator at the lamp, -1 .. 1 with INTENSITY 10
    void step(double drive) noexcept
    {
        const double i = std::fmax(kIdle * (1.0 + kSwing * drive), 0.0);
        // filament (1 = its nominal temperature, 2000 K): the current heats it, it cools by radiation and through its
        // wires. Its resistance rises with the temperature
        const double t2 = th_ * th_;
        th_ = std::fmax(th_ + dt_ / kFilament * (i * i * std::pow(th_, 1.2) - t2 * t2 - 0.02 * (th_ - 0.15)), 0.15);
        // light in the colour the cells see, Wien: exp(-h c / (lambda k T)) at 600 nm. Cells: conductance ~ light^0.87
        const double light = std::exp(kGamma * kWien * (1.0 - 1.0 / th_));
        for (int k = 0; k < kCells; ++k) {
            const double hold = light / (kBright * kShare[k]) + kDark, a = dt_ * kRate * kFast[k];
            g_[k] = (g_[k] + a * hold * hold) / (1.0 + a * g_[k]);   // carriers vanish in pairs
        }
    }
    double resistance(int k) const noexcept { return 1.0 / g_[k] + kLeast * kShare[k]; }

private:
    static constexpr double kIdle = 0.6002, kSwing = 0.5533;   // current, 1 = nominal
    static constexpr double kFilament = 0.05347;               // s
    static constexpr double kWien = 14388.0 / (0.6 * 2000.0);
    static constexpr double kGamma = 0.8706;
    static constexpr double kBright = 2410.0;                  // ohms at nominal light ...
    static constexpr double kLeast = 7707.0;                   // ... and what is left in any light
    static constexpr double kDark = 3.255e-7;                  // S
    static constexpr double kRate = 1.303e7;                   // ohms per second: how fast the resistance rises in the dark
    // the four cells of the measured pedal: how much of the light they get, how fast they are
    static constexpr double kShare[kCells] = { 1.0, 0.56, 0.65, 0.53 };
    static constexpr double kFast[kCells] = { 1.0, 0.93, 1.19, 1.49 };

    double dt_ = 1.25e-4, th_ = 0.5, th0_ = 0.5, g_[kCells] = {}, g0_[kCells] = {};
};

// ---------------------------------------------------------------------------
class Vibe {
public:
    void prepare(double fs) noexcept
    {
        fs_ = fs;
        every_ = std::max(1, static_cast<int>(std::lround(fs / 8000.0)));
        light_.prepare(every_ / fs);
        const double T = 1.0 / fs;
        rd_ = T / (2.0 * 1e-6);
        g8_ = 2.0 * 1e-6 / T;
        for (int k = 0; k < kStages; ++k) {
            Stage& s = st_[k];
            s.rp = T / (2.0 * kCap[k]);
            s.gp = 1.0 / s.rp;
            const bool last = k == kStages - 1;
            s.follow = last ? 0.99 : kFollow;
            const double d = 1.0 / (g8_ + (last ? 1.0 / 27.8e3 : 1.0 / 32.0e3) + kGb);
            s.m1 = (s.follow * g8_ + kGb) * d;
            s.m0 = -g8_ * d;
        }
        w_ = 0.0;
        valid_ = false;
        reset();
    }

    void reset() noexcept
    {
        light_.reset();
        for (Stage& s : st_) { s.ep = s.ed = s.eb = s.y = 0.0; s.shut.reset(); s.open.reset(); }
        over_.reset(); out_.reset();
        c_ = 1.0; s_ = 0.0;
        intensity_ = wantIntensity_;
        left_ = 0;
        for (int k = 0; k < kStages; ++k) { st_[k].g = conductance(k); st_[k].dg = 0.0; }
    }

    // speed, intensity: 0..1, vibrato: false = chorus
    void set(double speed, double intensity, bool vibrato, int ramp) noexcept
    {
        const double hz = 0.6 * std::pow(14.0, speed);   // 0.6 .. 8.4 Hz
        const double w = 2.0 * kPi * hz * every_ / fs_;
        if (w != w_) { w_ = w; rc_ = std::cos(w); rs_ = std::sin(w); }
        wantIntensity_ = intensity;
        vibrato_.setTarget(vibrato ? 1.0 : 0.0, valid_ ? ramp : 0);
        valid_ = true;
    }

    inline double process(double x) noexcept
    {
        if (left_-- <= 0) move();
        double first = 0.0, v = minOf(maxOf(kGain * x, -20.0), 20.0);
        v -= over_.add(kPreampUp - v);
        for (int k = 0; k < kStages; ++k) {
            Stage& s = st_[k];
            // The transistor in front of the stage. Downwards until it is shut: then its emitter resistor alone has to
            // feed the next stage, the brighter the light the less it manages. Upwards the collector meets the emitter
            const double most = k == 0 ? kPreamp : (kIdle - (s.y - s.ed) * s.g) / (kEmitter + s.g);
            const double e = v + s.shut.add(v + most);
            const double c = (k == 0 ? -kFirst : -kCollector) * (e - s.open.add(kSwing - e));
            if (k == 0) first = e;
            // capacitor from the collector, photocell from the emitter, bias resistor that hangs on the next emitter
            s.g += s.dg;
            const double y = ((c - s.ep) * s.gp + (e + s.ed) * s.g + kGb * s.m0 * s.eb) / (s.gp + s.g + kGb * (1.0 - s.m1));
            const double m = s.m1 * y + s.m0 * s.eb;
            s.ep += 2.0 * (c - y - s.ep);
            s.ed += 2.0 * rd_ * (y - e - s.ed) * s.g;
            s.eb += 2.0 * (s.follow * y - m - s.eb);
            s.y = y;
            v = s.follow * y;
        }
        v += out_.add(v + kOutput);
        const double vm = vibrato_.next();
        const double chorus = (first + v) * (0.5 * 100.0 / 150.0), vibrato = v * (68.75 / 115.75);
        return kLevel * (chorus + vm * (vibrato - chorus));
    }

    static constexpr double kLevel = 0.80;        // VOLUME: as loud as without the pedal

    double resistance(int k) const noexcept { return light_.resistance(k); }
    void hold(bool on) noexcept { held_ = on; }   // for tests: the light stays as it is

private:
    static constexpr int kStages = LampAndCells::kCells;
    static constexpr double kCap[kStages] = { 15e-9, 220e-9, 470e-12, 4.7e-9 };
    static constexpr double kGain = 2.52;         // 22k / 47k at the input, preamp
    static constexpr double kFirst = 1.07, kCollector = 1.14, kFollow = 0.981;
    static constexpr double kGb = 1.0 / 100e3;
    // limits: volts of the preamp down and up, of the output buffer downwards, of a collector against its emitter; idle current of a
    // stage and what hangs on its emitter
    static constexpr double kPreamp = 2.68, kPreampUp = 3.95, kOutput = 2.76, kSwing = 3.55;
    static constexpr double kIdle = 3.65 / 4.7e3, kEmitter = 1.0 / 4.7e3 + 1.0 / 32e3;

    struct Stage {
        double gp = 0, rp = 0, follow = 1, m1 = 0, m0 = 0;
        double ep = 0, ed = 0, eb = 0;            // capacitors: phase, emitter, bias
        double g = 0, dg = 0;                     // photocell with 4.7k
        double y = 0;                             // last output
        ckt::CutOff shut, open;
    };

    double conductance(int k) const noexcept { return 1.0 / (4.7e3 + rd_ + light_.resistance(k)); }

    void move() noexcept
    {
        left_ = every_ - 1;
        const double nc = c_ * rc_ - s_ * rs_, ns = s_ * rc_ + c_ * rs_;
        const double r = 1.5 - 0.5 * (nc * nc + ns * ns);   // stays on the circle
        c_ = nc * r; s_ = ns * r;
        intensity_ += 0.006 * (wantIntensity_ - intensity_);
        if (!held_) light_.step(intensity_ * s_);
        for (int k = 0; k < kStages; ++k) st_[k].dg = (conductance(k) - st_[k].g) / every_;
    }

    double fs_ = 48000.0, rd_ = 0.0, g8_ = 0.0;
    int every_ = 24, left_ = 0;
    LampAndCells light_;
    Stage st_[kStages];
    ckt::CutOff over_, out_;
    double c_ = 1.0, s_ = 0.0, w_ = 0.0, rc_ = 1.0, rs_ = 0.0;
    double intensity_ = 0.5, wantIntensity_ = 0.5;
    bool valid_ = false, held_ = false;
    Ramp vibrato_;
};

} // namespace bf
