// Bluesglow – circuit simulation: real-time nonlinear state-space solver
//
// Runs a circuit compiled by Netlist (see Netlist.hpp) sample by sample.
// The nonlinear equation v = p + F i(v) is solved with Newton's method. Three
// things keep it cheap (6.0):
//  - it is solved for the port currents, (I - J F) w = J (p + F i - v): ports
//    without current (cut-off grids, most of the time) drop out, which turns
//    the 6 x 6 system of the phase inverter into 4 x 4 or less. Each case has code of
//    its own, unrolled for the ports that are left (8.1, see PortSolver.hpp)
//  - it starts from the extrapolated port voltages or, when they do not move
//    smoothly, from the circuit linearised at the last sample
//  - a step that is small in terms of the tube curves is the last one, since
//    the error left is second order in it; the currents after it follow from
//    the linear solution, without evaluating the tubes again
// This takes 1.0-1.8 iterations per sample. Against a fully converged
// solution (setExact) the output differs by less than -85 dB.
//
// A sample in which a waveform bends sharply (a tube cuts off, a grid starts to
// conduct) can be computed in several smaller steps (6.1): setSubSteps() builds
// the matrices for the smaller step as well, setFine() switches over between two
// samples (the states are converted), bend() tells how sharp the last step was
// and save() / restore() take a step back.
//
// The device (tubes) is a template parameter so that its model is inlined
// into the solver loop:
//
//   struct Device {
//       void eval(const double* v, double* i, double* J) noexcept;  // J: P x P, row-major, dI/dv
//       void commit(const double* v) noexcept;                       // after each sample (memory)
//       void reset() noexcept;
//       // optional:
//       static constexpr bool nz(int k, int b);       // structure of J; eval may leave the zeros unwritten
//       double stepSize(const double* d);             // Newton step in "grid volts" (default: largest element)
//       double push(int k);                           // see HasPush
//   };
#pragma once

#include "../MinMax.hpp"
#include "Netlist.hpp"
#include "PortSolver.hpp"

#include <cmath>
#include <cstring>
#include <utility>

namespace bf {
namespace ckt {

// y = M x for a fixed R x C matrix, stored in blocks of four rows, and one of two for the rest
template <int R, int C>
struct PackedMatrix {
    static constexpr int H = (R + 1) / 2, kBlocks = H / 2, RR = 2 * H;
    alignas(16) Vec2 m[kBlocks > 0 ? kBlocks : 1][C][2] = {}, rest[C] = {};

    void set(int r, int c, double v) noexcept { (r / 4 < kBlocks ? m[r / 4][c][(r % 4) / 2] : rest[c])[r % 2] = v; }
    void clear() noexcept
    {
        for (int b = 0; b < kBlocks; ++b)
            for (int c = 0; c < C; ++c) m[b][c][0] = m[b][c][1] = Vec2 { 0.0, 0.0 };
        for (int c = 0; c < C; ++c) rest[c] = Vec2 { 0.0, 0.0 };
    }
    // y += (column c) f
    inline void addColumn(int c, double f, Vec2* y) const noexcept
    {
        const Vec2 ff = { f, f };
        for (int b = 0; b < kBlocks; ++b) { y[2 * b] += m[b][c][0] * ff; y[2 * b + 1] += m[b][c][1] * ff; }
        if constexpr (H % 2 != 0) y[H - 1] += rest[c] * ff;
    }
    inline void mul(const double* x, Vec2* y) const noexcept
    {
        for (int b = 0; b < kBlocks; ++b) {
            Vec2 s0 = { 0.0, 0.0 }, s1 = s0;
            for (int c = 0; c < C; ++c) {
                const Vec2 xc = { x[c], x[c] };
                s0 += m[b][c][0] * xc;
                s1 += m[b][c][1] * xc;
            }
            y[2 * b] = s0;
            y[2 * b + 1] = s1;
        }
        if constexpr (H % 2 != 0) {
            Vec2 s0 = { 0.0, 0.0 };
            for (int c = 0; c < C; ++c) s0 += rest[c] * Vec2 { x[c], x[c] };
            y[H - 1] = s0;
        }
    }
};

template <class Dev, class = void>
struct HasStepSize { static constexpr bool value = false; };
template <class Dev>
struct HasStepSize<Dev, decltype(void(std::declval<const Dev&>().stepSize(static_cast<const double*>(nullptr))))> {
    static constexpr bool value = true;
};

template <class Dev>
inline double devStepSize(const Dev& dev, const double* d, double largest) noexcept
{
    if constexpr (HasStepSize<Dev>::value) return dev.stepSize(d);
    else { (void)dev; (void)d; return largest; }
}

// optional device function push(k): how much the current of port k changes because
// an input of the device itself (not a port) has moved since the last evaluation
template <class Dev, class = void>
struct HasPush { static constexpr bool value = false; };
template <class Dev>
struct HasPush<Dev, decltype(void(std::declval<const Dev&>().push(0)))> { static constexpr bool value = true; };

template <class Dev>
inline double devPush(const Dev& dev, int k) noexcept
{
    if constexpr (HasPush<Dev>::value) return dev.push(k);
    else { (void)dev; (void)k; return 0.0; }
}

// solve J d = r for small P (partial pivoting); J and r are destroyed
template <int P>
inline bool solveSmall(double (&J)[P][P], double (&r)[P], double (&d)[P]) noexcept
{
    for (int c = 0; c < P; ++c) {
        int piv = c;
        double best = std::fabs(J[c][c]);
        for (int k = c + 1; k < P; ++k)
            if (std::fabs(J[k][c]) > best) { best = std::fabs(J[k][c]); piv = k; }
        if (!(best > 1e-300)) return false;
        if (piv != c) {
            for (int k = 0; k < P; ++k) { const double t = J[c][k]; J[c][k] = J[piv][k]; J[piv][k] = t; }
            const double t = r[c]; r[c] = r[piv]; r[piv] = t;
        }
        const double inv = 1.0 / J[c][c];
        for (int k = c + 1; k < P; ++k) {
            const double f = J[k][c] * inv;
            for (int j = c + 1; j < P; ++j) J[k][j] -= f * J[c][j];
            r[k] -= f * r[c];
        }
    }
    for (int c = P - 1; c >= 0; --c) {
        double s = r[c];
        for (int j = c + 1; j < P; ++j) s -= J[c][j] * d[j];
        d[c] = s / J[c][c];
    }
    return true;
}

// SM: maximum number of states (the netlist may have fewer), P ports,
// U inputs, O outputs
template <int SM, int P, int U, int O>
class DKBlock {
public:
    static constexpr int SS = SM > 0 ? SM : 1;
    static constexpr int kMaxIter = 24;
    static constexpr int kMaxFollow = 400;        // iterations of follow()
    static constexpr double kExactTol = 1e-9;
    static constexpr double kStepLimit = 200.0;   // volts per Newton step
    static constexpr double kPredictLimit = 100.0;   // volts, see process()
    static constexpr double kSmooth = 0.03;       // volts, see process()
    static constexpr double kQuickStep = 0.05;    // "grid volts": a smaller step is the last one

