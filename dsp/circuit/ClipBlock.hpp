// Bluesglow – circuit simulation: small circuits with one bend, as in the pedals
//
// An overdrive pedal is mostly resistors, capacitors and op-amps; what distorts is one pair
// of diodes, or the output of an op-amp that has reached its supply voltage. Netlist turns
// such a circuit into a linear system with a single nonlinear port:
//
//   p = D x + E u          what the linear part offers the port
//   f = curve(p)           what it makes of it: the current of the diodes, the output voltage
//   x' = A x + B u + C f,  y = G x + H u + K f
//
// The curve is known in closed form (the op-amp) or takes one scalar equation (the diodes),
// so no matrix is solved per sample. That leaves room for something the tube circuits do
// not have: antiderivative anti-aliasing. Hard clipping makes harmonics far beyond half the
// sample rate. Instead of the curve at the sample itself, its mean over the way from the
// last p to this one is used: (F(p1) - F(p0)) / (p1 - p0) with the antiderivative F
// (M. Holters, "Antiderivative Antialiasing for Stateful Systems", DAFx 2019). The mean
// belongs to the middle between the two samples, so states and inputs are averaged as well,
// and the way once round the loop takes 1.5 samples instead of one: the matrices are
// computed for a time step of 1.5 T. The output is half a sample late (3 us at 192 kHz);
// a signal that meets it later on goes through HalfSample.
//
// LinearBlock is the same without a bend, at the plain time step.
#pragma once

#include "../MinMax.hpp"
#include "DKBlock.hpp"
#include "FastExp.hpp"
#include "Netlist.hpp"

#include <cmath>

namespace bf {
namespace ckt {

// two diodes (or two strings of diodes) back to back: i = 2 Is sinh(v / Vn).
// Solves v + R i(v) = p, R being the resistance the port sees
class DiodePair {
public:
    // Is: saturation current, Vn: thermal voltage x ideality x diodes in series
    DiodePair(double is, double vn) noexcept : is2_(2.0 * is), vn_(vn), in_(1.0 / vn) {}

    static double scale(double) noexcept { return 1.0; }
    void setLoad(double F) noexcept
    {
        R_ = -F;
        a_ = is2_ * R_ * in_;
        x_ = qx_ = s_ = 0.0;
        c_ = 1.0;
        F0_ = antiderivative(p0_, i0_);
    }
    void reset() noexcept { p0_ = i0_ = F0_ = x_ = qx_ = s_ = 0.0; c_ = 1.0; }

    // mean current while p goes from its last value to this one
    inline double mean(double p) noexcept
    {
        double i;
        const double F = antiderivative(p, i), dp = p - p0_;
        const double m = std::fabs(dp) > kTiny ? (F - F0_) / dp : 0.5 * (i + i0_);
        p0_ = p; F0_ = F; i0_ = i;
        return m;
    }
    double value(double p) noexcept { double i; antiderivative(p, i); return i; }
    double voltage(double p) noexcept { return p - R_ * value(p); }

private:
    static constexpr double kTiny = 1e-6;   // volts

    // integral of i over p = v + R i: the integral of i over v, plus R i^2 / 2
    inline double antiderivative(double p, double& i) noexcept
    {
        // x = v / Vn: x + a sinh x = q. From the last solution if it is near, otherwise
        // from the current that would flow without the diode voltage, always on the far
        // side of the solution: from there the steps cannot overshoot
        const double q = p * in_;
        double x = x_;
        const double r0 = q - qx_;
        if (std::fabs(r0) < 0.5) {
            const double d = r0 / (1.0 + a_ * c_);
            x += d - 0.5 * a_ * s_ * d * d / (1.0 + a_ * c_);
        } else {
            const double t = std::fabs(q), s = t / a_;
            x = std::copysign(minOf(t, std::log(s + std::sqrt(1.0 + s * s))), q);
        }
        double sh = 0.0, ch = 1.0, g = 0.0;
        for (int it = 0; it < 12; ++it) {
            const double e = fastExp(x), d = 1.0 / e;
            sh = 0.5 * (e - d);
            ch = 0.5 * (e + d);
            g = x + a_ * sh - q;
            const double g1 = 1.0 + a_ * ch;
            if (std::fabs(g) < 1e-3 * g1) break;   // the rest is second order, see below
            x -= g * g1 / (g1 * g1 - 0.5 * g * a_ * sh);   // Halley
        }
        x_ = x;
        qx_ = q + g;   // x solves the equation for this q exactly
        c_ = ch;
        s_ = sh;
        const double at = is2_ * sh;   // current at qx_; the slope takes it to q
        const double di = -g * is2_ * ch / (1.0 + a_ * ch);
        i = at + di;
        return is2_ * vn_ * (ch - 1.0) + 0.5 * R_ * at * at - g * vn_ * (at + 0.5 * di);
    }

