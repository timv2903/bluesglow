// Bluesglow – the overdrive pedals as circuits (8.0): "Green Screamer" with its two
// voices TS and BB, and "Golden Blend"
//
// Each pedal is written down part by part as a netlist and solved like the amps
// (circuit/Netlist.hpp, circuit/ClipBlock.hpp). An op-amp has practically no output
// resistance: behind one, the circuit can be cut into separate blocks without an error.
// The voltages are the real ones, the signal of the guitar in volts. The 4.5 V in the
// middle of the battery, around which everything swings, are the ground of the netlists.
//
// Values of the parts: docs/pedals.md
#pragma once

#include "Filters.hpp"
#include "circuit/ClipBlock.hpp"
#include "circuit/Netlist.hpp"

#include <cmath>

namespace bf {

namespace ped {
constexpr double kVt = 0.02585;                        // thermal voltage at 27 degrees C
constexpr double kSiIs = 2.52e-9, kSiN = 1.752;        // silicon diode 1N914 / 1N4148
constexpr double kGeIs = 2.6e-6, kGeN = 1.6, kGeRs = 7.0;   // germanium diode 1N34A
constexpr double kSwing9V = 3.3;                       // how far an op-amp on 9 V gets from the middle

// capacitor and resistor at the input of a pedal: only the lows below the guitar are lost
inline void inputNet(ckt::Netlist& n, double rSeries, double c, double rBias) noexcept
{
    n.clear(3);
    n.port(0, 0);
    n.V(1, 0, 0);
    n.R(1, 2, rSeries);
    n.C(2, 3, c);
    n.R(3, 0, rBias);
    n.outVoltage(3);
}
} // namespace ped

// ---------------------------------------------------------------------------
// TS voice, after the green overdrive of the late seventies: a non-inverting op-amp with
// two silicon diodes in its feedback. The gain only applies above 720 Hz (4.7k / 47 nF), the
// bass passes at unity gain, and so does the clean signal: it always stays in the sound.
// Then a low-pass and an op-amp with the tone pot between its inputs.
class TubeScreamer {
public:
    void prepare(double fs) noexcept
    {
        T_ = 1.0 / fs;
        drive_ = tone_ = -1.0;
        {
            ped::inputNet(net_, 1e3, 20e-9, 510e3);
            ok_ = in_.compile(net_, T_);
        }
        {
            enum { In = 1, P, M, Z, Out, N = Out };
            clipNet_.clear(N);
            clipNet_.V(In, 0, 0);
            clipNet_.C(In, P, 1e-6);          // behind the emitter follower at the input
            clipNet_.R(P, 0, 10e3);
            clipNet_.opAmp(P, M, Out);
            clipNet_.R(M, Z, 4.7e3);
            clipNet_.C(Z, 0, 47e-9);
            eDrive_ = clipNet_.R(Out, M, 551e3);
            clipNet_.C(Out, M, 51e-12);
            clipNet_.port(Out, M);
            clipNet_.outVoltage(Out);
        }
        {
            enum { In = 1, P, M, W, Z, A, Out, N = Out };
            toneNet_.clear(N);
            toneNet_.port(0, 0);
            toneNet_.V(In, 0, 0);
            toneNet_.R(In, P, 1e3);
            toneNet_.C(P, 0, 0.22e-6);
            toneNet_.R(P, 0, 10e3);
            toneNet_.opAmp(P, M, A);
            toneNet_.R(A, M, 1e3);
            eDark_ = toneNet_.R(P, W, 10e3);     // tone pot, the wiper to 220 ohms and 0.22 uF
            eBright_ = toneNet_.R(W, M, 10e3);
            toneNet_.R(W, Z, 220.0);
            toneNet_.C(Z, 0, 0.22e-6);
            toneNet_.C(A, Out, 1e-6);
            toneNet_.R(Out, 0, 101e3);           // level pot
            toneNet_.outVoltage(Out);
        }
        reset();
    }

    void reset() noexcept { in_.reset(); follower_.reset(); clip_.reset(); opAmp_.reset(); out_.reset(); }