    // number of small steps a sample can be split into (1: never). Before compile()
    void setSubSteps(int n) noexcept
    {
        sub_ = n < 1 ? 1 : n;
        fine_ = false;
    }

    // (re)builds the matrices for time step T; the states are kept
    bool compile(Netlist& net, double T) noexcept
    {
        S = net.numStates();
        look_.ready = false;
        bool ok = S <= SM && compileRate(net, T, rate_[0]);
        // the small steps only when they are needed: not while settling, for
        // instance, and not for each position of a moving knob
        T_ = T;
        fineReady_ = false;
        if (fine_) ok = ok && prepareFine(net);
        ok = ok && net.compileDC<SS, P, U, O>(Edc_, Fdc_, Xu_, Xp_, Yu_, Yp_);
        for (int s = 0; s < S; ++s) isCap_[s] = net.stateElement(s).type == ElType::C;
        compiled_ = ok;
        return ok;
    }

    // small steps (T / sub steps) from the next sample on, or whole ones again.
    // The states are sums of voltage and current of an element, weighted with
    // the step size: taken apart with the help of the state before
    void setFine(bool on, Netlist& net) noexcept
    {
        if (on == fine_ || sub_ < 2) return;
        if (on && !fineReady_) compiled_ = prepareFine(net) && compiled_;
        const double k = on ? sub_ : 1.0 / sub_;
        for (int s = 0; s < S; ++s) {
            const double sum = 0.5 * (x_[s] + xOld_[s]), dif = 0.5 * (x_[s] - xOld_[s]);
            // capacitor: sum = g v, dif = i; inductor: sum = i, dif = g v
            x_[s] = isCap_[s] ? k * sum + dif : sum + dif / k;
            xOld_[s] = isCap_[s] ? k * sum - dif : sum - dif / k;
        }
        for (int a = 0; a < P; ++a) vPrev2_[a] = v_[a] - (v_[a] - vPrev2_[a]) / k;
        fine_ = on;
        relin_ = linOk_ || relin_;   // the factors belong to the other matrices, the tubes are the same
        linOk_ = false;
    }
    bool fine() const noexcept { return fine_; }
    int subSteps() const noexcept { return sub_; }
    // how sharply the tubes bent the waveform in the last step, in "grid volts":
    // the distance to the solution of the circuit linearised one step before, and
    // at most the second difference of the port voltages. Unknown (0) right after
    // a step back
    double bend() const noexcept { return bend_; }

