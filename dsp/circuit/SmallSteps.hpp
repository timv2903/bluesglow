// Bluesglow – circuit simulation: samples computed in several small steps
//
// Where a tube or transistor bends the waveform sharply, whole steps make aliasing. Only
// these samples are split up (DKBlock::setSubSteps()).
#pragma once

#include "../MinMax.hpp"

#include <cmath>

namespace bf {
namespace ckt {

// decides which samples are computed in small steps, from how sharply the
// tubes bend the waveform (DKBlock::bend(), in "grid volts"). The threshold
// follows the sharpest bends of the last milliseconds: next to them the small
// ones do not matter. And it rises with the work of the last millisecond
// (Newton iterations per sample and block; at rest it is 1): at a hard attack or with
// noise at full gain nearly every sample has a bend somewhere, and the solver
// needs more iterations anyway. Small steps on top would double the load just
// when it is highest. The notes that follow, where aliasing is heard, get them
struct BendGate {
    static constexpr double kBend = 0.2, kBendRel = 0.02;
    static constexpr double kWorkFree = 2.0, kWorkMax = 4.0, kWorkRise = 6.0;
    double peak = 0.0, keep = 0.999, work = 0.0, workK = 0.01, scale = 1.0;
    void setup(double T, double allowed) noexcept
    {
        scale = 1.0 / allowed;
        keep = std::exp(-T / 0.005);
        workK = 1.0 - std::exp(-T / 0.0007);
        peak = work = 0.0;
    }
    // a circuit starts: the signal jumps in from nowhere, but it is still
    // being faded in. Whole steps will do for the first milliseconds
    void start() noexcept { peak = 1000.0; work = 0.0; }
    inline double threshold() const noexcept { return (kBend + kBendRel * peak) * rise(work); }
    static inline double rise(double work) noexcept
    {
        const double over = work > kWorkFree ? (work - kWorkFree) / (kWorkMax - kWorkFree) : 0.0;
        return 1.0 + kWorkRise * over * over;
    }
    // is an error worth a second go? By the same rule, and the iterations of the first go count at
    // once: at the start of a hard attack the mean does not know of them yet
    inline bool worth(double error, double limit, double iterations) const noexcept
    {
        const double now = work + 0.25 * iterations * scale;
        return now < kWorkMax && error > limit * rise(now);
    }
    // a whole step: true if it is to be repeated in small ones
    inline bool sharp(double bend) noexcept
    {
        const bool yes = didSharp = lead ? lead->didSharp : bend > threshold() && work < kWorkMax;
        peak = maxOf(peak * keep, bend);
        return yes;
    }
    // n small steps, the largest bend among them (n times smaller at a
    // kink): true if whole steps will do again
    inline bool smooth(double bend, int n) noexcept
    {
        bend *= n;
        const bool yes = didSmooth = lead ? lead->didSmooth : bend < 0.5 * threshold() || work >= kWorkMax;
        peak = maxOf(peak * keep, bend);
        return yes;
    }
    // tests: with a lead, its last decisions are followed (each at most one per sample)
    const BendGate* lead = nullptr;
    bool didSharp = false, didSmooth = false;
    // after each sample: the iterations it took per block
    inline void add(double iterations) noexcept { work += workK * (iterations * scale - work); }
};

// runs a block with it: signal and supply in, signal out. The small steps go along a straight
// line from the last input to this one, their mean is the output
template <class Block>
struct Stepper {
    bool fine = false;
    double in = 0.0, out = 0.0, cur = 0.0;   // cur: mean supply current
    typename Block::Saved saved;
    BendGate gate;

    void reset(Block& b) noexcept { b.setFine(fine = false); in = out = 0.0; gate.start(); }
    inline double process(Block& b, double x, double bplus) noexcept
    {
        double y = 0.0;
        const int n = b.subSteps();
        const long long it0 = b.dk().work();
        if (!fine) {
            if (n > 1) b.save(saved);
            const double o = b.process(x, bplus);
            if (gate.sharp(b.bend()) && n > 1) {
                b.restore(saved);
                b.setFine(fine = true);
            } else {
                y = 0.5 * (out + o);
                out = o;
                cur = b.current();
            }
        }
        if (fine) {
            const double inv = 1.0 / n;
            double bend = 0.0;
            cur = 0.0;
            for (int k = 1; k <= n; ++k) {
                const double o = b.process(in + k * inv * (x - in), bplus);
                y += 0.5 * inv * (out + o);
                out = o;
                cur += inv * b.current();
                bend = maxOf(bend, b.bend());
            }
            if (gate.smooth(bend, n)) b.setFine(fine = false);
        }
        gate.add(static_cast<double>(b.dk().work() - it0));
        in = x;
        return y;
    }
};

} // namespace ckt
} // namespace bf
