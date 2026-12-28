// Bluesglow – circuit simulation: the iron core of the output transformer
//
// The core is described by the magnetising current for a given flux. An ideal core would need
// a current proportional to the flux (a fixed inductance), a real one
//   * saturates: the current shoots up when a low note at full power drives the flux too far
//   * has hysteresis: the domains of the iron stick a little and let go one after the other.
//     For very small signals nothing lets go, and the inductance is lower than at full level:
//     quiet notes have a little less low bass than loud ones. In between the iron adds a
//     bit of third harmonic, takes some energy per cycle and remembers its last state
//
// The hysteresis is a set of stop operators (Prandtl model): element k follows the flux like a
// spring with stiffness weight[k] until it is stretched by width[k], then it slips. This is
// rate-independent and never gives energy back that was not put in, so it is stable at every
// step size; for small amplitudes it is the Rayleigh law of ferromagnetic materials.
// Eddy currents are a plain resistor in the netlist (PowerBlock).
#pragma once

#include "../MinMax.hpp"

#include <cmath>

namespace bf {
namespace ckt {

struct CoreValues {
    static constexpr int kElements = 4;
    // weight in units of 1 / (full inductance), width in units of the saturation flux
    double weight[kElements] = { 0.12, 0.1, 0.1, 0.1 };
    double width[kElements] = { 0.003, 0.015, 0.06, 0.2 };
    double eddy = 22.0;               // core loss resistance / nominal load
};

class CoreMemory {
public:
    void setup(const CoreValues& c, double invL, double phiS) noexcept
    {
        for (int k = 0; k < N; ++k) {
            k_[k] = c.weight[k] * invL;
            w_[k] = c.width[k] * phiS;
        }
    }
    void reset() noexcept { s_ = State(); }

    // extra magnetising current if the flux moves by d from the last committed state, and its slope
    inline double current(double d, double& slope) const noexcept
    {
        double i = 0.0;
        slope = 0.0;
        for (int k = 0; k < N; ++k) {
            const double x = s_.x[k] + d, held = maxOf(-w_[k], minOf(w_[k], x));
            i += k_[k] * held;
            slope += x == held ? k_[k] : 0.0;   // slipping elements add nothing
        }
        return i;
    }
    void commit(double d) noexcept
    {
        for (int k = 0; k < N; ++k) s_.x[k] = maxOf(-w_[k], minOf(w_[k], s_.x[k] + d));
    }

    struct State { double x[CoreValues::kElements] = {}; };
    const State& state() const noexcept { return s_; }
    void setState(const State& s) noexcept { s_ = s; }

private:
    static constexpr int N = CoreValues::kElements;
    double k_[N] = {}, w_[N] = {};
    State s_;
};

} // namespace ckt
} // namespace bf
