// Bluesglow – guitar pickup, volume pot and cable
//
// A passive pickup is a voltage source behind a large inductance (L, R) with
// its own winding capacitance. Together with the cable capacitance and the
// load of the amp input it forms a resonance, typically at 2..6 kHz: a longer
// cable moves it down and makes the tone darker, rolling back the guitar volume
// puts the pot resistance in series with the cable and takes off treble. (A fuzz
// right at the guitar loads the pickup heavily: that is part of FuzzPedal.hpp.)
//
// The DI recording already contains the pickup, loaded by the interface:
// about 1 MOhm with a short cable, volume full up. So this stage applies only
// the difference: H_target(s) / H_reference(s). With the reference settings
// (2 m cable, volume 10, 1 MOhm) the filter is the identity.
//
// Network (pickup EMF E, output W at the volume pot wiper):
//   E -- R -- L --+-- Rt --+-- W        Rt, Rb: volume pot (top, bottom)
//                Cp       Rb, C, Rl     C: cable, Rl: load
//   H(s) = W / E = 1 / D(s),
//   D(s) = (1 + Rt Y)(1 + (R + sL) s Cp) + (R + sL) Y,   Y = 1/Rb + 1/Rl + sC
// The correction D_ref(s) / D_tgt(s) is third order; it is discretised with
// the bilinear transform, prewarped at 4.5 kHz where the resonances live
// (within ~1 dB of the analog response up to 6 kHz).
#pragma once

#include "Filters.hpp"
#include "Params.hpp"

#include <cmath>

namespace bf {

// voltage at the guitar input of the amp for 0 dBFS (peak). The interface setting says how
// many dBu its instrument input takes at full scale with the gain at minimum: that gives
// the voltage the guitar really puts out. Not set (0): 1 V, which suits guitar peaks around
// -18 .. -10 dBFS
inline double fullScaleVolts(double interfaceDbu) noexcept
{
    return interfaceDbu < kInterfaceOff ? 1.0 : 0.7746 * std::sqrt(2.0) * dbToGain(interfaceDbu);
}

struct PickupValues {
    double l, r, cp, pot;   // inductance, coil resistance, winding capacitance, volume pot
};

inline PickupValues pickupValues(int type) noexcept
{
    // 0: single coil (vintage style), 1: humbucker (PAF style)
    return type == 1 ? PickupValues { 4.4, 8.2e3, 120e-12, 500e3 }
                     : PickupValues { 2.4, 6.0e3, 100e-12, 250e3 };
}

class GuitarInput {
public:
    static constexpr double kCablePfPerM = 100.0;   // typical instrument cable
    static constexpr double kRefCableM = 2.0;       // what the DI recording is assumed to have
    static constexpr double kRefLoad = 1.0e6;       // interface / amp input

    void prepare(double fs) noexcept
    {
        fs_ = fs;
        key_[0] = -1.0;
        reset();
    }
    void reset() noexcept { s1_ = s2_ = s3_ = 0.0; }

    // pickup 0/1, cable length in m, volume 0..1 (pot rotation), load in ohms
    void set(int pickup, double cableM, double volume, double load) noexcept
    {
        const double key[4] = { static_cast<double>(pickup), cableM, volume, load };
        if (key[0] == key_[0] && std::fabs(key[1] - key_[1]) < 1e-4 && std::fabs(key[2] - key_[2]) < 1e-5
            && std::fabs(key[3] - key_[3]) < 1e-3 * key[3])
            return;
        for (int k = 0; k < 4; ++k) key_[k] = key[k];
        const PickupValues pu = pickupValues(pickup);
        // audio taper of the volume pot (resistance share of the bottom part)
        const double a = std::fmax(1e-3, taper(volume));
        double dRef[4], dTgt[4];
        poly(pu, 1.0, kRefCableM * kCablePfPerM * 1e-12, kRefLoad, dRef);
        poly(pu, a, std::fmax(0.0, cableM) * kCablePfPerM * 1e-12, load, dTgt);
        // H = dRef(s) / dTgt(s)  ->  z domain
        const double f0 = 4500.0;
        const double K = 2.0 * 3.141592653589793 * f0 / std::tan(3.141592653589793 * f0 / fs_);
        double b[4], c[4];
        bilinear(dRef, K, b);
        bilinear(dTgt, K, c);
        const double inv = 1.0 / c[0];
        for (int k = 0; k < 4; ++k) { b_[k] = b[k] * inv; a_[k] = c[k] * inv; }
    }