    // one step back: the state before the last step is still there (xOld_,
    // vPrev2_), only what lies before that has to be saved. Not for blocks
    // without predictor (pPrev_ is not restored)
    struct Saved { double xOld[SS], vPrev2[P], iPrev[(P + 1) / 2 * 2], J[P][P]; bool lin = false; };
    void save(Saved& o) const noexcept
    {
        for (int s = 0; s < SS; ++s) o.xOld[s] = xOld_[s];
        for (int a = 0; a < P; ++a) o.vPrev2[a] = vPrev2_[a];
        o.lin = rough_ && linOk_;   // while all is smooth, a step back is unlikely
        if (o.lin) {
            std::memcpy(o.J, J_, sizeof J_);
            std::memcpy(o.iPrev, iPrev_, sizeof iPrev_);
        }
    }
    void restore(const Saved& o) noexcept
    {
        for (int s = 0; s < SS; ++s) { x_[s] = xOld_[s]; xOld_[s] = o.xOld[s]; }
        for (int a = 0; a < P; ++a) { v_[a] = vPrev2_[a]; vPrev2_[a] = o.vPrev2[a]; }
        linOk_ = false;
        relin_ = o.lin;   // the linearisation before the step taken back
        if (o.lin) {
            std::memcpy(J_, o.J, sizeof J_);
            std::memcpy(iPrev_, o.iPrev, sizeof iPrev_);
        }
        restored_ = true;
        look_.ready = false;
    }

    // finds the quiescent operating point for the inputs u (supply voltages,
    // signal 0) and sets all states to it. Returns false if it fails to converge.
    // warm: start from the last operating point without source stepping
    // (for small changes of the inputs, e.g. inside an outer iteration)
    template <class Dev>
    bool initDC(Dev& dev, const double (&u)[U], bool warm = false) noexcept
    {
        dev.reset();
        double v[P] = {}, i[P] = {}, J[P][P];
        if (warm)
            for (int a = 0; a < P; ++a) v[a] = v_[a];
        bool ok = true;
        const int kSteps = warm ? 1 : 24;   // source stepping: ramp the supplies up
        for (int step = 1; step <= kSteps; ++step) {
            double us[U];
            const double s = static_cast<double>(step) / kSteps;
            for (int k = 0; k < U; ++k) us[k] = u[k] * s;
            bool conv = false;
            for (int it = 0; it < 200 && !conv; ++it) {
                dev.eval(v, i, &J[0][0]);
                for (int a = 0; a < P; ++a)
                    for (int b = 0; b < P; ++b)
                        if (!devNz<Dev>(a, b)) J[a][b] = 0.0;
                double r[P] = {}, Jm[P][P] = {}, d[P] = {};
                for (int a = 0; a < P; ++a) {
                    double pa = 0.0;
                    for (int k = 0; k < U; ++k) pa += Edc_[a][k] * us[k];
                    double fi = 0.0;
                    for (int k = 0; k < P; ++k) fi += Fdc_[a][k] * i[k];
                    r[a] = -(pa + fi - v[a]);
                    for (int b = 0; b < P; ++b) {
                        double sum = 0.0;
                        for (int k = 0; k < P; ++k) sum += Fdc_[a][k] * J[k][b];
                        Jm[a][b] = sum - (a == b ? 1.0 : 0.0);
                    }
                }
                if (!solveSmall<P>(Jm, r, d)) { ok = false; break; }
                double mx = 0.0;
                for (int a = 0; a < P; ++a) mx = maxOf(mx, std::fabs(d[a]));
                const double lim = 20.0;   // volts per iteration
                const double sc = mx > lim ? lim / mx : 1.0;
                for (int a = 0; a < P; ++a) v[a] += sc * d[a];
                conv = mx < 1e-7;
            }
            if (!conv) ok = false;
        }
        dev.eval(v, i, &J[0][0]);
        // states from the DC solution. The unused ones (the netlist may have
        // fewer than SM) take part in the matrix products: nothing of an
        // earlier life of this block may stay in them
        for (int s = S; s < SS; ++s) x_[s] = xOld_[s] = 0.0;
        for (int s = 0; s < S; ++s) {
            double val = 0.0;
            for (int k = 0; k < U; ++k) val += Xu_[s][k] * u[k];
            for (int k = 0; k < P; ++k) val += Xp_[s][k] * i[k];
            x_[s] = xOld_[s] = isCap_[s] ? rate().g[s] * val : val;   // capacitor: x = g v, inductor: x = i
        }
        for (int a = 0; a < P; ++a) {
            v_[a] = vPrev2_[a] = v[a];
            iPrev_[a] = i[a];
            double fi = 0.0;
            for (int k = 0; k < P; ++k) fi += rate().F[a][k] * i[k];
            pPrev_[a] = v[a] - fi;
        }
        for (int o = 0; o < O; ++o) {
            double val = 0.0;
            for (int k = 0; k < U; ++k) val += Yu_[o][k] * u[k];
            for (int k = 0; k < P; ++k) val += Yp_[o][k] * i[k];
            yDc_[o] = val;
        }
        dev.commit(v);
        // make p consistent with the transient matrices (same operating point)
        for (int a = 0; a < P; ++a) {
            double pa = 0.0;
            for (int s = 0; s < S; ++s) pa += rate().D[a][s] * x_[s];
            for (int k = 0; k < U; ++k) pa += rate().E[a][k] * u[k];
            pPrev_[a] = pa;
        }
        dcOk_ = ok;
        linOk_ = relin_ = restored_ = false;
        return ok;
    }

