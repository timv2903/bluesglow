// Bluesglow – circuit simulation: netlist and nodal DK-method compiler
//
// A circuit is described as a list of elements between numbered nodes
// (0 = ground): resistors, capacitors, inductors, input voltage/current
// sources, ideal transformer windings, op-amps and nonlinear ports (tube
// electrodes, diodes).
// compile() turns it into a discrete-time nonlinear state-space system
// (D. T. Yeh's "DK method", generalised by Holters & Zölzer, DAFx 2015):
//
//   p = D x + E u              (linear part of the port voltages)
//   v = p + F i(v)             (solved per sample with Newton's method)
//   y = G x + H u + K i        (outputs)
//   x' = A x + B u + C i       (state update)
//
// Capacitors and inductors are discretised with the trapezoidal rule, which
// keeps the analog frequency response (with the usual frequency warping at
// high frequencies, negligible at the oversampled rates used here). The
// states x are the history currents of the trapezoidal companion models.
// They do not depend on the resistor values, so pots can be moved (and the
// matrices recompiled) while the circuit keeps running.
//
// compileDC() builds the matching DC system (capacitors open, inductors
// shorted), used to start every circuit at its quiescent operating point:
// no turn-on thump and no slow drift after switching models.
#pragma once

#include <cmath>
#include <cstring>

namespace bf {
namespace ckt {

// pot resistances never go to exactly zero (keeps the MNA matrix well conditioned)
inline double potR(double r) noexcept { return r < 10.0 ? 10.0 : r; }

enum class ElType { R, C, L, V, I, W, OpAmp, Port, AmpPort, Follower };

struct Element {
    ElType type = ElType::R;
    int a = 0, b = 0;   // nodes (current flows a -> b through the element)
    int e = 0;          // transformer core node (windings), output (op-amps)
    double value = 0.0; // ohm, farad, henry, turns
    int index = 0;      // input index (V, I) / port index / state index
};

// dense linear solve with partial pivoting: M (n x n, row-major, stride ld) X = R
// (n x m, stride ldr). M and R are overwritten, the solution is left in R.
// Returns false for a singular matrix.
inline bool solveDense(double* M, int n, int ld, double* R, int m, int ldr) noexcept
{
    for (int c = 0; c < n; ++c) {
        int piv = c;
        double best = std::fabs(M[c * ld + c]);
        for (int r = c + 1; r < n; ++r) {
            const double v = std::fabs(M[r * ld + c]);
            if (v > best) { best = v; piv = r; }
        }
        if (!(best > 1e-300))
            return false;
        if (piv != c) {
            for (int k = 0; k < n; ++k) { const double t = M[c * ld + k]; M[c * ld + k] = M[piv * ld + k]; M[piv * ld + k] = t; }
            for (int k = 0; k < m; ++k) { const double t = R[c * ldr + k]; R[c * ldr + k] = R[piv * ldr + k]; R[piv * ldr + k] = t; }
        }
        const double inv = 1.0 / M[c * ld + c];
        for (int r = c + 1; r < n; ++r) {
            const double f = M[r * ld + c] * inv;
            if (f == 0.0) continue;
            for (int k = c; k < n; ++k) M[r * ld + k] -= f * M[c * ld + k];
            for (int k = 0; k < m; ++k) R[r * ldr + k] -= f * R[c * ldr + k];
        }
    }
    for (int c = n - 1; c >= 0; --c) {
        const double inv = 1.0 / M[c * ld + c];
        for (int k = 0; k < m; ++k) {
            double s = R[c * ldr + k];
            for (int j = c + 1; j < n; ++j) s -= M[c * ld + j] * R[j * ldr + k];
            R[c * ldr + k] = s * inv;
        }
    }
    return true;
}

class Netlist {
public:
    static constexpr int kMaxElements = 56;
    static constexpr int kMaxNodes = 32;
    static constexpr int kMaxUnknowns = 40;   // nodes + source/winding currents
    static constexpr int kMaxCols = 32;       // states + ports + inputs
    static constexpr int kMaxOutputs = 8;

