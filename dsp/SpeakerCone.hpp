// Bluesglow – the cone of a guitar loudspeaker: how it bends and what a microphone hears of it
//
// Up to about 1 kHz the cone of a 12" speaker moves as one piece. Above that it breaks up: waves
// run through the paper, parts of the cone move against each other, and these peaks and dips
// make the sound of a guitar speaker. This file calculates them from the shape and the paper.
//
// ConeShell: cone, dust cap and surround are thin shells of revolution, divided into short
// conical rings (finite elements for stretching and bending, thin shell theory). For every
// frequency the balance of forces gives the velocity of each ring for 1 N at the voice coil.
//
// CabinetResponse.hpp: every piece of these rings sends a spherical wave to the microphone (Rayleigh
// integral). Their different paths cancel or add up: that is why the sound depends on where
// the microphone stands. A pressure gradient receiver (figure of eight, or half of it in a
// cardioid) also hears that waves close to their source are curved: the proximity effect.
//
// Simplifications: the cone is perfectly round (no seam, no waves around it), and the air in
// front of it does not push back.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace bf {

constexpr double kAirDensity = 1.2, kSoundSpeed = 343.0;   // kg/m^3, m/s

// SI units; `eta` is the loss factor of the material (1 / quality of its resonances)
struct ConeDesign {
    double coil, cone, frame;            // radii: voice coil, edge of the cone, clamped edge of the surround
    double depth, curve;                 // of the cone, from the coil to its edge; 0 = straight, > 0: steeper at the coil
    double wall0, wall1;                 // thickness of the paper at the coil and at the edge
    double young, density, eta;
    double surroundYoung, surroundWall, surroundEta, rolls;   // rolls: height of its two half rolls
    double cap, capHeight, capYoung, capWall, capEta;         // dust cap: radius, height of the dome
    double coilMass;
};

// ---------------------------------------------------------------------------
class ConeShell {
public:
    using cd = std::complex<double>;
    static constexpr int kCone = 44, kSurround = 8, kCap = 10, kElements = kCone + kSurround + kCap;

    struct Ring { double r, z, area, nr, nz; };   // position (z from the coil), area, normal towards the listener

    explicit ConeShell(const ConeDesign& d) : coilMass_(d.coilMass)
    {
        constexpr double kPi = 3.14159265358979323846;
        double r[kElements + 1], z[kElements + 1];
        for (int i = 0; i <= kCone; ++i) {
            const double q = static_cast<double>(i) / kCone;
            r[i] = d.coil + (d.cone - d.coil) * q;
            z[i] = d.depth * (q + d.curve * q * (1.0 - q));
        }
        glue_ = 1;   // the ring the cap is glued to
        for (int i = 1; i < kCone; ++i)
            if (std::fabs(r[i] - d.cap) < std::fabs(r[glue_] - d.cap)) glue_ = i;
        for (int e = 0; e < kCone; ++e)
            add(e, r[e], z[e], r[e + 1], z[e + 1], d.young, d.density, d.wall0 + (d.wall1 - d.wall0) * (e + 0.5) / kCone,
                d.eta, e >= glue_);
        double ra = r[kCone], za = z[kCone];
        for (int i = 1; i <= kSurround; ++i) {
            const double q = static_cast<double>(i) / kSurround;
            const double rb = d.cone + (d.frame - d.cone) * q, zb = z[kCone] + d.rolls * std::sin(2.0 * kPi * q);
            add(kCone + i - 1, ra, za, rb, zb, d.surroundYoung, 600.0, d.surroundWall, d.surroundEta, true);
            ra = rb; za = zb;
        }
        ra = r[glue_]; za = z[glue_];
        const double rg = ra, zg = za;
        for (int i = 1; i <= kCap; ++i) {
            const double q = 1.0 - static_cast<double>(i) / kCap;
            const double rb = std::max(rg * q, 1e-5), zb = zg + d.capHeight * (1.0 - q * q);
            add(kCone + kSurround + i - 1, ra, za, rb, zb, d.capYoung, 600.0, d.capWall, d.capEta, true);
            ra = rb; za = zb;
        }
    }

    const Ring& ring(int e) const noexcept { return ring_[e]; }

    // moving mass without the voice coil, kg
    double paperMass() const noexcept
    {
        double m = 0.0;
        for (const Element& e : el_)
            m += e.M[1][1] + 2.0 * e.M[1][4] + e.M[4][4];
        return m;
    }

