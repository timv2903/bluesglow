// Bluesglow – circuit simulation: the small system of equations inside every Newton step
//
// (I - J F) w = J g for the port currents: J holds the slopes of the tubes, F what the network
// makes of their currents. This is the innermost loop of the whole plugin. So:
//  - which entries of J can be other than zero is known when compiling (Dev::nz), and all
//    loops are unrolled
//  - ports without current drop out. Which ones may do so together, says the device
//    (Dev::kIdle, for instance a grid, or plate and screen of a tube that is cut off). Each
//    combination has its own code, chosen once per step
#pragma once

#include "Vec2.hpp"

#include <array>
#include <cmath>
#include <utility>

namespace bf {
namespace ckt {

// fn(0) ... fn(N - 1) with the number as a compile-time constant
template <class Fn, int... I>
BF_ALWAYS_INLINE inline void unrollOver(std::integer_sequence<int, I...>, Fn&& fn) noexcept { (fn(std::integral_constant<int, I> {}), ...); }
template <int N, class Fn>
BF_ALWAYS_INLINE inline void unroll(Fn&& fn) noexcept { unrollOver(std::make_integer_sequence<int, N> {}, fn); }

// structural non-zeros of a device Jacobian: Dev::nz(k, b) if the device
// declares it, otherwise dense
template <class Dev, class = void>
struct HasPattern { static constexpr bool value = false; };
template <class Dev>
struct HasPattern<Dev, decltype(void(Dev::nz(0, 0)))> { static constexpr bool value = true; };

template <class Dev>
constexpr bool devNz(int k, int b) noexcept
{
    if constexpr (HasPattern<Dev>::value) return Dev::nz(k, b);
    else return true;
}

// sets of ports (bit masks) that can be without current: Dev::kIdle
template <class Dev, class = void>
struct IdleSets { static constexpr std::array<unsigned, 1> set = { 0u }; static constexpr int count = 0; };
template <class Dev>
struct IdleSets<Dev, decltype(void(Dev::kIdle))> { static constexpr auto set = Dev::kIdle; static constexpr int count = static_cast<int>(Dev::kIdle.size()); };

// F, by columns for products and by rows for the matrix
template <int P>
struct PortMatrix {
    static constexpr int H = (P + 1) / 2, PP = 2 * H;   // vectors, padded length
    alignas(16) Vec2 col[P][H] = {}, row[P][H] = {};

    void set(const double (&f)[P][P]) noexcept
    {
        for (int a = 0; a < P; ++a)
            for (int b = 0; b < P; ++b) col[b][a / 2][a % 2] = row[a][b / 2][b % 2] = f[a][b];
    }
    // y += F x
    BF_ALWAYS_INLINE inline void add(const double* x, double* y) const noexcept
    {
        Vec2* out = asVec(y);
        unroll<P>([&](auto b) BF_ALWAYS_INLINE {
            const Vec2 k = { x[b], x[b] };
            unroll<H>([&](auto h) BF_ALWAYS_INLINE { out[h] += k * col[b][h]; });
        });
    }
};

// the factors of I - J F, kept for the prediction of the next sample
template <int P>
struct PortFactors {
    double lu[P][P] = {}, inv[P] = {};   // inv: 1 / pivots
    int which = 0;                       // which ports carry current
};

template <class Dev, int P>
class PortSolver {
public:
    using Factors = PortFactors<P>;