    double is2_, vn_, in_;
    double R_ = 1.0, a_ = 1.0;
    double x_ = 0.0, qx_ = 0.0, c_ = 1.0, s_ = 0.0;   // last solution: x, its q, cosh x, sinh x
    double p0_ = 0.0, i0_ = 0.0, F0_ = 0.0;
};

// the output of an op-amp between its supply rails: ideal up to them, then it stops, with
// a corner rounded over 2 x kRound
class OpAmpRails {
public:
    explicit OpAmpRails(double swing) noexcept : V_(swing) {}

    // F = d(v(plus) - v(minus)) / d(output): the ideal op-amp would settle at -(D x + E u) / F
    static double scale(double F) noexcept { return -1.0 / F; }
    void setLoad(double) noexcept {}
    void reset() noexcept { p0_ = cut0_ = 0.0; }
    inline double mean(double p) noexcept
    {
        const double a = std::fabs(p) - (V_ - kRound), b = a - 2.0 * kRound, last = p0_, dp = p - last;
        // the ideal output minus what lies beyond the corner
        double cut = 0.0;
        if (a > 0.0) cut = b < 0.0 ? a * a * a * (1.0 / (12.0 * kRound)) : 0.5 * b * b + kRound * b + kRound * kRound * (2.0 / 3.0);
        const double dc = cut - cut0_;
        p0_ = p; cut0_ = cut;
        const double m = 0.5 * (p + last);
        if (a <= 0.0 && dc == 0.0) return m;
        return std::fabs(dp) > 1e-6 ? m - dc / dp : value(m);
    }
    double value(double p) const noexcept
    {
        const double a = std::fabs(p) - (V_ - kRound);
        if (a <= 0.0) return p;
        return std::copysign(a < 2.0 * kRound ? V_ - kRound + a - a * a / (4.0 * kRound) : V_, p);
    }

private:
    static constexpr double kRound = 0.1;   // volts
    double V_;
    double p0_ = 0.0, cut0_ = 0.0;
};

// the same half sample for a linear path
class HalfSample {
public:
    void reset() noexcept { x_ = 0.0; }
    inline double process(double x) noexcept { const double y = 0.5 * (x + x_); x_ = x; return y; }

private:
    double x_ = 0.0;
};

// a transistor that is shut below u = 0: what has to be added to u so that it stays there, mean since the last sample
// (antiderivative, against aliasing). The corner is as round as that of a transistor
class CutOff {
public:
    void reset() noexcept { u0_ = 1.0; h0_ = 0.0; }
    inline double add(double u) noexcept
    {
        const double last = u0_, h0 = h0_, du = u - last;
        const double h = u >= kRound ? 0.0 : u > -kRound ? (u - kRound) * (u - kRound) * (u - kRound) * (1.0 / (12.0 * kRound))
                                                          : -(0.5 * u * u + kRound * kRound * (1.0 / 6.0));
        u0_ = u; h0_ = h;
        if (h == 0.0 && h0 == 0.0) return 0.0;
        if (std::fabs(du) > 1e-6) return (h - h0) / du;
        const double m = 0.5 * (u + last);
        return m >= kRound ? 0.0 : m > -kRound ? (m - kRound) * (m - kRound) * (1.0 / (4.0 * kRound)) : -m;
    }

private:
    static constexpr double kRound = 0.12;   // volts
    double u0_ = 1.0, h0_ = 0.0;
};

// SM states at most, U inputs, O outputs, one nonlinear port
template <int SM, int U, int O, class Curve>
class ClipBlock {
public:
    explicit ClipBlock(const Curve& c) noexcept : curve_(c) {}

