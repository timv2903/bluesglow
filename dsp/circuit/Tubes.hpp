// Bluesglow – circuit simulation: vacuum tube models
//
// Triodes after N. Koren ("Improved vacuum tube models for SPICE simulations", 1996) with a contact
// potential, and a smooth Langmuir grid-current law. Beam tubes and pentodes with Koren's law for the cathode
// current and a limit for what the plate can take: the rest turns back to the screen when the plate
// voltage swings low (the reason a cranked power amp compresses). All functions return the
// analytic Jacobian, which Newton's method needs.
//
// Real-time evaluation uses tables: the exact equations factor into smooth
// one-dimensional functions (softplus(z)^ex, x^ex, the plate limit, the grid law),
// which are tabulated with their derivatives and interpolated with cubic
// Hermite splines. The interpolant is continuously differentiable, so
// Newton's method converges just as with the exact functions; the deviation
// from the exact model is below 1e-6 relative (tested against the exact
// functions, which are kept below as reference).
//
// The parameters are fitted to the complete curves of the data sheets (docs/tubes.md).
#pragma once

#include "../MinMax.hpp"
#include "Vec2.hpp"

#include <cmath>
#include <mutex>
#include <vector>
#include <initializer_list>

namespace bf {
namespace ckt {

// log(1 + e^z), overflow free
inline double softplus(double z) noexcept
{
    if (z > 30.0) return z;
    if (z < -30.0) return std::exp(z);
    return std::log1p(std::exp(z));
}
inline double sigmoid(double z) noexcept
{
    if (z >= 0.0) { const double e = std::exp(-z); return 1.0 / (1.0 + e); }
    const double e = std::exp(z);
    return e / (1.0 + e);
}

struct TriodeModel {
    double mu, ex, kg1, kp, kvb;
    double gridK;                       // grid current: Ig = gridK * w^1.5, w = smooth max(Vgk + gridV, 0)
    double vct;                         // contact potential: adds to the grid voltage
    double gridV, gridS;                // where the grid current sets in and how softly
};

// the plate of a beam tube takes what the electric field in front of it can carry; what the
// cathode delivers beyond that turns back to the screen (see pentodeExact)
struct BeamValues {
    double vct, kv2;       // contact potential, curvature towards small screen voltages
    double mup, dip, tau;  // pull of the plate on the cathode current
    double g, pe, n;       // plate current limit g * Vp^pe (mA), sharpness of the knee
    double sig, i1;        // share of the screen above the knee
};

struct PentodeModel {
    double mu, ex, kg1, kp;
    double redist;  // share of what the plate cannot take that goes to the screen
    double gridK, gridV, gridS;             // see TriodeModel
    BeamValues beam;
};

namespace tubes {
inline constexpr TriodeModel k12AX7 { 100.66, 1.52898, 1992.8, 883.454, 200.0, 4.5e-4, 0.6287, 0.2, 0.16 };
inline constexpr TriodeModel k12AT7 { 97.3672, 1.4237, 406.927, 155.385, 377.602, 1.5e-3, 0.4204, 0.2, 0.16 };
inline constexpr TriodeModel k12AY7 { 45.5611, 1.42765, 2026.92, 354.002, 200.0, 7.0e-4, 0.6671, 0.2, 0.16 };

inline constexpr PentodeModel k6V6 { 10.18, 1.3999, 2480.5, 44.819, 0.891, 4.0e-04, 0.2, 0.2,
        { 0.4441, 3000.0, 2000.0, 5.839, 119.8, 1.913, 1.244, 9.959, 0.1234, 0.01893 } };
inline constexpr PentodeModel k6L6 { 10.228, 1.573, 3307.4, 30.184, 0.9, 9.0e-04, 0.2, 0.2,
        { 4.016, 1577.0, 391.8, 2.481, 250.0, 1.566, 1.291, 3.0, 0.08322, 0.02724 } };
inline constexpr PentodeModel kKT66 { 9.1629, 1.64, 4543.0, 49.414, 0.9, 9.0e-04, 0.2, 0.2,
        { 4.822, 1128.0, 145.2, 4.315, 20.0, 1.787, 1.34, 2.0, 0.08276, 0.01671 } };
// a true pentode: the plate gives in early and gradually (n = 1), without the corner of a beam tube
inline constexpr PentodeModel kEL34 { 13.237, 1.7403, 2653.4, 46.002, 0.9, 9.0e-04, 0.2, 0.2,
        { 3.5798, 4000.0, 149.05, 7.3726, 44.403, 25.11, 1.0924, 1.0, 0.1451, 0.001 } };
} // namespace tubes

// ---------------------------------------------------------------------------
// exact reference model (used for tests and for building the tables)

constexpr double kGridFade = -6.2;
inline double gridLawExact(double vgk, double& d, double shift, double s) noexcept
{
    const double z = (vgk + shift) / s;
    double w = s * softplus(z), dw = sigmoid(z);
    if (z < kGridFade + 2.0) {
        // fades out to exactly nothing over the last nanoamperes: a grid without current costs
        // the solver nothing
        if (z <= kGridFade) { d = 0.0; return 0.0; }
        const double t = 0.5 * (z - kGridFade), b = t * t * (3.0 - 2.0 * t), db = 3.0 * t * (1.0 - t) / s;
        dw = dw * b + w * db;
        w *= b;
    }
    const double r = std::sqrt(w);
    d = 1.5 * r * dw;
    return w * r;
}

struct TriodeOut {
    double ip, ig;
    double dip_dvpk, dip_dvgk, dig_dvgk;
};

inline TriodeOut triodeExact(const TriodeModel& m, double kg1Scale, double vpk, double vgk) noexcept
{
    TriodeOut o {};
    const double q2 = m.kvb + vpk * vpk;
    const double q = std::sqrt(q2);
    vgk += m.vct;
    const double z = m.kp * (1.0 / m.mu + vgk / q);
    const double S = softplus(z), sg = sigmoid(z);
    const double E1 = vpk * S / m.kp;
    if (E1 > 1e-12) {
        const double kg1 = m.kg1 * kg1Scale;
        const double pw = std::pow(E1, m.ex - 1.0);
        o.ip = 2.0 * pw * E1 / kg1;
        const double dI_dE = 2.0 * m.ex * pw / kg1;
        o.dip_dvgk = dI_dE * vpk * sg / q;
        o.dip_dvpk = dI_dE * (S / m.kp - sg * vgk * vpk * vpk / (q2 * q));
    }
    double d = 0.0;
    o.ig = m.gridK * gridLawExact(vgk - m.vct, d, m.gridV, m.gridS);
    o.dig_dvgk = m.gridK * d;
    return o;
}

struct OneTube { typedef double V; };
struct TwoTubes { typedef Vec2 V; };   // two at once
template <class Tubes>
struct PentodeOutOf {
    typedef typename Tubes::V V;
    V ig1, ig2, ip;
    V J[3][3];   // rows: ig1, ig2, ip; columns: d/dVg1k, d/dVg2k, d/dVpk
};
using PentodeOut = PentodeOutOf<OneTube>;

// The cathode current follows both grids as in Koren's law, plus a slight pull of
// the plate that is weaker close to it (pull). The plate accepts at most limit(Vp); the smaller
// of the two wins, with a knee of adjustable sharpness. So the knee moves up with the
// current, all curves share one flank, and above the knee they keep rising a little, as in the data sheets.
inline double beamLimitExact(const BeamValues& b, double vpk, double& d) noexcept
{
    const double w = softplus(vpk);
    const double p = 1e-3 * b.g * std::pow(w, b.pe - 1.0);
    d = b.pe * p * sigmoid(vpk);
    return p * w;
}
inline double beamPullExact(const BeamValues& b, double vpk, double& d) noexcept
{
    const double w = softplus(vpk), e = b.dip * std::exp(-w / b.tau);
    d = (1.0 / b.mup + e / b.tau) * sigmoid(vpk);
    return w / b.mup - e;
}
// part of the cathode current that reaches the plate for x = I / (I + limit)
inline double beamShareExact(double n, double x, double& d) noexcept
{
    const double a = 1.0 - x;
    const double an = std::pow(a, n - 1.0), xn = std::pow(x, n - 1.0), N = an * a + xn * x;
    const double r = std::pow(N, -1.0 / n);
    d = -r - a * r / N * (xn - an);
    return a * r;
}
constexpr double kBeamFloor = 5e-4;   // A: keeps the ratio defined when both currents vanish

template <class Tubes>
struct BeamParts { typename Tubes::V ik, dik_dg1, dik_dg2, lim, dlim, dpull; };   // before the split

template <class Tubes, class Share>
BF_ALWAYS_INLINE inline PentodeOutOf<Tubes> beamSplit(const PentodeModel& m, const BeamParts<Tubes>& b, Share share) noexcept
{
    typedef typename Tubes::V V;
    PentodeOutOf<Tubes> o {};
    const V sum = 1.0 / (b.ik + kBeamFloor + b.lim);
    V ds;
    const V s = share((b.ik + kBeamFloor) * sum, ds);
    ds *= sum * sum;
    const V ds_di = ds * b.lim, ds_dv = -ds * (b.ik + kBeamFloor) * b.dlim;
    const V q = 1.0 / (b.ik + m.beam.i1);
    const V base = m.beam.sig * b.ik * q;
    o.ip = b.ik * s;
    o.ig2 = b.ik * (base + m.redist * (1.0 - s));
    const V dp = s + b.ik * ds_di;                                              // d Ip / d Ik
    const V dg = base * (1.0 + m.beam.i1 * q) + m.redist * (1.0 - s - b.ik * ds_di);   // d Ig2 / d Ik
    o.J[2][0] = dp * b.dik_dg1;
    o.J[2][1] = dp * b.dik_dg2;
    o.J[2][2] = dp * b.dik_dg1 * b.dpull + b.ik * ds_dv;
    o.J[1][0] = dg * b.dik_dg1;
    o.J[1][1] = dg * b.dik_dg2;
    o.J[1][2] = dg * b.dik_dg1 * b.dpull - m.redist * b.ik * ds_dv;
    return o;
}

inline PentodeOut pentodeExact(const PentodeModel& m, double kg1Scale, double vg1k, double vg2k, double vpk) noexcept
{
    double g2 = vg2k, dg2 = 1.0;
    if (g2 < 5.0) { g2 = 5.0; dg2 = 0.0; }
    BeamParts<OneTube> b {};
    const double pull = beamPullExact(m.beam, vpk, b.dpull);
    b.lim = beamLimitExact(m.beam, vpk, b.dlim);
    const double iq = 1.0 / std::sqrt(m.beam.kv2 + g2 * g2), e = vg1k + m.beam.vct + pull;
    const double z = m.kp * (1.0 / m.mu + e * iq);
    const double S = softplus(z), sg = sigmoid(z);
    const double k = 3.14159265358979323846 / (m.kg1 * kg1Scale) * std::pow(g2 / m.kp, m.ex);
    b.ik = k * std::pow(S, m.ex);
    const double di = k * m.ex * std::pow(S, m.ex - 1.0) * sg * m.kp;
    b.dik_dg1 = di * iq;
    b.dik_dg2 = (m.ex * b.ik / g2 - di * e * g2 * iq * iq * iq) * dg2;
    PentodeOut o = beamSplit(m, b, [&](double x, double& d) { return beamShareExact(m.beam.n, x, d); });
    double dg = 0.0;
    o.ig1 = m.gridK * gridLawExact(vg1k, dg, m.gridV, m.gridS);
    o.J[0][0] = m.gridK * dg;
    return o;
}

// ---------------------------------------------------------------------------
// cubic Hermite table: value and derivative at equidistant nodes;
// linear extrapolation outside the range (or a fixed value below, see lowZero).
// Stored as the polynomial of each interval, scaled so that x is in volts
class HermiteTable {
public:
    template <class Fn>   // fn(x, &deriv) -> value
    void build(double x0, double x1, int n, Fn fn, bool lowZero = false)
    {
        x0_ = x0; x1_ = x1; n_ = n;
        h_ = (x1 - x0) / (n - 1);
        invh_ = 1.0 / h_;
        lowZero_ = lowZero;
        cell_.resize(static_cast<size_t>(n - 1));
        double d0 = 0.0, v0 = fn(x0, d0);
        vLo_ = v0; dLo_ = d0;
        for (int k = 1; k < n; ++k) {
            double d1 = 0.0;
            const double v1 = fn(x0 + k * h_, d1);
            cell_[static_cast<size_t>(k - 1)] = makeCell(v0, d0 * h_, v1, d1 * h_);
            v0 = v1; d0 = d1;
        }
        vHi_ = v0; dHi_ = d0;
    }

