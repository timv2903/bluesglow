// Bluesglow – circuit simulation: exponential function for the diodes and transistors
//
// exp(x) for |x| < 700, two values at a time, relative error below 2e-12: about five times
// as fast as the one of the C library, and the same bits on every platform.
#pragma once

#include "Vec2.hpp"

#ifdef __FAST_MATH__
#error "-ffast-math optimises the rounding of fastExp() away, and all checks for NaN: build without it"
#endif

namespace bf {
namespace ckt {

typedef long long Vec2i __attribute__((vector_size(16)));

inline Vec2 all(double v) noexcept { return Vec2 { v, v }; }

inline Vec2 fastExp(Vec2 x) noexcept
{
    // x = n ln 2 + r, |r| <= ln 2 / 2. Adding 1.5 x 2^52 rounds to the nearest integer and
    // leaves it in the lowest bits of the number
    const Vec2 shift = all(6755399441055744.0);
    const Vec2 t = x * all(1.4426950408889634) + shift, n = t - shift;
    const Vec2 r = (x - n * all(0.693145751953125)) - n * all(1.42860682030941723212e-6);
    const Vec2 r2 = r * r, r4 = r2 * r2;
    const Vec2 lo = (all(1.0) + r) + r2 * (all(1.0 / 2) + r * all(1.0 / 6));
    const Vec2 mi = (all(1.0 / 24) + r * all(1.0 / 120)) + r2 * (all(1.0 / 720) + r * all(1.0 / 5040));
    const Vec2 hi = (all(1.0 / 40320) + r * all(1.0 / 362880)) + r2 * all(1.0 / 3628800);
    const Vec2 p = lo + r4 * (mi + r4 * hi);
    const Vec2i one = { 0x3ff0000000000000LL, 0x3ff0000000000000LL };
    const Vec2 scale = reinterpret_cast<Vec2>((reinterpret_cast<Vec2i>(t) << 52) + one);   // 2^n
    return p * scale;
}
inline double fastExp(double x) noexcept { return fastExp(all(x))[0]; }

} // namespace ckt
} // namespace bf