    // changes a device parameter (change(), e.g. worn tubes) without the
    // thump of all capacitors recharging to the new operating point: the DC
    // solution is computed before and after the change and the states are
    // shifted by the difference, the signal riding on them is kept. Only for
    // devices without internal memory (reset()/commit() do nothing).
    template <class Dev, class Change>
    bool rebias(Dev& dev, const double (&u)[U], Change&& change, int out = -1, double* dOut = nullptr) noexcept
    {
        double x0[SS], w0[SS], v0[P], q0[P], p0[P], xo[SS], vo[P], qo[P], po[P];
        for (int s = 0; s < S; ++s) { x0[s] = x_[s]; w0[s] = xOld_[s]; }
        for (int a = 0; a < P; ++a) { v0[a] = v_[a]; q0[a] = vPrev2_[a]; p0[a] = pPrev_[a]; }
        bool ok = initDC(dev, u, true);
        const double y0 = out >= 0 ? yDc_[out] : 0.0;
        for (int s = 0; s < S; ++s) xo[s] = x_[s];
        for (int a = 0; a < P; ++a) { vo[a] = v_[a]; qo[a] = vPrev2_[a]; po[a] = pPrev_[a]; }
        change();
        ok = initDC(dev, u, true) && ok;
        if (dOut) *dOut = ok && out >= 0 ? yDc_[out] - y0 : 0.0;   // change of that DC output
        if (ok) {
            for (int s = 0; s < S; ++s) { const double dx = x_[s] - xo[s]; x_[s] = x0[s] + dx; xOld_[s] = w0[s] + dx; }
            for (int a = 0; a < P; ++a) {
                v_[a] = v0[a] + v_[a] - vo[a];
                vPrev2_[a] = q0[a] + vPrev2_[a] - qo[a];
                pPrev_[a] = p0[a] + pPrev_[a] - po[a];
            }
        } else {   // no DC solution: keep the states, the change still applies
            for (int s = 0; s < S; ++s) { x_[s] = x0[s]; xOld_[s] = w0[s]; }
            for (int a = 0; a < P; ++a) { v_[a] = v0[a]; vPrev2_[a] = q0[a]; pPrev_[a] = p0[a]; }
        }
        dcOk_ = true;
        return ok;
    }

    // the first N outputs after the next step with the inputs u, as far as they can be known
    // before it: the tubes linearised where they are now. dy: how much they change with something that
    // is still open: with the input k (-1: none), and with currents that the inputs of the device
    // add (push). For loops that go through several blocks and are to be solved without a delay (the feedback
    // of a power amp). ports: their voltages now and then, where the caller knows better how far they can go
    template <int N, class Dev>
    inline void lookAhead(const Dev& dev, const double (&u)[U], int k, const double (&push)[P], double (&y)[N], double (&dy)[N],
                          double (*ports)[P] = nullptr) noexcept
    {
        relinearise<Dev>();
        const Rate& R = rate();
        double z[SS + U];
        for (int s = 0; s < SS; ++s) z[s] = x_[s];
        for (int n = 0; n < U; ++n) z[SS + n] = look_.u[n] = u[n];
        R.mp.mul(z, look_.p);   // process() goes on from here
        R.mx.mul(z, look_.q);
        look_.ready = true;
        look_.input = k;
        look_.along = 0.0;
        look_.solved = linOk_;
        // both at once, in pairs: the step itself, and what is open. No linearisation at hand: the
        // tubes go on drawing what they do now
        alignas(16) double g[2 * P], add[2 * P], w[2 * P] = {};
        for (int a = 0; a < P; ++a) {
            g[2 * a] = look_.p[a / 2][a % 2] - pPrev_[a];
            g[2 * a + 1] = k >= 0 ? R.E[a][k] : 0.0;
            add[2 * a] = devPush<Dev>(dev, a);
            add[2 * a + 1] = push[a];
        }
        if (linOk_) PortSolver<Dev, P>::solveTwo(J_, R.port, lu_, g, add, w, look_.d);
        for (int o = 0; o < N; ++o) {
            double v = look_.q[(SS + o) / 2][(SS + o) % 2], dv = k >= 0 ? R.H[o][k] : 0.0;
            for (int a = 0; a < P; ++a) { v += R.K[o][a] * (iPrev_[a] + w[2 * a]); dv += R.K[o][a] * w[2 * a + 1]; }
            y[o] = v;
            dy[o] = dv;
        }
        if (ports)
            for (int a = 0; a < P; ++a) { ports[0][a] = v_[a]; ports[1][a] = v_[a] + (linOk_ ? look_.d[2 * a] : 0.0); }
    }
    // how far the open thing has gone, for the start of the next step (an input counts by itself). known:
    // nothing else has changed
    void lookAlong(double along, bool known) noexcept
    {
        look_.along = along;
        look_.solved = look_.solved && known;
    }
    // the slope alone, after a step
    template <int N, class Dev>
    void lookSlope(int k, const double (&push)[P], double (&dy)[N]) const noexcept
    {
        const Rate& R = rate();
        alignas(16) double g[PP] = {}, d[PP] = {}, w[PP] = {};
        if (k >= 0)
            for (int a = 0; a < P; ++a) g[a] = R.E[a][k];
        if (linOk_) PortSolver<Dev, P>::solve(J_, R.port, lu_, g, push, w, d);
        for (int o = 0; o < N; ++o) {
            double v = k >= 0 ? R.H[o][k] : 0.0;
            for (int a = 0; a < P; ++a) v += R.K[o][a] * w[a];
            dy[o] = v;
        }
    }