    inline double process(double x) noexcept
    {
        // transposed direct form II, third order
        const double y = b_[0] * x + s1_;
        s1_ = b_[1] * x - a_[1] * y + s2_;
        s2_ = b_[2] * x - a_[2] * y + s3_;
        s3_ = b_[3] * x - a_[3] * y;
        return y;
    }

    // magnitude of the correction at f (tests, GUI)
    double magnitude(double f) const noexcept
    {
        const double w = 2.0 * 3.141592653589793 * f / fs_;
        double nr = 0, ni = 0, dr = 0, di = 0;
        for (int k = 0; k < 4; ++k) {
            nr += b_[k] * std::cos(-w * k); ni += b_[k] * std::sin(-w * k);
            dr += a_[k] * std::cos(-w * k); di += a_[k] * std::sin(-w * k);
        }
        return std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }

    static double taper(double v) noexcept
    {
        // log ("A") pot: 10 % of the resistance at half rotation
        if (v <= 0.0) return 0.0;
        if (v >= 1.0) return 1.0;
        return (std::pow(10.0, 2.0 * v) - 1.0) / 99.0 * 0.75 + 0.25 * v * v * v;
    }

private:
    // D(s) = d0 + d1 s + d2 s^2 + d3 s^3
    static void poly(const PickupValues& p, double a, double c, double rl, double* d) noexcept
    {
        const double rb = a * p.pot, rt = (1.0 - a) * p.pot;
        const double g = 1.0 / rb + 1.0 / rl;
        // A = (1 + rt g) + rt c s ; B = 1 + R Cp s + L Cp s^2 ; Z Y = R g + (R c + L g) s + L c s^2
        const double a0 = 1.0 + rt * g, a1 = rt * c;
        const double b1 = p.r * p.cp, b2 = p.l * p.cp;
        d[0] = a0 + p.r * g;
        d[1] = a0 * b1 + a1 + p.r * c + p.l * g;
        d[2] = a0 * b2 + a1 * b1 + p.l * c;
        d[3] = a1 * b2;
    }
    // sum_k p_k s^k with s = K (1 - z^-1) / (1 + z^-1), times (1 + z^-1)^3
    static void bilinear(const double* p, double K, double* z) noexcept
    {
        // (1-x)^k (1+x)^(3-k) coefficients for k = 0..3
        static constexpr double m[4][4] = {
            { 1, 3, 3, 1 },     // (1+x)^3
            { 1, 1, -1, -1 },   // (1-x)(1+x)^2
            { 1, -1, -1, 1 },   // (1-x)^2(1+x)
            { 1, -3, 3, -1 },   // (1-x)^3
        };
        for (int j = 0; j < 4; ++j) z[j] = 0.0;
        double kk = 1.0;
        for (int k = 0; k < 4; ++k) {
            for (int j = 0; j < 4; ++j) z[j] += p[k] * kk * m[k][j];
            kk *= K;
        }
    }

    double fs_ = 48000.0;
    double key_[4] = { -1.0, 0.0, 0.0, 0.0 };
    double b_[4] = { 1, 0, 0, 0 }, a_[4] = { 1, 0, 0, 0 };
    double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0;
};

// ---------------------------------------------------------------------------
// What a pedal with a low input impedance (fuzz, wah) hears: the guitar itself, or the output of a pedal in front of it.
// The signal is the voltage the source gives without that pedal
struct PedalSource {
    double l = 2.4, r = 6.0e3, cp = 100e-12;         // pickup
    double top = 1.0, bottom = 200e3, c = 200e-12;   // volume pot (with the load the signal already has), cable

    static PedalSource guitar(int pickup, double cableM, double volume) noexcept
    {
        const PickupValues p = pickupValues(pickup);
        const double a = std::fmax(1e-3, GuitarInput::taper(volume)), bottom = a * p.pot;
        return { p.l, p.r, p.cp, std::fmax(1.0, (1.0 - a) * p.pot),
                 bottom * GuitarInput::kRefLoad / (bottom + GuitarInput::kRefLoad),
                 std::fmax(0.1, cableM) * GuitarInput::kCablePfPerM * 1e-12 };
    }
    static PedalSource pedal() noexcept { return { 1e-2, 10e3, 1e-11, 1.0, 1e6, 100e-12 }; }

    // a share k of the way to another one
    void glide(const PedalSource& to, double k) noexcept
    {
        const auto step = [k](double& v, double t) { v = std::fabs(t - v) < 1e-3 * t ? t : v + k * (t - v); };
        step(l, to.l); step(r, to.r); step(cp, to.cp);
        step(top, to.top); step(bottom, to.bottom); step(c, to.c);
    }
};

} // namespace bf