    explicit Netlist(int numNodes = 0) noexcept : nodes_(numNodes) {}

    void clear(int numNodes) noexcept { nodes_ = numNodes; count_ = 0; states_ = ports_ = inputs_ = outputs_ = 0; }

    int R(int a, int b, double ohm) noexcept { return add(ElType::R, a, b, ohm); }
    int C(int a, int b, double farad) noexcept { const int k = add(ElType::C, a, b, farad); el_[k].index = states_++; return k; }
    int L(int a, int b, double henry) noexcept { const int k = add(ElType::L, a, b, henry); el_[k].index = states_++; return k; }
    // voltage source a(+) b(-) with value u[input]; its current is available as an output
    int V(int a, int b, int input) noexcept { const int k = add(ElType::V, a, b, 0.0); el_[k].index = input; bumpInput(input); return k; }
    // current source pushing u[input] from a through the source into b
    int I(int a, int b, int input) noexcept { const int k = add(ElType::I, a, b, 0.0); el_[k].index = input; bumpInput(input); return k; }
    // ideal transformer winding between a and b with `turns` on the core node e:
    // v(a) - v(b) = turns * v(e); the magnetising branch is whatever connects e to ground
    int W(int a, int b, int e, double turns) noexcept { const int k = add(ElType::W, a, b, turns); el_[k].e = e; return k; }
    // nonlinear port: the device current i[port] flows a -> b, controlled by v(a) - v(b)
    int port(int a, int b) noexcept { const int k = add(ElType::Port, a, b, 0.0); el_[k].index = ports_++; return k; }
    // ideal op-amp: the output (against ground) takes whatever voltage and current makes
    // the two inputs equal
    int opAmp(int plus, int minus, int out) noexcept { const int k = add(ElType::OpAmp, plus, minus, 0.0); el_[k].e = checked(out); return k; }
    // op-amp whose output is the nonlinear quantity of the port (not a current but the
    // voltage of the output against ground), controlled by v(plus) - v(minus)
    int ampPort(int plus, int minus, int out) noexcept
    {
        const int k = add(ElType::AmpPort, plus, minus, 0.0);
        el_[k].e = checked(out);
        el_[k].index = ports_++;
        return k;
    }

    // a transistor that never saturates, as one port: its emitter current is the quantity of the port and flows out at e,
    // `share` of it comes from the base, the rest from the collector. Controlled by v(b) - v(e)
    int follower(int b, int c, int e, double share) noexcept
    {
        const int k = add(ElType::Follower, b, e, share);
        el_[k].e = checked(c);
        el_[k].index = ports_++;
        return k;
    }

    // outputs: a node voltage difference, or the current through a voltage source
    // (positive = flowing from + through the source to -, i.e. the source absorbs it)
    int outVoltage(int a, int b = 0) noexcept
    {
        if (outputs_ >= kMaxOutputs) { overflow_ = true; return 0; }
        out_[outputs_] = { a, b, -1 };
        return outputs_++;
    }
    int outCurrent(int vsElement) noexcept
    {
        if (outputs_ >= kMaxOutputs || el_[vsElement].type != ElType::V) { overflow_ = true; return 0; }
        out_[outputs_] = { 0, 0, vsElement };
        return outputs_++;
    }

    void setValue(int element, double v) noexcept { el_[element].value = v; }
    double value(int element) const noexcept { return el_[element].value; }
    // number of the state that belongs to a capacitor or inductor
    int stateOf(int element) const noexcept { return el_[element].index; }

    int numStates() const noexcept { return states_; }
    int numPorts() const noexcept { return ports_; }
    int numInputs() const noexcept { return inputs_; }
    int numOutputs() const noexcept { return outputs_; }
    bool ok() const noexcept { return !overflow_; }

