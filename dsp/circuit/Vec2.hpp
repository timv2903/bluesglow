// Bluesglow – circuit simulation: two numbers at a time
#pragma once

#ifdef BLUESGLOW_SANITIZED
#define BF_ALWAYS_INLINE   // with a check at every access, the unrolled code takes the compiler gigabytes
#else
#define BF_ALWAYS_INLINE __attribute__((always_inline))
#endif

namespace bf {
namespace ckt {

// SSE2 / NEON, as a vector extension of GCC and Clang
typedef double Vec2 __attribute__((vector_size(16), may_alias));
inline Vec2* asVec(double* x) noexcept { return reinterpret_cast<Vec2*>(x); }
inline const Vec2* asVec(const double* x) noexcept { return reinterpret_cast<const Vec2*>(x); }

} // namespace ckt
} // namespace bf