    // factorises I - J F; false if a pivot is too small. Without pivoting: the matrices
    // of a passive network with tubes have pivots around or above 1
    static inline bool factor(const double (&J)[P][P], const PortMatrix<P>& F, Factors& f) noexcept
    {
        f.which = active(J);
        return kFactor[static_cast<size_t>(f.which)](J, F, f);
    }
    // factorises and solves for g: w = the change of the currents, d = g + F w that of the voltages
    static inline bool step(const double (&J)[P][P], const PortMatrix<P>& F, Factors& f, const double* g, double* w, double* d) noexcept
    {
        f.which = active(J);
        return kStep[static_cast<size_t>(f.which)](J, F, f, g, w, d);
    }
    // the same for two g and push at once: pairs of numbers, one of each
    static inline void solveTwo(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f, const double* g, const double* push, double* w, double* d) noexcept
    {
        kSolveTwo[static_cast<size_t>(f.which)](J, F, f, g, push, w, d);
    }
    // solves with the last factors. push: currents the inputs of the device add at constant port voltages
    static inline void solve(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f, const double* g, const double* push, double* w, double* d) noexcept
    {
        kSolve[static_cast<size_t>(f.which)](J, F, f, g, push, w, d);
    }

private:
    static constexpr int kSets = IdleSets<Dev>::count, kCases = 1 << kSets;
    static constexpr size_t kTable = static_cast<size_t>(kCases);

    // the sets with current, one bit each
    BF_ALWAYS_INLINE static inline int active(const double (&J)[P][P]) noexcept
    {
        int c = 0;
        unroll<kSets * P * P>([&](auto n) BF_ALWAYS_INLINE {
            constexpr int s = n / (P * P), a = n / P % P, b = n % P;
            if constexpr (inSet(s, a, b)) c |= static_cast<int>(J[a][b] != 0.0) << s;
        });
        return c;
    }
    // does the slope J[a][b] tell whether the set s has current?
    static constexpr bool inSet(int s, int a, int b) noexcept
    {
        return ((IdleSets<Dev>::set[static_cast<size_t>(s)] >> a) & 1u) != 0 && devNz<Dev>(a, b);
    }
    static constexpr unsigned ports(int which) noexcept
    {
        unsigned m = (1u << P) - 1u;
        for (int s = 0; s < kSets; ++s)
            if (((which >> s) & 1) == 0) m &= ~IdleSets<Dev>::set[static_cast<size_t>(s)];
        return m;
    }
    static constexpr int number(unsigned m) noexcept { int n = 0; for (; m != 0; m >>= 1) n += static_cast<int>(m & 1u); return n; }
    // the n-th port in the set m
    static constexpr int port(unsigned m, int n) noexcept
    {
        for (int a = 0; a < P; ++a)
            if (((m >> a) & 1u) != 0 && n-- == 0) return a;
        return 0;
    }

    // row A of I - J F
    template <int A>
    BF_ALWAYS_INLINE static inline void row(const double (&J)[P][P], const PortMatrix<P>& F, Vec2* m) noexcept
    {
        constexpr int H = PortMatrix<P>::H;
        unroll<H>([&](auto h) BF_ALWAYS_INLINE { m[h] = Vec2 { 2 * h == A ? 1.0 : 0.0, 2 * h + 1 == A ? 1.0 : 0.0 }; });
        unroll<P>([&](auto k) BF_ALWAYS_INLINE {
            if constexpr (devNz<Dev>(A, k)) {
                const Vec2 j = { J[A][k], J[A][k] };
                unroll<H>([&](auto h) BF_ALWAYS_INLINE { m[h] -= j * F.row[k][h]; });
            }
        });
    }
    // row A of J times x. V: double, or Vec2 for two right hand sides
    template <int A, class V>
    BF_ALWAYS_INLINE static inline V slope(const double (&J)[P][P], const V* x) noexcept
    {
        V s = {};
        unroll<P>([&](auto k) BF_ALWAYS_INLINE { if constexpr (devNz<Dev>(A, k)) s += J[A][k] * x[k]; });
        return s;
    }