    // Builds the discrete-time matrices. Output arrays are row-major with the
    // given compile-time sizes (at most SM states, exactly P ports, U inputs,
    // O outputs); the number of states may be smaller than SM.
    template <int SM, int P, int U, int O>
    bool compile(double T, double (&A)[SM][SM], double (&B)[SM][U], double (&Cm)[SM][P], double (&D)[P][SM],
                 double (&E)[P][U], double (&F)[P][P], double (&G)[O][SM], double (&H)[O][U], double (&K)[O][P]) noexcept
    {
        if (!sizesMatch(SM, P, U, O))
            return false;
        int nz = 0;
        if (!assemble(T, false, nz))
            return false;
        // RHS columns: [states | ports | inputs]
        const int S = states_;
        const int nc = S + P + U;
        if (!solveDense(M_, nz, kMaxUnknowns, R_, nc, kMaxCols))
            return false;
        // selectors applied to the solution columns
        for (int s = 0; s < S; ++s) {
            const Element& e = stateElement(s);
            const double g = companion(e, T);
            const double twoG = 2.0 * g;
            const double keep = e.type == ElType::C ? -1.0 : 1.0;
            for (int c = 0; c < S; ++c) A[s][c] = twoG * diff(e.a, e.b, c) + (c == s ? keep : 0.0);
            for (int c = 0; c < U; ++c) B[s][c] = twoG * diff(e.a, e.b, S + P + c);
            for (int c = 0; c < P; ++c) Cm[s][c] = twoG * diff(e.a, e.b, S + c);
        }
        for (int p = 0; p < P; ++p) {
            const Element& e = portElement(p);
            for (int c = 0; c < S; ++c) D[p][c] = diff(e.a, e.b, c);
            for (int c = 0; c < U; ++c) E[p][c] = diff(e.a, e.b, S + P + c);
            for (int c = 0; c < P; ++c) F[p][c] = diff(e.a, e.b, S + c);
        }
        for (int o = 0; o < O; ++o) {
            for (int c = 0; c < S; ++c) G[o][c] = outValue(o, c);
            for (int c = 0; c < U; ++c) H[o][c] = outValue(o, S + P + c);
            for (int c = 0; c < P; ++c) K[o][c] = outValue(o, S + c);
        }
        return true;
    }

    // DC system: v = Edc u + Fdc i; Xu/Xp give the state element voltages
    // (capacitor voltages / inductor currents) at DC for initialising the states;
    // Yu/Yp the outputs.
    template <int SM, int P, int U, int O>
    bool compileDC(double (&Edc)[P][U], double (&Fdc)[P][P], double (&Xu)[SM][U], double (&Xp)[SM][P],
                   double (&Yu)[O][U], double (&Yp)[O][P]) noexcept
    {
        if (!sizesMatch(SM, P, U, O))
            return false;
        int nz = 0;
        if (!assemble(1.0, true, nz))
            return false;
        // in the DC system the state columns are empty: RHS = [ports | inputs] placed at S..
        const int S = states_;
        const int nc = S + P + U;
        if (!solveDense(M_, nz, kMaxUnknowns, R_, nc, kMaxCols))
            return false;
        for (int p = 0; p < P; ++p) {
            const Element& e = portElement(p);
            for (int c = 0; c < U; ++c) Edc[p][c] = diff(e.a, e.b, S + P + c);
            for (int c = 0; c < P; ++c) Fdc[p][c] = diff(e.a, e.b, S + c);
        }
        for (int s = 0; s < S; ++s) {
            const Element& e = stateElement(s);
            // capacitor: voltage; inductor: current through the DC short
            const double scale = e.type == ElType::C ? 1.0 : kDcShortG;
            for (int c = 0; c < U; ++c) Xu[s][c] = scale * diff(e.a, e.b, S + P + c);
            for (int c = 0; c < P; ++c) Xp[s][c] = scale * diff(e.a, e.b, S + c);
        }
        for (int o = 0; o < O; ++o) {
            for (int c = 0; c < U; ++c) Yu[o][c] = outValue(o, S + P + c);
            for (int c = 0; c < P; ++c) Yp[o][c] = outValue(o, S + c);
        }
        return true;
    }