    template <class Dev>
    inline void process(Dev& dev, const double (&u)[U], double (&y)[O]) noexcept
    {
        const Rate& R = rate();
        // linear part of the port voltages, next states and outputs in one go
        alignas(16) Vec2 pv[MP::RR / 2], qv[MX::RR / 2], cv[MX::RR / 2];
        const bool looked = look_.ready && look_.solved;
        if (look_.ready) {   // mostly done by lookAhead()
            look_.ready = false;
            if (look_.input >= 0) look_.along = u[look_.input] - look_.u[look_.input];
            for (int h = 0; h < MP::RR / 2; ++h) pv[h] = look_.p[h];
            for (int h = 0; h < MX::RR / 2; ++h) qv[h] = look_.q[h];
            for (int k = 0; k < U; ++k) {
                const double du = u[k] - look_.u[k];
                if (du == 0.0) continue;
                R.mp.addColumn(SS + k, du, pv);
                R.mx.addColumn(SS + k, du, qv);
            }
        } else {
            double z[SS + U];
            for (int k = 0; k < SS; ++k) z[k] = x_[k];
            for (int k = 0; k < U; ++k) z[SS + k] = u[k];
            R.mp.mul(z, pv);
            R.mx.mul(z, qv);
        }
        Vec2* const last = asVec(v_);
        Vec2* const last2 = asVec(vPrev2_);
        Vec2* const pLast = asVec(pPrev_);

        alignas(16) double v[PP] = {}, i[PP] = {}, g[PP] = {}, d[PP] = {}, w[PP] = {};
        Vec2* const vv = asVec(v);
        Vec2* const gv = asVec(g);
        for (int h = 0; h < H; ++h) vv[h] = predictor_ ? last[h] + (last[h] - last2[h]) : last[h] + (pv[h] - pLast[h]);
        // While the voltages move smoothly the extrapolation is close enough.
        // Otherwise (attacks, clipping) ask the circuit linearised at the last
        // sample where the new input takes it - unless that is far off, because
        // a grid was cut off then and its current is missing in the prediction.
        // After lookAhead() the answer is there already
        alignas(16) double vLin[PP] = {};
        bool haveLin = false;
        relinearise<Dev>();
        if (looked || (rough_ && predictor_ && linOk_)) {
            double reach = 0.0;
            if (looked) {
                for (int a = 0; a < P; ++a) d[a] = look_.d[2 * a] + look_.along * look_.d[2 * a + 1];
            } else {
                double push[P];
                for (int h = 0; h < H; ++h) gv[h] = pv[h] - pLast[h];
                for (int a = 0; a < P; ++a) push[a] = devPush<Dev>(dev, a);
                PortSolver<Dev, P>::solve(J_, R.port, lu_, g, push, w, d);
            }
            for (int a = 0; a < P; ++a) reach = maxOf(reach, std::fabs(d[a]));
            haveLin = true;
            for (int a = 0; a < P; ++a) vLin[a] = v_[a] + d[a];
            if (reach < kPredictLimit)
                for (int a = 0; a < P; ++a) v[a] = vLin[a];
        }

        // Newton's method, solved for the port currents: with i' = J (v' - v) + i
        // and v' = p + F i' the correction w = i' - i follows from
        // (I - J F) w = J (p + F i - v)
        int it = 0, need = 0;   // need: iterations without setExact()
        double vOld[P] = {}, dOld[P] = {}, rOld = 1e300, scOld = 1.0, mxOld = 0.0;
        for (;;) {
            dev.eval(v, i, &J_[0][0]);
            for (int h = 0; h < H; ++h) gv[h] = pv[h] - vv[h];
            R.port.add(i, g);
            double rn = 0.0;
            if (damping_)
                for (int a = 0; a < P; ++a) rn += g[a] * g[a];
            // damping: if the last step made the residual (L2) worse, go back half way
            // (only after large steps: near the solution Newton converges anyway)
            if (damping_ && rn > rOld && mxOld * scOld > 0.5 && it < kMaxIter - 1) {
                scOld *= 0.5;
                for (int a = 0; a < P; ++a) v[a] = vOld[a] + scOld * dOld[a];
                ++it;
                continue;
            }
            linOk_ = PortSolver<Dev, P>::step(J_, R.port, lu_, g, w, d);
            if (!linOk_) {
                if (!solvePivoted<Dev>(g, w)) break;
                for (int h = 0; h < H; ++h) asVec(d)[h] = gv[h];
                R.port.add(w, d);
            }
            double mx = 0.0;
            for (int a = 0; a < P; ++a) mx = maxOf(mx, std::fabs(d[a]));
            double sc = mx > kStepLimit ? kStepLimit / mx : 1.0;
            // a step that goes back most of the last one: Newton jumps to and
            // fro across a sharp knee; halving the steps ends that
            if (it >= 2 && mx > 1e-2) {
                double dd = 0.0, oo = 0.0;
                for (int a = 0; a < P; ++a) { dd += d[a] * dOld[a]; oo += dOld[a] * dOld[a]; }
                if (dd < -0.25 * oo * scOld) sc *= 0.5;
            }
            // the error left after a step is ~ curvature x step^2
            const bool tiny = sc == 1.0 && devStepSize<Dev>(dev, d, mx) < kQuickStep;
            for (int a = 0; a < P; ++a) { vOld[a] = v[a]; dOld[a] = d[a]; v[a] += sc * d[a]; }
            rOld = rn;
            scOld = sc;
            mxOld = mx;
            ++it;
            if (need == 0 && (tiny || mx < tol_)) need = it;
            if (exact_ ? mx < kExactTol : need > 0) {
                for (int a = 0; a < P; ++a) i[a] += w[a];   // the currents at the corrected v
                break;
            }
            if (it >= kMaxIter) {   // lost: a grid swings by hundreds of volts within one coarse step
                double pp[P];
                for (int a = 0; a < P; ++a) pp[a] = pv[a / 2][a % 2];
                if (!follow(dev, pp, v, i, it)) ++nonConverged_;
                linOk_ = false;
                break;
            }
        }
        iterations_ += it;
        work_ += need > 0 ? need : it;
        ++samples_;

        R.mc.mul(i, cv);
        for (int k = 0; k < MX::RR / 2; ++k) qv[k] += cv[k];
        for (int a = 0; a < SS; ++a) { xOld_[a] = x_[a]; x_[a] = qv[a / 2][a % 2]; }
        for (int o = 0; o < O; ++o) y[o] = qv[(SS + o) / 2][(SS + o) % 2];
        double bend = 0.0;   // how far off the extrapolation was
        for (int h = 0; h < H; ++h) {
            asVec(d)[h] = vv[h] - last[h] - last[h] + last2[h];
            last2[h] = last[h]; last[h] = vv[h]; pLast[h] = pv[h]; asVec(iPrev_)[h] = asVec(i)[h];
        }
        for (int a = 0; a < P; ++a) bend = maxOf(bend, std::fabs(d[a]));
        rough_ = bend > kSmooth;
        // sharp or just fast? Where the linearised circuit got it right, the tubes
        // did not bend anything: what counts is how far the solution is off it
        if (haveLin) {
            double mx = 0.0;
            for (int a = 0; a < P; ++a) { vLin[a] = v[a] - vLin[a]; mx = maxOf(mx, std::fabs(vLin[a])); }
            bend_ = minOf(devStepSize<Dev>(dev, d, bend), devStepSize<Dev>(dev, vLin, mx));
        } else {
            bend_ = restored_ ? 0.0 : devStepSize<Dev>(dev, d, bend);
        }
        restored_ = false;
        dev.commit(v);
    }