    // step C of the elimination
    template <unsigned M, int C>
    BF_ALWAYS_INLINE static inline bool eliminate(Vec2 (*m)[PortMatrix<P>::H], Factors& f) noexcept
    {
        constexpr int N = number(M), ic = port(M, C), h0 = ic / 2, H = PortMatrix<P>::H;
        const double pivot = m[C][h0][ic % 2], v = 1.0 / pivot;
        f.inv[C] = v;
        unroll<N - 1 - C>([&](auto r) BF_ALWAYS_INLINE {
            constexpr int k = C + 1 + r;
            const double q = m[k][h0][ic % 2] * v;
            const Vec2 qq = { q, q };
            unroll<H - h0>([&](auto h) BF_ALWAYS_INLINE { m[k][h0 + h] -= qq * m[C][h0 + h]; });
            f.lu[k][C] = q;
        });
        unroll<N - 1 - C>([&](auto r) BF_ALWAYS_INLINE {
            constexpr int b = C + 1 + r, ib = port(M, b);
            f.lu[C][b] = m[C][ib / 2][ib % 2];
        });
        return std::fabs(pivot) > 1e-2;
    }
    // row C of the two triangular systems
    template <int C, class V>
    BF_ALWAYS_INLINE static inline V forward(const Factors& f, const V* r, V s) noexcept
    {
        unroll<C>([&](auto c) BF_ALWAYS_INLINE { s -= f.lu[C][c] * r[c]; });
        return s;
    }
    template <int N, int C, class V>
    BF_ALWAYS_INLINE static inline V backward(const Factors& f, const V* r) noexcept
    {
        V s = r[C];
        unroll<N - 1 - C>([&](auto j) BF_ALWAYS_INLINE { s -= f.lu[C][C + 1 + j] * r[C + 1 + j]; });
        return s * f.inv[C];
    }

    template <int WHICH>
    BF_ALWAYS_INLINE static inline bool factorAt(const double (&J)[P][P], const PortMatrix<P>& F, Factors& f) noexcept
    {
        constexpr unsigned M = ports(WHICH);
        constexpr int N = number(M);
        // whole rows, two columns at a time: those of the idle ports are along for the ride
        Vec2 m[N > 0 ? N : 1][PortMatrix<P>::H];
        unroll<N>([&](auto a) BF_ALWAYS_INLINE { row<port(M, a)>(J, F, m[a]); });
        bool ok = true;
        unroll<N>([&](auto c) BF_ALWAYS_INLINE { ok &= eliminate<M, c>(m, f); });
        return ok;
    }
    template <int WHICH, bool PUSH>
    BF_ALWAYS_INLINE static inline void solveAt(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f,
                                                const double* g, const double* push, double* w, double* d) noexcept
    {
        constexpr unsigned M = ports(WHICH);
        constexpr int N = number(M), H = PortMatrix<P>::H;
        double r[N > 0 ? N : 1];
        unroll<N>([&](auto a) BF_ALWAYS_INLINE {
            constexpr int ia = port(M, a);
            double s = slope<ia>(J, g);
            if constexpr (PUSH) s += push[ia];
            r[a] = forward<a>(f, r, s);
        });
        unroll<N>([&](auto n) BF_ALWAYS_INLINE { r[N - 1 - n] = backward<N, N - 1 - n>(f, r); });
        Vec2* out = asVec(d);
        const Vec2* in = asVec(g);
        Vec2 sum[H];
        unroll<H>([&](auto h) BF_ALWAYS_INLINE { sum[h] = in[h]; });
        unroll<P>([&](auto a) BF_ALWAYS_INLINE { w[a] = 0.0; });
        unroll<N>([&](auto a) BF_ALWAYS_INLINE {
            constexpr int ia = port(M, a);
            w[ia] = r[a];
            const Vec2 k = { r[a], r[a] };
            unroll<H>([&](auto h) BF_ALWAYS_INLINE { sum[h] += k * F.col[ia][h]; });
        });
        unroll<H>([&](auto h) BF_ALWAYS_INLINE { out[h] = sum[h]; });
    }