    inline double eval(double x, double& d) const noexcept
    {
        if (!(x > x0_)) {   // also catches NaN (never expected; keeps the index in range)
            if (lowZero_ || x != x) { d = 0.0; return 0.0; }
            d = dLo_;
            return vLo_ + d * (x - x0_);
        }
        if (x >= x1_) {
            d = dHi_;
            return vHi_ + d * (x - x1_);
        }
        const double u = (x - x0_) * invh_;
        int i = static_cast<int>(u);
        if (i > n_ - 2) i = n_ - 2;
        const double t = u - i;
        const Cell& c = cell_[static_cast<size_t>(i)];
        const double q = c.c3 * t, p = q + c.c2, a = p * t + c.c1;   // a cubic and its slope
        d = ((p + q) * t + a) * invh_;
        return a * t + c.c0;
    }
    // two values at once, the first from the table a, the second from b: the same bits as one by one
    BF_ALWAYS_INLINE static inline Vec2 evalTwo(const HermiteTable& a, const HermiteTable& b, Vec2 x, Vec2& d) noexcept
    {
        if (!(x[0] > a.x0_ && x[0] < a.x1_ && x[1] > b.x0_ && x[1] < b.x1_)) return evalEnds(a, b, x, d);
        const Vec2 invh = { a.invh_, b.invh_ }, u = (x - Vec2 { a.x0_, b.x0_ }) * invh;
        int i = static_cast<int>(u[0]), k = static_cast<int>(u[1]);
        if (i > a.n_ - 2) i = a.n_ - 2;
        if (k > b.n_ - 2) k = b.n_ - 2;
        const Vec2 t = u - Vec2 { static_cast<double>(i), static_cast<double>(k) };
        const Cell &f = a.cell_[static_cast<size_t>(i)], &g = b.cell_[static_cast<size_t>(k)];
        const Vec2 q = Vec2 { f.c3, g.c3 } * t, p = q + Vec2 { f.c2, g.c2 }, s = p * t + Vec2 { f.c1, g.c1 };
        d = ((p + q) * t + s) * invh;
        return s * t + Vec2 { f.c0, g.c0 };
    }

private:
    static Vec2 evalEnds(const HermiteTable& a, const HermiteTable& b, Vec2 x, Vec2& d) noexcept
    {
        double da, db;
        const double ya = a.eval(x[0], da), yb = b.eval(x[1], db);
        d = Vec2 { da, db };
        return Vec2 { ya, yb };
    }
    struct Cell { double c0, c1, c2, c3; };   // half a cache line
    static Cell makeCell(double a, double da, double b, double db) noexcept
    {
        return { a, da, 3.0 * (b - a) - 2.0 * da - db, 2.0 * (a - b) + da + db };
    }
    std::vector<Cell> cell_;
    double vLo_ = 0.0, dLo_ = 0.0, vHi_ = 0.0, dHi_ = 0.0;
    double x0_ = 0.0, x1_ = 1.0, h_ = 1.0, invh_ = 1.0;
    int n_ = 2;
    bool lowZero_ = false;
};

// x^ex for x >= 0 (two ranges: fine near zero where the curvature is high)
class PowTable {
public:
    void build(double ex)
    {
        ex_ = ex;
        auto f = [ex](double x, double& d) {
            if (x <= 0.0) { d = 0.0; return 0.0; }
            d = ex * std::pow(x, ex - 1.0);
            return std::pow(x, ex);
        };
        mi_.build(0.0, 1.0, 2049, f);   // x^ex has unbounded curvature at 0
        lo_.build(1.0, 16.0, 1921, f);
        hi_.build(16.0, 1200.0, 2369, f);
    }
    inline double eval(double x, double& d) const noexcept
    {
        if (x <= 0.0) { d = 0.0; return 0.0; }
        if (x < 16.0) return x < 1.0 ? mi_.eval(x, d) : lo_.eval(x, d);
        return hi_.eval(x, d);
    }
    // the table for this x. (Below zero they go on with zero as well)
    inline const HermiteTable& at(double x) const noexcept { return x < 16.0 ? (x < 1.0 ? mi_ : lo_) : hi_; }
private:
    HermiteTable mi_, lo_, hi_;
    double ex_ = 1.4;
};

// the grid law of a tube; from where it starts it depends on how softly the current sets in
inline void buildGrid(HermiteTable& t, double shift, double soft, double top)
{
    const double low = kGridFade * soft - shift;
    t.build(low, top, static_cast<int>((top - low) * 128.0) + 1, [shift, soft](double v, double& d) { return gridLawExact(v, d, shift, soft); }, true);
}

// shared tables of one tube type
struct TriodeLut {
    TriodeModel m {};
    HermiteTable phi;      // softplus(z)^ex
    PowTable pw;           // x^ex
    HermiteTable grid;     // grid law (unit gridK)
    double unit = 1.0, invMu = 1.0;   // current = unit x Vpk^ex x phi; 1 / mu
    static constexpr double kMaxZ = 40.0;   // from here on softplus(z) = z and pw serves for phi as well