    // drive, tone, level: 0..1 knob positions. `ramp` = samples to glide
    void set(double drive, double tone, double level, int ramp) noexcept
    {
        const bool first = drive_ < 0.0;
        if (drive != drive_) {
            clipNet_.setValue(eDrive_, 51e3 + 500e3 * audioTaper(drive, 4.0));
            ok_ = clip_.compile(clipNet_, T_) && ok_;
            drive_ = drive;
        }
        if (tone != tone_) {
            // "G" taper of the 20k pot: steep in the middle, flat at both ends
            const double t = std::pow(tone, 2.6), pot = 20e3 * t / (t + std::pow(1.0 - tone, 2.6));
            toneNet_.setValue(eDark_, ckt::potR(pot));
            toneNet_.setValue(eBright_, ckt::potR(20e3 - pot));
            ok_ = out_.compile(toneNet_, T_) && ok_;
            tone_ = tone;
        }
        level_.setTarget(kLevel * level * level, first ? 0 : ramp);
    }

    inline double process(double x) noexcept
    {
        double y[1];
        in_.process({ x }, y);
        clip_.process({ follower_.mean(y[0]) }, y);
        out_.process({ opAmp_.mean(y[0]) }, y);
        return y[0] * level_.next();
    }
    bool ok() const noexcept { return ok_; }

    static constexpr double kLevel = 2.5;   // the original ends at 1, LEVEL 6.3

private:
    double T_ = 1.0, drive_ = -1.0, tone_ = -1.0;
    bool ok_ = false;
    ckt::Netlist net_, clipNet_, toneNet_;
    int eDrive_ = 0, eDark_ = 0, eBright_ = 0;
    ckt::LinearBlock<1, 1, 1> in_;
    ckt::OpAmpRails follower_ { 3.9 };
    ckt::ClipBlock<3, 1, 1, ckt::DiodePair> clip_ { ckt::DiodePair(ped::kSiIs, ped::kSiN * ped::kVt) };
    ckt::OpAmpRails opAmp_ { ped::kSwing9V };
    ckt::LinearBlock<3, 1, 1> out_;
    Ramp level_;
};

// ---------------------------------------------------------------------------
// Velvet Breaker, after the British "blues breaker" pedal: softer and more open. The first op-amp lifts
// the mids and highs, from about 200 Hz on and fully above 2 kHz. The second one has two pairs of
// silicon diodes and 6.8k in its feedback: they set in later, at about 1 V, and never limit
// completely. The gain pot sits between the two and works on both at once. The parts are those of
// the original, checked against two real pedals (docs/pedals.md).
class SoftBreaker {
public:
    void prepare(double fs) noexcept
    {
        T_ = 1.0 / fs;
        drive_ = tone_ = -1.0;
        {
            ped::inputNet(net_, 1.0, 10e-9, 1e6);
            ok_ = in_.compile(net_, T_);
        }
        {
            enum { P = 1, M, X, Z, Out, N = Out };
            gainNet_.clear(N);
            gainNet_.V(P, 0, 0);
            gainNet_.R(M, X, 27e3);
            gainNet_.R(M, Z, 33e3);
            gainNet_.C(Z, X, 10e-9);
            gainNet_.C(X, 0, 10e-9);
            eGain1_ = gainNet_.R(Out, M, 50e3);
            gainNet_.C(Out, M, 10e-12);
            gainNet_.ampPort(P, M, Out);
            gainNet_.outVoltage(Out);
        }
        {
            enum { In = 1, A, M, D, Out, N = Out };
            clipNet_.clear(N);
            clipNet_.V(In, 0, 0);
            eGain2_ = clipNet_.R(In, A, 50e3 + kFixed);
            clipNet_.C(A, M, 0.11e-6);
            clipNet_.opAmp(0, M, Out);
            clipNet_.R(Out, M, 220e3);
            clipNet_.port(Out, D);
            clipNet_.R(D, M, 6.8e3);
            clipNet_.outVoltage(Out);
        }
        {
            enum { In = 1, W, B, Out, N = Out };
            toneNet_.clear(N);
            toneNet_.port(0, 0);
            toneNet_.V(In, 0, 0);
            eTone1_ = toneNet_.R(In, W, 1e3);
            eTone2_ = toneNet_.R(W, B, kTonePot);
            toneNet_.C(B, 0, 10e-9);
            toneNet_.R(W, Out, 6.8e3);
            toneNet_.C(Out, 0, 10e-9);
            toneNet_.R(Out, 0, 100e3);
            toneNet_.outVoltage(Out);
        }
        reset();
    }

    void reset() noexcept { in_.reset(); gain_.reset(); clip_.reset(); opAmp_.reset(); out_.reset(); }