    // velocities along the normals of all rings (m/s, for 1 N at the voice coil); returns that of the coil
    cd solve(double hz, cd* v) const noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * hz;
        M3 X[kElements];
        V3 y[kElements];
        M3 D;   // dynamic stiffness of everything already eliminated, as seen from the current node
        V3 f;
        // coil to glue line: the coil moves only along the axis and does not tilt the paper
        D.a[0][0] = D.a[2][2] = 1e13;
        D.a[1][1] = -w * w * coilMass_;
        f.a[1] = 1.0;
        for (int e = 0; e < glue_; ++e) eliminate(el_[e], w, D, f, X[e], y[e], false);
        M3 sum = D;
        V3 load = f;
        // clamped edge to glue line
        for (int e = kCone + kSurround - 1; e >= glue_; --e) {
            if (e == kCone + kSurround - 1) { D = M3(); f = V3(); D.a[0][0] = D.a[1][1] = D.a[2][2] = 1e13; }
            eliminate(el_[e], w, D, f, X[e], y[e], true);
        }
        add3(sum, D);
        // axis to glue line
        D = M3(); f = V3();
        D.a[0][0] = D.a[2][2] = 1e13;
        for (int e = kElements - 1; e >= kCone + kSurround; --e) eliminate(el_[e], w, D, f, X[e], y[e], true);
        add3(sum, D);

        const V3 glue = mul(inverse(sum), load);
        V3 u[kElements + 1];   // displacement of the nodes 0 .. kCone + kSurround, then of the cap
        u[glue_] = glue;
        for (int e = glue_ - 1; e >= 0; --e) u[e] = back(X[e], y[e], u[e + 1]);
        for (int e = glue_; e < kCone + kSurround; ++e) u[e + 1] = back(X[e], y[e], u[e]);
        for (int e = kCone + kSurround; e < kElements; ++e) u[e + 1] = back(X[e], y[e], e == kCone + kSurround ? glue : u[e]);
        const cd jw(0.0, w);
        for (int e = 0; e < kElements; ++e) {
            const V3& a = e == kCone + kSurround ? glue : u[e];
            const V3& b = u[e + 1];
            v[e] = 0.5 * jw * ((a.a[0] + b.a[0]) * ring_[e].nr + (a.a[1] + b.a[1]) * ring_[e].nz);
        }
        return jw * u[0].a[1];
    }