    void build(const TriodeModel& model)
    {
        m = model;
        const double ex = m.ex;
        phi.build(-40.0, kMaxZ, 1281, [ex](double z, double& d) {
            const double S = softplus(z);
            const double v = std::pow(S, ex);
            d = ex * std::pow(S, ex - 1.0) * sigmoid(z);
            return v;
        }, true);
        pw.build(ex);
        buildGrid(grid, m.gridV, m.gridS, 40.0);
        unit = 2.0 * std::pow(m.kp, -ex) / m.kg1;
        invMu = 1.0 / m.mu;
    }

    static const TriodeLut& get(const TriodeModel& model)
    {
        static std::mutex mtx;
        static TriodeLut cache[8];
        static int count = 0;
        std::lock_guard<std::mutex> lock(mtx);
        for (int k = 0; k < count; ++k)
            if (same(cache[k].m, model)) return cache[k];
        if (count >= 8) return cache[7];
        cache[count].build(model);
        return cache[count++];
    }
    static bool same(const TriodeModel& a, const TriodeModel& b) noexcept
    {
        return a.mu == b.mu && a.ex == b.ex && a.kg1 == b.kg1 && a.kp == b.kp && a.kvb == b.kvb && a.gridK == b.gridK
            && a.vct == b.vct && a.gridV == b.gridV && a.gridS == b.gridS;
    }
};

// fast triode: same equations as triodeExact, through the tables. gain: this many times the current (of the plate)
inline TriodeOut triode(const TriodeLut& L, double gain, double vpk, double vgk) noexcept
{
    TriodeOut o {};
    const TriodeModel& m = L.m;
    const double iq = 1.0 / std::sqrt(m.kvb + vpk * vpk);
    const double vg = vgk + m.vct;
    const double z = m.kp * (L.invMu + vg * iq);
    double dphi;
    const double phi = z < TriodeLut::kMaxZ ? L.phi.eval(z, dphi) : L.pw.eval(z, dphi);
    if (vpk > 0.0 && phi > 0.0) {
        double dpw;
        const double pw = L.pw.eval(vpk, dpw);
        const double k = L.unit * gain;   // Ip = k * Vpk^ex * phi(z)
        o.ip = k * pw * phi;
        const double dz_dvgk = m.kp * iq;
        const double dz_dvpk = -m.kp * vg * vpk * iq * iq * iq;
        o.dip_dvgk = k * pw * dphi * dz_dvgk;
        o.dip_dvpk = k * (dpw * phi + pw * dphi * dz_dvpk);
    }
    double dg;
    o.ig = m.gridK * L.grid.eval(vgk, dg);
    o.dig_dvgk = m.gridK * dg;
    return o;
}
// two triodes at once, in two thirds of the time: the same bits as one by one
BF_ALWAYS_INLINE inline void triodes(const TriodeLut& A, const TriodeLut& B, const double* gain, Vec2 vpk, Vec2 vgk, TriodeOut (&o)[2]) noexcept
{
    const Vec2 kp = { A.m.kp, B.m.kp }, q = Vec2 { A.m.kvb, B.m.kvb } + vpk * vpk;
    const Vec2 iq = 1.0 / Vec2 { std::sqrt(q[0]), std::sqrt(q[1]) };
    const Vec2 vg = vgk + Vec2 { A.m.vct, B.m.vct };
    const Vec2 z = kp * (Vec2 { A.invMu, B.invMu } + vg * iq);
    Vec2 dphi, dpw;
    const Vec2 phi = HermiteTable::evalTwo(z[0] < TriodeLut::kMaxZ ? A.phi : A.pw.at(z[0]), z[1] < TriodeLut::kMaxZ ? B.phi : B.pw.at(z[1]), z, dphi);
    const Vec2 pw = HermiteTable::evalTwo(A.pw.at(vpk[0]), B.pw.at(vpk[1]), vpk, dpw);   // nothing without a voltage at the plate
    const Vec2 k = Vec2 { A.unit, B.unit } * Vec2 { gain[0], gain[1] };
    const Vec2 ip = k * pw * phi;
    const Vec2 dz_dvgk = kp * iq, dz_dvpk = -kp * vg * vpk * iq * iq * iq;
    const Vec2 dg = k * pw * dphi * dz_dvgk, dp = k * (dpw * phi + pw * dphi * dz_dvpk);
    const TriodeLut* const L[2] = { &A, &B };
    for (int t = 0; t < 2; ++t) {
        double d;
        o[t].ip = ip[t];
        o[t].dip_dvgk = dg[t];
        o[t].dip_dvpk = dp[t];
        o[t].ig = L[t]->m.gridK * L[t]->grid.eval(vgk[t], d);
        o[t].dig_dvgk = L[t]->m.gridK * d;
    }
}

struct PentodeLut {
    PentodeModel m {};
    HermiteTable phi;      // softplus(z)^ex
    PowTable pw;           // x^ex
    HermiteTable share;    // beamShareExact
    HermiteTable limit[2], pull[2];   // functions of Vp, below and above kSplit
    HermiteTable grid;
    double unit = 1.0, invMu = 1.0;   // current = unit x Vg2k^ex x phi; 1 / mu
    static constexpr double kSplit = 60.0;