    // drive, tone, level: 0..1 knob positions. `ramp` = samples to glide
    void set(double drive, double tone, double level, int ramp) noexcept
    {
        const bool first = drive_ < 0.0;
        if (drive != drive_) {
            gainNet_.setValue(eGain1_, ckt::potR(kGainPot * drive));
            clipNet_.setValue(eGain2_, ckt::potR(kGainPot * (1.0 - drive)) + kFixed);
            ok_ = gain_.compile(gainNet_, T_) && ok_;
            ok_ = clip_.compile(clipNet_, T_) && ok_;
            drive_ = drive;
        }
        if (tone != tone_) {
            toneNet_.setValue(eTone1_, 1e3 + ckt::potR(kTonePot * (1.0 - tone)));
            toneNet_.setValue(eTone2_, ckt::potR(kTonePot * tone));
            ok_ = out_.compile(toneNet_, T_) && ok_;
            tone_ = tone;
        }
        level_.setTarget(-kLevel * level * level, first ? 0 : ramp);   // the second op-amp inverts
    }

    inline double process(double x) noexcept
    {
        double y[1];
        in_.process({ x }, y);
        gain_.process({ y[0] }, y);
        clip_.process({ y[0] }, y);
        out_.process({ opAmp_.mean(y[0]) }, y);
        return y[0] * level_.next();
    }
    bool ok() const noexcept { return ok_; }

    static constexpr double kLevel = 2.0;

private:
    static constexpr double kGainPot = 100e3, kFixed = 9.4e3, kTonePot = 25e3;
    double T_ = 1.0, drive_ = -1.0, tone_ = -1.0;
    bool ok_ = false;
    ckt::Netlist net_, gainNet_, clipNet_, toneNet_;
    int eGain1_ = 0, eGain2_ = 0, eTone1_ = 0, eTone2_ = 0;
    ckt::LinearBlock<1, 1, 1> in_;
    ckt::ClipBlock<3, 1, 1, ckt::OpAmpRails> gain_ { ckt::OpAmpRails(ped::kSwing9V) };
    ckt::ClipBlock<1, 1, 1, ckt::DiodePair> clip_ { ckt::DiodePair(ped::kSiIs, 2.0 * ped::kSiN * ped::kVt) };
    ckt::OpAmpRails opAmp_ { ped::kSwing9V };
    ckt::LinearBlock<2, 1, 1> out_;
    Ramp level_;
};

// ---------------------------------------------------------------------------
// "Golden Blend", after the famous gold overdrive of the nineties. Three ways lead to the
// summing op-amp: the clean lows, the clean signal with its mids lifted (the second half of
// the gain pot takes it back as the gain goes up) and the overdrive, an op-amp that runs into its
// 9 V supply and then two germanium diodes to ground. The op-amps behind it have twice the supply
// voltage and stay clean; the last one carries the treble control.
class GoldenBlend {
public:
    void prepare(double fs) noexcept
    {
        T_ = 1.0 / fs;
        gain_ = treble_ = -1.0;
        {
            ped::inputNet(net_, 10e3, 0.1e-6, 1e6);
            ok_ = in_.compile(net_, T_);
        }
        {
            enum { In = 1, A, P, F, M, Out, L, N = L };
            driveNet_.clear(N);
            driveNet_.V(In, 0, 0);
            driveNet_.C(In, A, 0.1e-6);
            driveNet_.R(A, P, 10e3);
            driveNet_.C(A, P, 68e-9);
            eUpA_ = driveNet_.R(P, 0, 50e3);     // gain pot, first half: from the input to the feedback of the op-amp
            eDownA_ = driveNet_.R(0, F, 52e3);
            driveNet_.R(F, M, 15e3);
            driveNet_.C(F, M, 82e-9);
            driveNet_.R(M, Out, 422e3);
            driveNet_.C(M, Out, 390e-12);
            driveNet_.ampPort(P, M, Out);
            driveNet_.R(A, L, 1.5e3);            // the lows: low-pass, then 15k to the sum
            driveNet_.C(L, 0, 1e-6);
            driveNet_.R(L, 0, 15e3);
            driveNet_.outVoltage(Out);
            driveNet_.outVoltage(L);
        }
        {
            enum { In = 1, Amp, Low, Q, Q1, W, W1, W2, D1, D, D2, R, S, Out, N = Out };
            sumNet_.clear(N);
            sumNet_.V(In, 0, 0);
            sumNet_.V(Amp, 0, 1);
            sumNet_.V(Low, 0, 2);
            sumNet_.R(In, Q, 5.1e3);             // clean signal, gain pot, second half
            sumNet_.C(In, Q, 68e-9);
            sumNet_.R(Q, 0, 1.5e3);
            sumNet_.C(Q, Q1, 390e-9);
            sumNet_.R(Q1, 0, 1e3);
            eUpB_ = sumNet_.R(Q, W, 50e3);
            eDownB_ = sumNet_.R(W, 0, 50e3);
            sumNet_.R(W, S, 27e3);
            sumNet_.C(W, W1, 27e-9);
            sumNet_.R(W1, S, 12e3);
            sumNet_.R(W, W2, 22e3);
            sumNet_.C(W2, R, 2.2e-9);
            sumNet_.C(Amp, D1, 1e-6);            // overdrive with the diodes
            sumNet_.R(D1, D, 1e3);
            sumNet_.R(D, D2, ped::kGeRs);
            sumNet_.port(D2, 0);
            sumNet_.C(D, R, 1e-6);
            sumNet_.R(R, S, 47e3);
            sumNet_.R(Low, S, 15e3);
            sumNet_.opAmp(0, S, Out);
            sumNet_.R(S, Out, 392e3);
            sumNet_.C(S, Out, 820e-12);
            sumNet_.outVoltage(Out);
        }
        {
            enum { In = 1, M, W, A, B, Out, N = Out };
            toneNet_.clear(N);
            toneNet_.port(0, 0);
            toneNet_.V(In, 0, 0);
            toneNet_.R(In, M, 100e3);
            toneNet_.R(M, A, 100e3);
            toneNet_.opAmp(0, M, A);
            eTreble1_ = toneNet_.R(In, W, 6.8e3);
            eTreble2_ = toneNet_.R(W, A, 9.7e3);
            toneNet_.C(W, M, 3.9e-9);
            toneNet_.C(A, B, 4.7e-6);
            toneNet_.R(B, Out, 560.0);
            toneNet_.R(Out, 0, 10e3);            // output pot
            toneNet_.outVoltage(Out);
        }
        reset();
    }

