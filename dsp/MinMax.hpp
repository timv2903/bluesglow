// Bluesglow – minimum and maximum for the inner loops
//
// std::fmax and std::fmin are calls into the C library, because they have to sort out NaN and
// signed zeros. In the solvers these calls took 5 to 10 % of the time. These compile to one
// instruction. Like std::fmax they ignore a NaN in the new value x.
#pragma once

namespace bf {

inline double maxOf(double most, double x) noexcept { return x > most ? x : most; }
inline double minOf(double least, double x) noexcept { return x < least ? x : least; }

} // namespace bf