    bool compile(Netlist& net, double T) noexcept
    {
        double A[SM][SM] = {}, B[SM][U] = {}, C[SM][1] = {}, D[1][SM] = {}, E[1][U] = {}, F[1][1] = {};
        double G[O][SM] = {}, H[O][U] = {}, K[O][1] = {};
        if (!net.compile<SM, 1, U, O>(1.5 * T, A, B, C, D, E, F, G, H, K)) return false;
        m_.clear();
        for (int r = 0; r < SM; ++r) {
            for (int c = 0; c < SM; ++c) m_.set(r, c, A[r][c]);
            for (int c = 0; c < U; ++c) m_.set(r, SM + c, B[r][c]);
            m_.set(r, SM + U, C[r][0]);
        }
        for (int r = 0; r < O; ++r) {
            for (int c = 0; c < SM; ++c) m_.set(SM + r, c, G[r][c]);
            for (int c = 0; c < U; ++c) m_.set(SM + r, SM + c, H[r][c]);
            m_.set(SM + r, SM + U, K[r][0]);
        }
        const double s = Curve::scale(F[0][0]);
        for (int c = 0; c < SM; ++c) d_[c] = s * D[0][c];
        for (int c = 0; c < U; ++c) e_[c] = s * E[0][c];
        curve_.setLoad(F[0][0]);
        return true;
    }

    void reset() noexcept
    {
        for (int k = 0; k < SM; ++k) x_[k] = xOld_[k] = 0.0;
        for (int k = 0; k < U; ++k) uOld_[k] = 0.0;
        curve_.reset();
    }

    inline void process(const double (&u)[U], double (&y)[O]) noexcept
    {
        double p = 0.0, z[SM + U + 1];
        for (int k = 0; k < SM; ++k) { p += d_[k] * x_[k]; z[k] = 0.5 * (x_[k] + xOld_[k]); }
        for (int k = 0; k < U; ++k) { p += e_[k] * u[k]; z[SM + k] = 0.5 * (u[k] + uOld_[k]); uOld_[k] = u[k]; }
        z[SM + U] = curve_.mean(p);
        alignas(16) Vec2 out[M::RR / 2];
        m_.mul(z, out);
        for (int k = 0; k < SM; ++k) { xOld_[k] = x_[k]; x_[k] = out[k / 2][k % 2]; }
        for (int k = 0; k < O; ++k) y[k] = out[(SM + k) / 2][(SM + k) % 2];
    }

private:
    using M = PackedMatrix<SM + O, SM + U + 1>;
    M m_;
    double d_[SM] = {}, e_[U] = {};
    double x_[SM] = {}, xOld_[SM] = {}, uOld_[U] = {};
    Curve curve_;
};

// no bend at all. The netlist needs a port nevertheless: port(0, 0)
template <int SM, int U, int O>
class LinearBlock {
public:
    bool compile(Netlist& net, double T) noexcept
    {
        double A[SM][SM] = {}, B[SM][U] = {}, C[SM][1] = {}, D[1][SM] = {}, E[1][U] = {}, F[1][1] = {};
        double G[O][SM] = {}, H[O][U] = {}, K[O][1] = {};
        if (!net.compile<SM, 1, U, O>(T, A, B, C, D, E, F, G, H, K)) return false;
        m_.clear();
        for (int r = 0; r < SM; ++r) {
            for (int c = 0; c < SM; ++c) m_.set(r, c, A[r][c]);
            for (int c = 0; c < U; ++c) m_.set(r, SM + c, B[r][c]);
        }
        for (int r = 0; r < O; ++r) {
            for (int c = 0; c < SM; ++c) m_.set(SM + r, c, G[r][c]);
            for (int c = 0; c < U; ++c) m_.set(SM + r, SM + c, H[r][c]);
        }
        return true;
    }
    void reset() noexcept { for (double& s : x_) s = 0.0; }
    inline void process(const double (&u)[U], double (&y)[O]) noexcept
    {
        double z[SM + U];
        for (int k = 0; k < SM; ++k) z[k] = x_[k];
        for (int k = 0; k < U; ++k) z[SM + k] = u[k];
        alignas(16) Vec2 out[M::RR / 2];
        m_.mul(z, out);
        for (int k = 0; k < SM; ++k) x_[k] = out[k / 2][k % 2];
        for (int k = 0; k < O; ++k) y[k] = out[(SM + k) / 2][(SM + k) % 2];
    }

private:
    using M = PackedMatrix<SM + O, SM + U>;
    M m_;
    double x_[SM] = {};
};

} // namespace ckt
} // namespace bf