private:
    struct M3 { cd a[3][3] {}; };
    struct V3 { cd a[3] {}; };
    struct Element { double K[6][6] = {}, M[6][6] = {}; double eta = 0.0; };

    // conical ring between two circles: stretching linear, bending cubic along the wall.
    // Unknowns at each node: displacement along r and z, rotation
    void add(int e, double r1, double z1, double r2, double z2, double E, double rho, double t, double eta, bool heard) noexcept
    {
        constexpr double kPi = 3.14159265358979323846, nu = 0.3;
        static constexpr double gx[4] = { -0.861136311594053, -0.339981043584856, 0.339981043584856, 0.861136311594053 };
        static constexpr double gw[4] = { 0.347854845137454, 0.652145154862546, 0.652145154862546, 0.347854845137454 };
        const double L = std::hypot(r2 - r1, z2 - z1), s = (r2 - r1) / L, c = (z2 - z1) / L;
        const double Dm = E * t / (1.0 - nu * nu), Db = E * t * t * t / 12.0 / (1.0 - nu * nu);
        double k[6][6] = {}, m[6][6] = {};   // local: u, w, slope of both nodes
        for (int g = 0; g < 4; ++g) {
            const double q = 0.5 * (gx[g] + 1.0), r = r1 + (r2 - r1) * q, dA = kPi * r * L * gw[g];
            const double q2 = q * q, q3 = q2 * q;
            const double N[4] = { 1 - 3 * q2 + 2 * q3, L * (q - 2 * q2 + q3), 3 * q2 - 2 * q3, L * (q3 - q2) };
            const double N1[4] = { (6 * q2 - 6 * q) / L, 1 - 4 * q + 3 * q2, (6 * q - 6 * q2) / L, 3 * q2 - 2 * q };
            const double N2[4] = { (12 * q - 6) / (L * L), (6 * q - 4) / L, (6 - 12 * q) / (L * L), (6 * q - 2) / L };
            static constexpr int wi[4] = { 1, 2, 4, 5 };
            double B[4][6] = {}, nu1[6] = {}, nw[6] = {};
            B[0][0] = -1.0 / L; B[0][3] = 1.0 / L;
            B[1][0] = (1.0 - q) * s / r; B[1][3] = q * s / r;
            nu1[0] = 1.0 - q; nu1[3] = q;
            for (int i = 0; i < 4; ++i) {
                B[1][wi[i]] = N[i] * c / r;
                B[2][wi[i]] = -N2[i];
                B[3][wi[i]] = -N1[i] * s / r;
                nw[wi[i]] = N[i];
            }
            for (int i = 0; i < 6; ++i)
                for (int j = 0; j < 6; ++j) {
                    k[i][j] += dA * (Dm * (B[0][i] * B[0][j] + B[1][i] * B[1][j] + nu * (B[0][i] * B[1][j] + B[1][i] * B[0][j]))
                                     + Db * (B[2][i] * B[2][j] + B[3][i] * B[3][j] + nu * (B[2][i] * B[3][j] + B[3][i] * B[2][j])));
                    m[i][j] += dA * rho * t * (nu1[i] * nu1[j] + nw[i] * nw[j]);
                }
        }
        double T[6][6] = {};
        for (int b = 0; b < 6; b += 3) { T[b][b] = s; T[b][b + 1] = c; T[b + 1][b] = c; T[b + 1][b + 1] = -s; T[b + 2][b + 2] = 1.0; }
        Element& el = el_[e];
        el.eta = eta;
        for (int i = 0; i < 6; ++i)
            for (int j = 0; j < 6; ++j)
                for (int a = 0; a < 6; ++a)
                    for (int b = 0; b < 6; ++b) {
                        el.K[i][j] += T[a][i] * k[a][b] * T[b][j];
                        el.M[i][j] += T[a][i] * m[a][b] * T[b][j];
                    }
        Ring& o = ring_[e];
        o.r = 0.5 * (r1 + r2);
        o.z = 0.5 * (z1 + z2);
        o.area = heard ? 2.0 * kPi * o.r * L : 0.0;   // the paper below the dust cap is not heard
        const double sign = s < 0.0 ? -1.0 : 1.0;
        o.nr = -c * sign; o.nz = s * sign;
    }

    static cd entry(const Element& e, double w2, int i, int j) noexcept
    {
        return { e.K[i][j] - w2 * e.M[i][j], e.eta * e.K[i][j] };
    }
    // takes one end node out of the equations (the first one, or the second if `reverse`).
    // The cap is numbered from the glue line to the axis, so it is always worked off in reverse
    static void eliminate(const Element& e, double w, M3& D, V3& f, M3& X, V3& y, bool reverse) noexcept
    {
        const int o = reverse ? 3 : 0, n = 3 - o;
        const double w2 = w * w;
        M3 P = D, A12, A21;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                P.a[i][j] += entry(e, w2, o + i, o + j);
                A12.a[i][j] = entry(e, w2, o + i, n + j);
                A21.a[i][j] = entry(e, w2, n + i, o + j);
                D.a[i][j] = entry(e, w2, n + i, n + j);
            }
        const M3 inv = inverse(P);
        X = mul(inv, A12);
        y = mul(inv, f);
        const M3 S = mul(A21, X);
        const V3 g = mul(A21, y);
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) D.a[i][j] -= S.a[i][j];
            f.a[i] = -g.a[i];
        }
    }
    static V3 back(const M3& X, const V3& y, const V3& next) noexcept
    {
        V3 r = mul(X, next);
        for (int i = 0; i < 3; ++i) r.a[i] = y.a[i] - r.a[i];
        return r;
    }
    // products written out: std::complex checks every one for infinities
    static cd times(const cd& a, const cd& b) noexcept
    {
        return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() };
    }
    static M3 mul(const M3& a, const M3& b) noexcept
    {
        M3 r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                r.a[i][j] = times(a.a[i][0], b.a[0][j]) + times(a.a[i][1], b.a[1][j]) + times(a.a[i][2], b.a[2][j]);
        return r;
    }
    static V3 mul(const M3& a, const V3& b) noexcept
    {
        V3 r;
        for (int i = 0; i < 3; ++i) r.a[i] = times(a.a[i][0], b.a[0]) + times(a.a[i][1], b.a[1]) + times(a.a[i][2], b.a[2]);
        return r;
    }
    static void add3(M3& a, const M3& b) noexcept
    {
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) a.a[i][j] += b.a[i][j];
    }
    static M3 inverse(const M3& m) noexcept
    {
        auto minor = [&m](int a, int b, int c, int d) { return times(m.a[a][b], m.a[c][d]) - times(m.a[a][d], m.a[c][b]); };
        M3 r;
        r.a[0][0] = minor(1, 1, 2, 2); r.a[0][1] = -minor(0, 1, 2, 2); r.a[0][2] = minor(0, 1, 1, 2);
        r.a[1][0] = -minor(1, 0, 2, 2); r.a[1][1] = minor(0, 0, 2, 2); r.a[1][2] = -minor(0, 0, 1, 2);
        r.a[2][0] = minor(1, 0, 2, 1); r.a[2][1] = -minor(0, 0, 2, 1); r.a[2][2] = minor(0, 0, 1, 1);
        const cd det = times(m.a[0][0], r.a[0][0]) + times(m.a[0][1], r.a[1][0]) + times(m.a[0][2], r.a[2][0]);
        const double n = 1.0 / (det.real() * det.real() + det.imag() * det.imag());
        const cd d(det.real() * n, -det.imag() * n);
        for (auto& row : r.a)
            for (cd& x : row) x = times(x, d);
        return r;
    }

    Element el_[kElements];
    Ring ring_[kElements];
    int glue_ = 1;
    double coilMass_;
};

} // namespace bf