    // companion conductance of a state element at time step T
    static double companion(const Element& e, double T) noexcept
    {
        return e.type == ElType::C ? 2.0 * e.value / T : T / (2.0 * e.value);
    }
    // the first resistor or capacitor of at least `least` at a node, but not one that leads to `notTo`. nullptr: none
    const Element* find(ElType t, int node, double least = 0.0, int notTo = -1) const noexcept
    {
        for (int k = 0; k < count_; ++k) {
            const Element& e = el_[k];
            if (e.type != t || e.value < least || (e.a != node && e.b != node)) continue;
            if ((e.a == node ? e.b : e.a) != notTo) return &e;
        }
        return nullptr;
    }
    int lastState() const noexcept { return states_ - 1; }   // number of the capacitor or coil added last
    const Element& stateElement(int s) const noexcept
    {
        for (int k = 0; k < count_; ++k)
            if ((el_[k].type == ElType::C || el_[k].type == ElType::L) && el_[k].index == s) return el_[k];
        return el_[0];
    }

    static constexpr double kDcShortG = 1e3;   // inductors at DC: 1 mOhm
    static constexpr double kGmin = 1e-12;     // every node to ground, like SPICE's gmin

private:
    struct Out { int a, b, vs; };

    bool sizesMatch(int SM, int P, int U, int O) const noexcept
    {
        return !overflow_ && states_ <= SM && P == ports_ && U == inputs_ && O == outputs_;
    }

    int add(ElType t, int a, int b, double v) noexcept
    {
        if (count_ >= kMaxElements || a < 0 || b < 0 || a > nodes_ || b > nodes_) { overflow_ = true; return 0; }
        Element& e = el_[count_];
        e = Element();
        e.type = t; e.a = a; e.b = b; e.value = v;
        return count_++;
    }
    void bumpInput(int input) noexcept { if (input + 1 > inputs_) inputs_ = input + 1; }
    int checked(int node) noexcept
    {
        if (node >= 0 && node <= nodes_) return node;
        overflow_ = true;
        return 0;
    }
    static bool isPort(ElType t) noexcept { return t == ElType::Port || t == ElType::AmpPort || t == ElType::Follower; }

    const Element& portElement(int p) const noexcept
    {
        for (int k = 0; k < count_; ++k)
            if (isPort(el_[k].type) && el_[k].index == p) return el_[k];
        return el_[0];
    }

    // node voltage of node n (1-based) in solution column c; ground = 0
    double nodeV(int n, int c) const noexcept { return n == 0 ? 0.0 : R_[(n - 1) * kMaxCols + c]; }
    double diff(int a, int b, int c) const noexcept { return nodeV(a, c) - nodeV(b, c); }
    double outValue(int o, int c) const noexcept
    {
        const Out& q = out_[o];
        if (q.vs >= 0) return R_[extraRow_[q.vs] * kMaxCols + c];
        return diff(q.a, q.b, c);
    }

    void stampG(int a, int b, double g) noexcept
    {
        if (a) M_[(a - 1) * kMaxUnknowns + (a - 1)] += g;
        if (b) M_[(b - 1) * kMaxUnknowns + (b - 1)] += g;
        if (a && b) { M_[(a - 1) * kMaxUnknowns + (b - 1)] -= g; M_[(b - 1) * kMaxUnknowns + (a - 1)] -= g; }
    }
    void rhs(int n, int col, double v) noexcept { if (n) R_[(n - 1) * kMaxCols + col] += v; }