    void setTolerance(double t) noexcept { tol_ = t; }
    // iterate until nothing changes any more: the reference for the tests
    void setExact(bool on) noexcept { exact_ = on; }
    void setPredictor(int m) noexcept { predictor_ = m; }
    // residual-based step damping: helps stiff blocks (push-pull stage with
    // its tightly coupled transformer), slows down the others
    void setDamping(bool on) noexcept { damping_ = on; }

    // a non-finite state (should never happen) resets the circuit to its operating point
    bool finite() const noexcept
    {
        for (int a = 0; a < S; ++a) if (!std::isfinite(x_[a])) return false;
        for (int a = 0; a < P; ++a) if (!std::isfinite(v_[a])) return false;
        return true;
    }

    bool compiled() const noexcept { return compiled_; }
    bool dcConverged() const noexcept { return dcOk_; }
    double dcOutput(int o) const noexcept { return yDc_[o]; }
    double portVoltage(int a) const noexcept { return v_[a]; }
    double portCurrent(int a) const noexcept { return iPrev_[a]; }
    // capacitors and inductors in the last step, by their state: the states are sums of
    // voltage and current, see setFine()
    double capVoltage(int s) const noexcept { return 0.5 * (x_[s] + xOld_[s]) / rate().g[s]; }
    // charges a capacitor by dv more, without any current in the circuit
    void chargeCap(int s, double dv) noexcept
    {
        const double dx = rate().g[s] * dv;
        x_[s] += dx;
        xOld_[s] += dx;
    }
    double coilCurrent(int s) const noexcept { return 0.5 * (x_[s] + xOld_[s]); }
    double coilVoltage(int s) const noexcept { return 0.5 * (x_[s] - xOld_[s]) / rate().g[s]; }
    long long iterations() const noexcept { return iterations_; }
    // the same, but not more with setExact(): what the small steps are decided on
    long long work() const noexcept { return work_; }
    long long samples() const noexcept { return samples_; }
    long long nonConverged() const noexcept { return nonConverged_; }
    void resetStats() noexcept { iterations_ = samples_ = nonConverged_ = 0; }