    void build(const PentodeModel& model)
    {
        m = model;
        const double ex = m.ex;
        phi.build(-40.0, 120.0, 2561, [ex](double z, double& d) {
            const double S = softplus(z);
            d = ex * std::pow(S, ex - 1.0) * sigmoid(z);
            return std::pow(S, ex);
        }, true);
        pw.build(ex);
        const BeamValues& b = m.beam;
        auto lim = [&b](double v, double& d) { return beamLimitExact(b, v, d); };
        auto pul = [&b](double v, double& d) { return beamPullExact(b, v, d); };
        limit[0].build(-40.0, kSplit, 801, lim);
        limit[1].build(kSplit, 1260.0, 601, lim);
        pull[0].build(-40.0, kSplit, 801, pul);
        pull[1].build(kSplit, 1260.0, 601, pul);
        share.build(0.0, 1.0, 2049, [&b](double x, double& d) { return beamShareExact(b.n, x, d); });
        buildGrid(grid, m.gridV, m.gridS, 80.0);
        unit = 3.14159265358979323846 * std::pow(m.kp, -ex) / m.kg1;
        invMu = 1.0 / m.mu;
    }

    static const PentodeLut& get(const PentodeModel& model)
    {
        static std::mutex mtx;
        static PentodeLut cache[8];
        static int count = 0;
        std::lock_guard<std::mutex> lock(mtx);
        for (int k = 0; k < count; ++k)
            if (same(cache[k].m, model)) return cache[k];
        if (count >= 8) return cache[7];
        cache[count].build(model);
        return cache[count++];
    }
    static bool same(const PentodeModel& a, const PentodeModel& b) noexcept
    {
        const BeamValues &x = a.beam, &y = b.beam;
        return a.mu == b.mu && a.kg1 == b.kg1 && a.kp == b.kp && a.redist == b.redist
            && a.gridK == b.gridK && a.ex == b.ex && a.gridV == b.gridV && a.gridS == b.gridS
            && x.vct == y.vct && x.kv2 == y.kv2 && x.mup == y.mup && x.dip == y.dip && x.tau == y.tau
            && x.g == y.g && x.pe == y.pe && x.n == y.n && x.sig == y.sig && x.i1 == y.i1;
    }
};

// fast pentode: same equations as pentodeExact, through the tables. gain: this many times the current (without the grid)
inline PentodeOut pentode(const PentodeLut& L, double gain, double vg1k, double vg2k, double vpk) noexcept
{
    const PentodeModel& m = L.m;
    double g2 = vg2k, dg2 = 1.0;
    if (g2 < 5.0) { g2 = 5.0; dg2 = 0.0; }
    BeamParts<OneTube> b;
    const int part = vpk > PentodeLut::kSplit ? 1 : 0;
    const double pull = L.pull[part].eval(vpk, b.dpull);
    b.lim = L.limit[part].eval(vpk, b.dlim);
    const double iq = 1.0 / std::sqrt(m.beam.kv2 + g2 * g2), e = vg1k + m.beam.vct + pull;
    double dphi, dpw;
    const double phi = L.phi.eval(m.kp * (L.invMu + e * iq), dphi);
    const double pw = L.pw.eval(g2, dpw);
    const double k = L.unit * gain;
    b.ik = k * pw * phi;
    const double di = k * pw * dphi * m.kp;
    b.dik_dg1 = di * iq;
    b.dik_dg2 = (k * dpw * phi - di * e * g2 * iq * iq * iq) * dg2;
    PentodeOut o = beamSplit(m, b, [&](double x, double& d) { return L.share.eval(x, d); });
    double dg;
    o.ig1 = m.gridK * L.grid.eval(vg1k, dg);
    o.J[0][0] = m.gridK * dg;
    return o;
}
// two pentodes of one type at once, in two thirds of the time: the same bits as one by one, but without the currents of the
// control grids
BF_ALWAYS_INLINE inline PentodeOutOf<TwoTubes> pentodes(const PentodeLut& L, const double* gain, Vec2 vg1k, Vec2 vg2k, Vec2 vpk) noexcept
{
    const PentodeModel& m = L.m;
    const Vec2 g2 = { maxOf(5.0, vg2k[0]), maxOf(5.0, vg2k[1]) }, dg2 = { vg2k[0] < 5.0 ? 0.0 : 1.0, vg2k[1] < 5.0 ? 0.0 : 1.0 };
    BeamParts<TwoTubes> b;
    const int p0 = vpk[0] > PentodeLut::kSplit ? 1 : 0, p1 = vpk[1] > PentodeLut::kSplit ? 1 : 0;
    const Vec2 pull = HermiteTable::evalTwo(L.pull[p0], L.pull[p1], vpk, b.dpull);
    b.lim = HermiteTable::evalTwo(L.limit[p0], L.limit[p1], vpk, b.dlim);
    const Vec2 q = m.beam.kv2 + g2 * g2;
    const Vec2 iq = 1.0 / Vec2 { std::sqrt(q[0]), std::sqrt(q[1]) }, e = vg1k + m.beam.vct + pull;
    Vec2 dphi, dpw;
    const Vec2 phi = HermiteTable::evalTwo(L.phi, L.phi, m.kp * (L.invMu + e * iq), dphi);
    const Vec2 pw = HermiteTable::evalTwo(L.pw.at(g2[0]), L.pw.at(g2[1]), g2, dpw);
    const Vec2 k = L.unit * Vec2 { gain[0], gain[1] };
    b.ik = k * pw * phi;
    const Vec2 di = k * pw * dphi * m.kp;
    b.dik_dg1 = di * iq;
    b.dik_dg2 = (k * dpw * phi - di * e * g2 * iq * iq * iq) * dg2;
    return beamSplit(m, b, [&](Vec2 x, Vec2& d) BF_ALWAYS_INLINE { return HermiteTable::evalTwo(L.share, L.share, x, d); });
}

} // namespace ckt
} // namespace bf
