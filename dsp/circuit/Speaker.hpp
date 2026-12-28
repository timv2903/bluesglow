// Bluesglow – circuit simulation: the loudspeaker
//
// For small signals a loudspeaker is a linear circuit: the voice coil (resistance and
// inductance) in series with the moving cone, which looks like a parallel resonant circuit
// from the electrical side (capacitor = mass, inductor = suspension, resistor = friction).
// That circuit is part of the power amp's netlist (PowerBlock).
//
// SpeakerMotion adds what happens when the cone moves far, as in a vintage 12" speaker
// behind an amp at full power:
//   * the voice coil leaves the magnetic gap: less force, less back-EMF, and the highs are
//     modulated by the bass
//   * the suspension gets stiffer, a bit more to one side than to the other
//   * the voice coil gets hot within seconds: its resistance rises, the speaker takes less
//     power (and cools down again when you play softly)
//
// These deviations from the linear speaker are fed into the linear circuit as a voltage in
// series with the coil and a current into the resonant circuit, computed from the step
// before (at the oversampled rate that is ~5 us, against a resonance of ~100 Hz). So the
// power tubes, the transformer and the negative feedback see the speaker as it moves.
//
// The cabinet filters behind it expect the voltage at a linear speaker: acoustic() is the
// voltage a linear speaker would need for the motion this one really makes.
#pragma once

#include "../MinMax.hpp"

#include <cmath>

namespace bf {
namespace ckt {

struct SpeakerValues {
    // linear circuit, seen as one 8 ohm load
    double re, le, rle;          // voice coil
    double rres, lres, cres;     // mechanical resonance as parallel RLC
    // the moving cone, see makeSpeaker(). Travel x in mm
    double bl;                   // force factor in T m; of one speaker, times sqrt(number of speakers)
    double asym, stiff, limit;   // stiffness of the suspension: 1 + asym x + stiff x^2 + (x / limit)^4
    double gap, rest;            // force factor: half of it is left at rest +- gap (rest: the coil is not quite centred)
    double induct;               // change of the voice coil inductance per mm
    double heat, heatTime;       // voice coil: K per watt at all speakers, time constant in s
};

class SpeakerMotion {
public:
    void setup(const SpeakerValues& s) noexcept
    {
        s_ = s;
        mm_ = 1000.0 * s.lres / s.bl;
        gap2_ = s.gap * s.gap;
        full_ = gap2_ + s.rest * s.rest;
        reset();
    }
    void reset() noexcept { m_ = Memory(); }

    // how far the cone is driven: 0 = linear speaker, 1 = as the real one, 3 = three times as far.
    // terminal: the voltage there right now
    void setDrive(double d, double terminal) noexcept
    {
        if (d <= 0.0) reset();
        else if (!on()) m_.acoustic = terminal;
        drive_ = d;
    }
    bool on() const noexcept { return drive_ > 0.0; }

    // sources for the next step: current from the terminal to the end of the coil's
    // resistance (= voltage in series with it), current into the resonant circuit
    double coilSource() const noexcept { return m_.dV / -s_.re; }
    double coneSource() const noexcept { return m_.dI; }

    // after a step of length T with these sources: voltage at the terminals, the cone's
    // back-EMF, current through the coil, voltage at its inductance, current of the "spring"
    inline void step(double terminal, double e, double i, double vl, double spring, double T) noexcept
    {
        // the voice coil's inductance as seen by the extra current
        const double v = s_.rle * (m_.dI - m_.iL) / (1.0 + s_.rle * T / s_.le);
        m_.iL += v * T / s_.le;
        m_.acoustic = terminal - m_.dV + s_.re * m_.dI + v;

        const double x = drive_ * mm_ * spring;
        const double x2 = x * x, q = x2 / (s_.limit * s_.limit);
        const double k = s_.asym * x + s_.stiff * x2 + q * q;           // stiffness - 1
        const double y = x - s_.rest;
        const double b = full_ / (gap2_ + y * y) - 1.0;                 // force factor - 1
        const double warm = 0.0039 * minOf(kMaxTemp, m_.temp * drive_ * drive_);
        m_.dV = b * e + s_.re * warm * i + s_.induct * clampMm(x) * vl;
        m_.dI = b * i - k * spring;
        m_.temp += T / s_.heatTime * (s_.heat * s_.re * (1.0 + warm) * i * i - m_.temp);
        m_.x = x;
    }
    double acoustic() const noexcept { return m_.acoustic; }

    // the coil cools down while the amp is frozen (no signal)
    void rest(double seconds) noexcept { m_.temp *= std::exp(-seconds / s_.heatTime); }

    double travel() const noexcept { return m_.x; }          // mm
    double temperature() const noexcept { return m_.temp; }  // K above the room

    struct Memory { double dV = 0.0, dI = 0.0, iL = 0.0, temp = 0.0, x = 0.0, acoustic = 0.0; };
    const Memory& memory() const noexcept { return m_; }
    void setMemory(const Memory& m) noexcept { m_ = m; }

private:
    static constexpr double kMaxTemp = 200.0;
    static double clampMm(double x) noexcept { return x > 8.0 ? 8.0 : (x < -8.0 ? -8.0 : x); }
    SpeakerValues s_ {};
    Memory m_;
    double mm_ = 0.0;        // mm per ampere of the "spring"
    double gap2_ = 1.0, full_ = 1.0, drive_ = 0.0;
};

} // namespace ckt
} // namespace bf