    int numStates() const noexcept { return S; }

private:
    static constexpr int H = PortMatrix<P>::H, PP = PortMatrix<P>::PP;   // the ports in vectors of two
    using MP = PackedMatrix<P, SS + U>;       // [D E]: port voltages
    using MX = PackedMatrix<SS + O, SS + U>;  // [A B; G H]: states, then outputs
    using MC = PackedMatrix<SS + O, P>;       // [C; K]: the same from the port currents

    // the discrete-time system for one step size
    struct Rate {
        MP mp;
        MX mx;
        MC mc;
        double D[P][SS] = {}, E[P][U] = {}, F[P][P] = {};
        double H[O][U] = {}, K[O][P] = {};
        double g[SS] = {};   // companion conductances
        PortMatrix<P> port;  // F
    };

    // the step size has changed: the last linearisation for the new one
    template <class Dev>
    BF_ALWAYS_INLINE inline void relinearise() noexcept
    {
        if (!relin_) return;
        const Rate& R = rate();
        linOk_ = PortSolver<Dev, P>::factor(J_, R.port, lu_);
        relin_ = false;
        alignas(16) double f[PP] = {};
        R.port.add(iPrev_, f);
        for (int a = 0; a < P; ++a) pPrev_[a] = v_[a] - f[a];
    }
    bool prepareFine(Netlist& net) noexcept { return fineReady_ = compileRate(net, T_ / sub_, rate_[1]); }
    const Rate& rate() const noexcept { return rate_[fine_ ? 1 : 0]; }
    bool compileRate(Netlist& net, double T, Rate& r) noexcept
    {
        double A[SS][SS] = {}, B[SS][U] = {}, C[SS][P] = {}, G[O][SS] = {};
        const bool ok = net.compile<SS, P, U, O>(T, A, B, C, r.D, r.E, r.F, G, r.H, r.K);
        for (int s = 0; s < S; ++s) r.g[s] = Netlist::companion(net.stateElement(s), T);
        r.mp.clear(); r.mx.clear(); r.mc.clear();
        for (int a = 0; a < P; ++a) {
            for (int k = 0; k < S; ++k) r.mp.set(a, k, r.D[a][k]);
            for (int k = 0; k < U; ++k) r.mp.set(a, SS + k, r.E[a][k]);
        }
        for (int a = 0; a < S; ++a) {
            for (int k = 0; k < S; ++k) r.mx.set(a, k, A[a][k]);
            for (int k = 0; k < U; ++k) r.mx.set(a, SS + k, B[a][k]);
            for (int k = 0; k < P; ++k) r.mc.set(a, k, C[a][k]);
        }
        for (int o = 0; o < O; ++o) {
            for (int k = 0; k < S; ++k) r.mx.set(SS + o, k, G[o][k]);
            for (int k = 0; k < U; ++k) r.mx.set(SS + o, SS + k, r.H[o][k]);
            for (int k = 0; k < P; ++k) r.mc.set(SS + o, k, r.K[o][k]);
        }
        r.port.set(r.F);
        return ok;
    }