    template <int WHICH>
    BF_ALWAYS_INLINE static inline void solveTwoAt(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f,
                                                   const double* gs, const double* pushes, double* ws, double* ds) noexcept
    {
        const Vec2* const g = asVec(gs);
        const Vec2* const push = asVec(pushes);
        Vec2* const w = asVec(ws);
        Vec2* const d = asVec(ds);
        constexpr unsigned M = ports(WHICH);
        constexpr int N = number(M);
        Vec2 r[N > 0 ? N : 1];
        unroll<N>([&](auto a) BF_ALWAYS_INLINE {
            constexpr int ia = port(M, a);
            r[a] = forward<a>(f, r, slope<ia>(J, g) + push[ia]);
        });
        unroll<N>([&](auto n) BF_ALWAYS_INLINE { r[N - 1 - n] = backward<N, N - 1 - n>(f, r); });
        unroll<P>([&](auto a) BF_ALWAYS_INLINE { w[a] = Vec2 { 0.0, 0.0 }; });
        unroll<N>([&](auto a) BF_ALWAYS_INLINE { w[port(M, a)] = r[a]; });
        unroll<P>([&](auto k) BF_ALWAYS_INLINE {
            Vec2 s = g[k];
            unroll<N>([&](auto a) BF_ALWAYS_INLINE { s += r[a] * F.col[port(M, a)][k / 2][k % 2]; });
            d[k] = s;
        });
    }

    using FactorFn = bool (*)(const double (&)[P][P], const PortMatrix<P>&, Factors&) noexcept;
    using SolveFn = void (*)(const double (&)[P][P], const PortMatrix<P>&, const Factors&, const double*, const double*, double*, double*) noexcept;
    using StepFn = bool (*)(const double (&)[P][P], const PortMatrix<P>&, Factors&, const double*, double*, double*) noexcept;

    template <int WHICH>
    static bool factorCase(const double (&J)[P][P], const PortMatrix<P>& F, Factors& f) noexcept { return factorAt<WHICH>(J, F, f); }
    template <int WHICH>
    static void solveCase(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f,
                          const double* g, const double* push, double* w, double* d) noexcept { solveAt<WHICH, true>(J, F, f, g, push, w, d); }
    template <int WHICH>
    static void solveTwoCase(const double (&J)[P][P], const PortMatrix<P>& F, const Factors& f,
                             const double* g, const double* push, double* w, double* d) noexcept { solveTwoAt<WHICH>(J, F, f, g, push, w, d); }
    template <int WHICH>
    static bool stepCase(const double (&J)[P][P], const PortMatrix<P>& F, Factors& f, const double* g, double* w, double* d) noexcept
    {
        if (!factorAt<WHICH>(J, F, f)) return false;
        solveAt<WHICH, false>(J, F, f, g, nullptr, w, d);
        return true;
    }
    template <int... I>
    static constexpr std::array<FactorFn, kTable> factors(std::integer_sequence<int, I...>) noexcept { return { { &factorCase<I>... } }; }
    template <int... I>
    static constexpr std::array<SolveFn, kTable> solves(std::integer_sequence<int, I...>) noexcept { return { { &solveCase<I>... } }; }
    template <int... I>
    static constexpr std::array<SolveFn, kTable> solvesTwo(std::integer_sequence<int, I...>) noexcept { return { { &solveTwoCase<I>... } }; }
    template <int... I>
    static constexpr std::array<StepFn, kTable> steps(std::integer_sequence<int, I...>) noexcept { return { { &stepCase<I>... } }; }
    static constexpr std::array<FactorFn, kTable> kFactor = factors(std::make_integer_sequence<int, kCases> {});
    static constexpr std::array<SolveFn, kTable> kSolve = solves(std::make_integer_sequence<int, kCases> {});
    static constexpr std::array<SolveFn, kTable> kSolveTwo = solvesTwo(std::make_integer_sequence<int, kCases> {});
    static constexpr std::array<StepFn, kTable> kStep = steps(std::make_integer_sequence<int, kCases> {});
};

} // namespace ckt
} // namespace bf