    // builds M (MNA matrix) and R (RHS columns [states | ports | inputs])
    bool assemble(double T, bool dc, int& nz) noexcept
    {
        int extra = 0;
        for (int k = 0; k < count_; ++k)
            if (el_[k].type == ElType::V || el_[k].type == ElType::W || el_[k].type == ElType::OpAmp || el_[k].type == ElType::AmpPort) ++extra;
        nz = nodes_ + extra;
        if (nz > kMaxUnknowns || nodes_ > kMaxNodes || states_ + ports_ + inputs_ > kMaxCols)
            return false;
        std::memset(M_, 0, sizeof(M_));
        std::memset(R_, 0, sizeof(R_));
        const int S = states_, P = ports_;
        for (int n = 1; n <= nodes_; ++n) M_[(n - 1) * kMaxUnknowns + (n - 1)] += kGmin;
        int row = nodes_;
        for (int k = 0; k < count_; ++k) {
            const Element& e = el_[k];
            switch (e.type) {
            case ElType::R:
                stampG(e.a, e.b, 1.0 / (e.value > 1e-6 ? e.value : 1e-6));
                break;
            case ElType::C:
                if (!dc) {
                    stampG(e.a, e.b, companion(e, T));
                    rhs(e.a, e.index, 1.0);    // history current x enters node a
                    rhs(e.b, e.index, -1.0);
                }
                break;
            case ElType::L:
                if (dc) {
                    stampG(e.a, e.b, kDcShortG);
                } else {
                    stampG(e.a, e.b, companion(e, T));
                    rhs(e.a, e.index, -1.0);   // i_L = g v + x leaves node a
                    rhs(e.b, e.index, 1.0);
                }
                break;
            case ElType::I:
                rhs(e.a, S + P + e.index, -1.0);
                rhs(e.b, S + P + e.index, 1.0);
                break;
            case ElType::Port:
                rhs(e.a, S + e.index, -1.0);
                rhs(e.b, S + e.index, 1.0);
                break;
            case ElType::Follower:
                rhs(e.a, S + e.index, -e.value);
                rhs(e.e, S + e.index, e.value - 1.0);
                rhs(e.b, S + e.index, 1.0);
                break;
            case ElType::V: {
                extraRow_[k] = row;
                if (e.a) { M_[(e.a - 1) * kMaxUnknowns + row] += 1.0; M_[row * kMaxUnknowns + (e.a - 1)] += 1.0; }
                if (e.b) { M_[(e.b - 1) * kMaxUnknowns + row] -= 1.0; M_[row * kMaxUnknowns + (e.b - 1)] -= 1.0; }
                R_[row * kMaxCols + S + P + e.index] += 1.0;
                ++row;
                break;
            }
            case ElType::W: {
                extraRow_[k] = row;
                if (e.a) { M_[(e.a - 1) * kMaxUnknowns + row] += 1.0; M_[row * kMaxUnknowns + (e.a - 1)] += 1.0; }
                if (e.b) { M_[(e.b - 1) * kMaxUnknowns + row] -= 1.0; M_[row * kMaxUnknowns + (e.b - 1)] -= 1.0; }
                if (e.e) {
                    M_[row * kMaxUnknowns + (e.e - 1)] -= e.value;   // v(a) - v(b) - N v(e) = 0
                    M_[(e.e - 1) * kMaxUnknowns + row] -= e.value;   // core node: - N i_w
                }
                ++row;
                break;
            }
            case ElType::OpAmp:
                extraRow_[k] = row;
                if (e.e) M_[(e.e - 1) * kMaxUnknowns + row] += 1.0;   // output current
                if (e.a) M_[row * kMaxUnknowns + (e.a - 1)] += 1.0;   // v(plus) - v(minus) = 0
                if (e.b) M_[row * kMaxUnknowns + (e.b - 1)] -= 1.0;
                ++row;
                break;
            case ElType::AmpPort:
                extraRow_[k] = row;
                if (e.e) { M_[(e.e - 1) * kMaxUnknowns + row] += 1.0; M_[row * kMaxUnknowns + (e.e - 1)] += 1.0; }
                R_[row * kMaxCols + S + e.index] += 1.0;   // v(out) = value of the port
                ++row;
                break;
            }
        }
        return true;
    }

    int nodes_ = 0, count_ = 0, states_ = 0, ports_ = 0, inputs_ = 0, outputs_ = 0;
    bool overflow_ = false;
    Element el_[kMaxElements];
    Out out_[kMaxOutputs];
    int extraRow_[kMaxElements] = {};
    double M_[kMaxUnknowns * kMaxUnknowns];
    double R_[kMaxUnknowns * kMaxCols];
};

} // namespace ckt
} // namespace bf