    void reset() noexcept
    {
        in_.reset(); buffer_.reset(); drive_.reset(); clean_.reset(); sum_.reset(); tone_.reset(); opAmp_.reset();
    }

    // gain, treble, output: 0..1 knob positions. `ramp` = samples to glide
    void set(double gain, double treble, double output, int ramp) noexcept
    {
        const bool first = gain_ < 0.0;
        if (gain != gain_) {
            const double up = ckt::potR(100e3 * gain), down = ckt::potR(100e3 * (1.0 - gain));
            driveNet_.setValue(eUpA_, up);
            driveNet_.setValue(eDownA_, down + 2e3);
            sumNet_.setValue(eUpB_, up);
            sumNet_.setValue(eDownB_, down);
            ok_ = drive_.compile(driveNet_, T_) && ok_;
            ok_ = sum_.compile(sumNet_, T_) && ok_;
            gain_ = gain;
        }
        if (treble != treble_) {
            toneNet_.setValue(eTreble1_, 1.8e3 + 10e3 * (1.0 - treble));
            toneNet_.setValue(eTreble2_, 4.7e3 + 10e3 * treble);
            ok_ = tone_.compile(toneNet_, T_) && ok_;
            treble_ = treble;
        }
        out_.setTarget(kOutput * output * output, first ? 0 : ramp);
    }

    inline double process(double x) noexcept
    {
        double y[1], d[2];
        in_.process({ x }, y);
        const double in = buffer_.mean(y[0]);
        drive_.process({ in }, d);
        sum_.process({ clean_.process(in), d[0], d[1] }, y);
        tone_.process({ y[0] }, y);
        return opAmp_.mean(y[0]) * out_.next();
    }
    bool ok() const noexcept { return ok_; }

    static constexpr double kOutput = 1.65;

private:
    double T_ = 1.0, gain_ = -1.0, treble_ = -1.0;
    bool ok_ = false;
    ckt::Netlist net_, driveNet_, sumNet_, toneNet_;
    int eUpA_ = 0, eDownA_ = 0, eUpB_ = 0, eDownB_ = 0, eTreble1_ = 0, eTreble2_ = 0;
    ckt::LinearBlock<1, 1, 1> in_;
    ckt::OpAmpRails buffer_ { ped::kSwing9V };
    ckt::ClipBlock<5, 1, 2, ckt::OpAmpRails> drive_ { ckt::OpAmpRails(ped::kSwing9V) };
    ckt::HalfSample clean_;
    ckt::ClipBlock<7, 3, 1, ckt::DiodePair> sum_ { ckt::DiodePair(ped::kGeIs, ped::kGeN * ped::kVt) };
    ckt::LinearBlock<2, 1, 1> tone_;
    ckt::OpAmpRails opAmp_ { 10.5 };
    Ramp out_;
};

} // namespace bf