    // The way out when Newton's method does not find the solution for p: go there from the
    // last sample, whose solution is known, in steps as large as it can follow. Without this
    // the block carried on with currents that belong to no solution, and pumped itself up to
    // millions of volts. If even that fails, the tubes keep the currents of the last sample
    template <class Dev>
    bool follow(Dev& dev, const double (&p)[P], double* v, double* i, int& it) noexcept
    {
        const Rate& R = rate();
        double p0[P], at[P];
        alignas(16) double g[PP] = {}, w[PP] = {}, d[PP] = {};
        const auto drops = [&](int a, const double* c) {
            double s = 0.0;
            for (int k = 0; k < P; ++k) s += R.F[a][k] * c[k];
            return s;
        };
        dev.eval(v_, i, &J_[0][0]);
        for (int a = 0; a < P; ++a) { at[a] = v_[a]; p0[a] = v_[a] - drops(a, i); }
        double done = 0.0, h = 0.25;
        for (const int last = it + kMaxFollow; done < 1.0 && h > 1e-6 && it < last;) {
            const double to = minOf(done + h, 1.0);
            for (int a = 0; a < P; ++a) v[a] = at[a];
            bool ok = false;
            for (int n = 0; n < 8 && !ok; ++n) {
                dev.eval(v, i, &J_[0][0]);
                for (int a = 0; a < P; ++a) g[a] = p0[a] + to * (p[a] - p0[a]) + drops(a, i) - v[a];
                if (!PortSolver<Dev, P>::step(J_, R.port, lu_, g, w, d) && !solvePivoted<Dev>(g, w)) break;
                double mx = 0.0;
                for (int a = 0; a < P; ++a) { d[a] = g[a] + drops(a, w); mx = maxOf(mx, std::fabs(d[a])); }
                if (!(mx < 1e6)) break;
                for (int a = 0; a < P; ++a) v[a] += d[a];
                ++it;
                ok = mx < 1e-4;
            }
            if (ok) {
                for (int a = 0; a < P; ++a) { i[a] += w[a]; at[a] = v[a]; }
                done = to;
                h *= 2.0;
            } else {
                h *= 0.25;
            }
        }
        if (done >= 1.0) return true;
        for (int a = 0; a < P; ++a) { i[a] = iPrev_[a]; v[a] = p[a] + drops(a, iPrev_); }
        return false;
    }

    // one Newton step with partial pivoting (never needed so far)
    template <class Dev>
    bool solvePivoted(const double* g, double* w) const noexcept
    {
        double M[P][P], r[P];
        for (int a = 0; a < P; ++a) {
            r[a] = 0.0;
            for (int k = 0; k < P; ++k) if (devNz<Dev>(a, k)) r[a] += J_[a][k] * g[k];
            for (int b = 0; b < P; ++b) {
                M[a][b] = a == b ? 1.0 : 0.0;
                for (int k = 0; k < P; ++k) if (devNz<Dev>(a, k)) M[a][b] -= J_[a][k] * rate().F[k][b];
            }
        }
        double q[P] = {};
        if (!solveSmall<P>(M, r, q)) return false;
        for (int a = 0; a < P; ++a) w[a] = q[a];
        return true;
    }

    double J_[P][P] = {};      // Jacobian at the last iteration
    PortFactors<P> lu_;        // the factors that belong to it
    alignas(16) double iPrev_[PP] = {};   // port currents of the last sample
    // see lookAhead(). d: the change of the port voltages, and with each unit of what is open, in pairs
    struct Look {
        alignas(16) Vec2 p[MP::RR / 2], q[MX::RR / 2];
        alignas(16) double d[2 * P];
        double u[U], along = 0.0;
        int input = -1;
        bool ready = false, solved = false;
    } look_ = {};
    bool linOk_ = false;       // J_ and lu_ belong to the last sample
    bool relin_ = false;       // J_ does, lu_ is to be computed for the new step size
    bool restored_ = false;    // the last step was taken back
    bool rough_ = true;        // the port voltages do not move smoothly
    int S = 0;   // number of states of the compiled netlist
    Rate rate_[2];             // whole samples, small steps
    int sub_ = 1;
    bool fine_ = false, fineReady_ = false;
    double T_ = 1.0;
    double bend_ = 0.0;
    double Edc_[P][U] = {}, Fdc_[P][P] = {}, Xu_[SS][U] = {}, Xp_[SS][P] = {}, Yu_[O][U] = {}, Yp_[O][P] = {};
    bool isCap_[SS] = {};
    double x_[SS] = {}, xOld_[SS] = {}, yDc_[O] = {};
    alignas(16) double v_[PP] = {}, vPrev2_[PP] = {}, pPrev_[PP] = {};
    double tol_ = 1e-6;
    int predictor_ = 0;
    bool damping_ = false, exact_ = false;
    bool compiled_ = false, dcOk_ = false;
    long long work_ = 0, iterations_ = 0, samples_ = 0, nonConverged_ = 0;
};

} // namespace ckt
} // namespace bf
