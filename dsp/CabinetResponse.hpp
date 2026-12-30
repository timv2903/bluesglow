// Bluesglow – from the terminals of the loudspeaker to the microphone, as impulse responses
//
// For every cabinet, the voltage at its speakers is followed all the way to the output of a
// microphone in front of it:
//
//   voltage -> voice coil (the same values as in the power amp's circuit, Speaker.hpp)
//           -> cone with its break-up (SpeakerCone.hpp)
//           -> sound of every piece of the cone at the microphone, near field included
//              + the other speakers of the cabinet
//              + the sound that bends around the edges of the cabinet
//              + the back of the cone, out of phase, if the cabinet is open
//           -> microphone: pressure, pressure gradient (proximity effect), capsule
//
// All of this is linear and does not change while playing (what does change with the level is
// in Speaker.hpp), so the result is one impulse response for each place of the microphone. They
// are calculated on a grid of positions and distances, once per sample rate, and shared by
// all engines. Cabinet.hpp plays them and blends between neighbours when a microphone moves.
//
// No recordings of cabinets are contained. The cones were fitted to published response curves of 10"
// and 12" guitar speakers (15": to the data sheet), and all of them to the balance of close microphones in front of real
// speakers as well, see docs/speaker.md.
#pragma once

#include "Filters.hpp"
#include "IrConvolver.hpp"
#include "SpeakerCone.hpp"
#include "circuit/CircuitAmp.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace bf {

enum MicType : int { kMicDynamic = 0, kMicRibbon, kMicCondenser, kNumMicTypes };

struct CabinetDesign {
    ConeDesign cone;
    int others;                 // more speakers next to the one with the microphone, m
    double otherX[3], otherY[3];
    double width, height;       // of the baffle, m
    double around;              // way from the back of the cone to the edge of the baffle, m
    double open;                // 0 = closed back .. 1 = open back
    double reach;               // distance from the centre at POSITION 10, m
    double q;                   // total Q of the resonance in this cabinet: published curves at the resonance
                                // of the bare speaker, raised as far as the cabinet raises the frequency
    double level;               // dB, see CabinetResponses::loudness()
    double offX = 0.0, offY = 0.0;   // speaker with the microphone: from the middle of the baffle, away from the others, m
    double coilL = 0.5e-3, coilR = 20.0;   // of the voice coil, in parallel. Not those of the load: fitted together
                                           // with the paper, to curves at constant voltage
    double mids = 0.0;          // dB around 530 Hz close to the cone, by comparison: see Source::field()
};

// ---------------------------------------------------------------------------
// radix 2, without 1/n. (The factors are not thread_local: MinGW frees such objects wrongly
// when a thread ends, which crashes on Windows but not under wine.)
class InverseFft {
public:
    using cd = std::complex<double>;
    explicit InverseFft(int n = 2) : turns_(static_cast<size_t>(n / 2))
    {
        for (int i = 0; i < n / 2; ++i) turns_[static_cast<size_t>(i)] = std::polar(1.0, 2.0 * kPi * i / n);
    }
    int size() const noexcept { return static_cast<int>(2 * turns_.size()); }
    void run(std::vector<cd>& x) const
    {
        const std::vector<cd>& tw = turns_;
        const size_t n = x.size();
        for (size_t i = 1, j = 0; i < n; ++i) {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(x[i], x[j]);
        }
        for (size_t half = 1; half < n; half <<= 1) {
            const size_t step = n / (2 * half);
            for (size_t s = 0; s < n; s += 2 * half)
                for (size_t k = 0; k < half; ++k) {
                    const double wr = tw[k * step].real(), wi = tw[k * step].imag();
                    const cd a = x[s + k], c = x[s + k + half];
                    const cd d(c.real() * wr - c.imag() * wi, c.real() * wi + c.imag() * wr);
                    x[s + k] = a + d;
                    x[s + k + half] = a - d;
                }
        }
    }

private:
    std::vector<cd> turns_;
};

// ---------------------------------------------------------------------------
class CabinetResponses {
public:
    using cd = std::complex<double>;
    static constexpr int B = 64, N = 2 * B, K = B + 1, kStride = 68;   // block of the convolution, bins (padded)
    static constexpr int kPositions = 17, kDistances = 9, kCabs = 7;
    // one more distance behind the last one: without it the blend up to 60 cm would have nothing on its far side
    static constexpr int kRows = kDistances + 1;
    // Test build of 13.2: behind the cabinets those three that 13.2 changes, as in 13.1
    static constexpr int kSets = kCabs + 3;
    static int set(int which, bool as131) noexcept
    {
        return !as131 ? which : (which == 1 ? kCabs : (which == 3 ? kCabs + 1 : (which == 4 ? kCabs + 2 : which)));
    }
    // which: 1x12 open, 2x12 open, 4x10, 1x12 closed, 2x12 oval, 4x12 closed, 1x15 open
    static const CabinetDesign& design(int which) noexcept
    {
        static const CabinetDesign d[kSets] = {
            { { .019, .124, .139, 0.0660, 0.488, 0.484e-3, 0.200e-3, 4.29e9, 400, 0.140, 0.0738e9, 0.354e-3, 0.080, 1.13e-3, 0.0224, 0.0045, 4.00e9, .450e-3, 0.167, 0.0080 },
              0, {}, {}, .47, .42, .46, 1.0, .115, 0.65, 0.0, 0.0, 0.0, 0.154e-3, 9.0, 2.0 },
            { { .022, .124, .139, 0.0564, 0.037, 0.372e-3, 0.649e-3, 3.82e9, 513, 0.040, 0.952e9, 0.181e-3, 0.080, 0.177e-3, 0.0324, 0.0054, 1.41e9, .317e-3, 0.058, 0.0030 },
              1, { .33 }, { 0.0 }, .66, .48, .50, 1.0, .115, 0.61, 0.0, 0.0, 0.0, 0.553e-3, 67.7, 0.0 },
            { { .0127, .102, .116, 0.0465, 0.080, 0.6e-3, 0.2e-3, 3.32e9, 410, 0.040, 1.50e9, 0.158e-3, 0.135, 1.15e-3, 0.0328, 0.0115, 0.398e9, .375e-3, 0.227, 0.0016 },
              3, { .27, 0.0, .27 }, { 0.0, .27, .27 }, .60, .58, .46, 1.0, .095, 0.55, 0.5, -.135, .135, 0.112e-3, 50.0, 2.0 },
            { { .022, .124, .139, 0.0660, 0.069, 0.356e-3, 0.533e-3, 3.03e9, 550, 0.042, 0.451e9, 0.250e-3, 0.102, 0.438e-3, 0.0308, 0.0080, 0.300e9, .360e-3, 0.040, 0.0032 },
              0, {}, {}, .48, .46, 0.0, 0.0, .115, 0.98, -0.2, 0.0, 0.0, 0.740e-3, 11.3, 2.0 },
            { { .022, .124, .139, 0.0615, 0.084, 0.308e-3, 0.554e-3, 3.61e9, 508, 0.040, 0.809e9, 0.425e-3, 0.080, 0.066e-3, 0.0301, 0.0119, 1.09e9, .328e-3, 0.040, 0.0034 },
              1, { .33 }, { 0.0 }, .70, .50, .56, 0.5, .115, 0.67, 0.2, 0.0, 0.0, 0.773e-3, 15.2, 2.0 },
            { { .022, .124, .139, 0.0660, 0.073, 0.223e-3, 0.65e-3, 3.59e9, 594, 0.098, 1.268e9, 0.124e-3, 0.143, 0.24e-3, 0.0303, 0.0125, 0.481e9, .322e-3, 0.04, 0.0030 },
              3, { .36, 0.0, .36 }, { 0.0, .354, .354 }, .755, .743, 0.0, 0.0, .115, 0.90, 0.0, -.18, .177, 0.441e-3, 13.1, 2.0 },
            // its dome is aluminium: wall and stiffness here are those of a dome with the density of paper that weighs as much
            { { .051, .160, .1775, 0.0760, 0.500, 0.457e-3, 0.634e-3, 5.27e9, 447, 0.140, 0.794e9, 0.188e-3, 0.597, 1.17e-3, 0.0534, 0.0130, 13.0e9, .577e-3, 0.010, 0.0147 },
              0, {}, {}, .61, .47, .50, 1.0, .145, 0.22, 1.8, 0.0, 0.0, 0.400e-3, 38.0, 0.0 },
            // as in 13.1, to compare: 2x12 open, 1x12 closed, 2x12 oval
            { { .022, .124, .139, 0.0600, 0.234, 0.397e-3, 0.6e-3, 5.99e9, 723, 0.050, 0.702e9, 0.216e-3, 0.081, 0.26e-3, 0.0399, 0.0116, 2.85e9, .3e-3, 0.05, 0.0060 },
              1, { .33 }, { 0.0 }, .66, .48, .50, 1.0, .115, 0.61, 0.0 },
            { { .022, .124, .139, 0.0620, 0.500, 0.315e-3, 0.6e-3, 4.56e9, 750, 0.050, 0.0894e9, 0.12e-3, 0.316, 0.84e-3, 0.0396, 0.0160, 0.869e9, .3e-3, 0.05, 0.0060 },
              0, {}, {}, .48, .46, 0.0, 0.0, .115, 0.98, -0.2 },
            { { .022, .124, .139, 0.0620, 0.121, 0.449e-3, 0.6e-3, 5.65e9, 750, 0.050, 0.436e9, 0.266e-3, 0.080, 0.32e-3, 0.0419, 0.0114, 3.33e9, .3e-3, 0.05, 0.0060 },
              1, { .33 }, { 0.0 }, .70, .50, .56, 0.5, .115, 0.67, 0.2 },
        };
        return d[which];
    }
    // type of the circuit's load (CircuitAmp.hpp) and of the parameter Cabinet
    static int circuitCab(int which) noexcept
    {
        static const int of131[] = { 1, 3, 4 };
        if (which >= kCabs) which = of131[which - kCabs];
        return which < 4 ? which + 1 : which + 2;
    }

    static double positionMeters(int which, double position) noexcept { return design(which).reach * position; }
    static double distanceMeters(double distance) noexcept { return 0.02 * std::pow(30.0, distance); }   // 2 .. 60 cm

    // responses at this rate; not on the audio thread
    static const CabinetResponses& get(double fs)
    {
        static std::mutex mutex;
        static std::vector<std::unique_ptr<const CabinetResponses>> sets;
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& s : sets)
            if (s->fs_ == fs) return *s;
        sets.push_back(std::unique_ptr<const CabinetResponses>(new CabinetResponses(fs)));
        return *sets.back();
    }

    int parts() const noexcept { return parts_; }          // of the convolution behind the first B samples
    int length() const noexcept { return (parts_ + 1) * B; }
    // the first B samples (reversed), then re/im of all partitions, kStride each
    int stride() const noexcept { return B + 2 * parts_ * kStride; }
    const float* data(int which, int type, int position, int distance) const noexcept
    {
        return data_[which].data() + static_cast<size_t>(stride()) * static_cast<size_t>((type * kPositions + position) * kRows + distance);
    }

    // -----------------------------------------------------------------------
    // one cabinet: its cone, solved for all frequencies, then as many microphones as needed
    class Source {
    public:
        Source(int which, double df, int bins) : d_(design(which)), df_(df), bins_(bins)
        {
            const ConeShell shell(d_.cone);
            // neighbouring rings radiate together
            for (int e = 0; e < ConeShell::kElements; e += 2) {
                const ConeShell::Ring &a = shell.ring(e), &b = shell.ring(e + 1);
                const double area = a.area + b.area;
                if (area <= 0.0) continue;
                rings_.push_back({ (a.area * a.r + b.area * b.r) / area, (a.area * a.z + b.area * b.z) / area - d_.cone.depth, e });
            }
            const size_t n = static_cast<size_t>(bins);
            flow_.assign(rings_.size() * n, cd());
            side_.assign(n, cd());

            // the resonance of the speaker in its cabinet, as the power amp sees it
            const ckt::SpeakerValues s = ckt::makeSpeaker(circuitCab(which));
            const double w0 = 1.0 / std::sqrt(s.lres * s.cres), mass = shell.paperMass() + d_.cone.coilMass;
            constexpr double kMechanicalQ = 5.0;
            const double bl2 = w0 * mass * s.re * (1.0 / d_.q - 1.0 / kMechanicalQ), bl = std::sqrt(bl2);
            const double drag = w0 * mass / kMechanicalQ;
            cd v[ConeShell::kElements];
            const double spring = w0 * (1.0 / shell.solve(w0 / (2.0 * kPi), v)).imag();
            for (int k = 1; k < bins; ++k) {
                const double f = k * df, w = 2.0 * kPi * f;
                const cd jw(0.0, w), own = shell.solve(f, v);
                const cd force = 1.0 + own * (spring / jw + drag);   // what else holds the coil
                const cd coil = s.re + jw * d_.coilL * d_.coilR / (jw * d_.coilL + d_.coilR);
                const cd perVolt = bl / (coil * force + bl2 * own);
                for (size_t g = 0; g < rings_.size(); ++g) {
                    const int e = rings_[g].element;
                    const cd q = perVolt * (v[e] * shell.ring(e).area + v[e + 1] * shell.ring(e + 1).area) * jw * (kAirDensity / (2.0 * kPi));
                    flow_[g * n + static_cast<size_t>(k)] = q;
                    side_[static_cast<size_t>(k)] += q * bessel0(w / kSoundSpeed * rings_[g].r);
                }
            }
        }

        // pressure and rho c x particle velocity (along the axis of the speaker) per volt at x m from
        // the axis and z m in front of the baffle. The shortest way through the air is taken off
        void field(double x, double z, std::vector<cd>& p, std::vector<cd>& u) const
        {
            p.assign(static_cast<size_t>(bins_), cd());
            u.assign(static_cast<size_t>(bins_), cd());
            const double dk = 2.0 * kPi * df_ / kSoundSpeed;
            double nearest = 1e9;
            for (const Ring& r : rings_) nearest = std::min(nearest, std::hypot(x - r.r, z - r.z));
            for (size_t g = 0; g < rings_.size(); ++g) addRing(g, x, z, nearest, dk, p, u);

            // everything else comes from the side: other speakers, edges of the cabinet
            for (int o = 0; o < d_.others; ++o)
                addSide(std::sqrt((d_.otherX[o] * d_.otherX[o]) + (d_.otherY[o] + x) * (d_.otherY[o] + x)), 0.0, z, 1.0, 0.0, nearest, dk, p, u);
            constexpr int kEdge = 12;
            for (int i = 0; i < kEdge; ++i) {
                const double a = 2.0 * kPi * (i + 0.5) / kEdge, c = std::cos(a), s = std::sin(a);
                const double e = std::min((0.5 * d_.width - std::copysign(1.0, c) * d_.offX) / std::fabs(c), (0.5 * d_.height - std::copysign(1.0, s) * d_.offY) / std::fabs(s));
                const double across = std::hypot(e * c, e * s - x);
                addSide(across, e, z, -0.5 / kEdge, 0.0, nearest, dk, p, u);
                if (d_.open > 0.0) addSide(across, e + d_.around, z, -0.5 * d_.open / kEdge, 1200.0, nearest, dk, p, u);
            }

            // By comparison: close to the cone, recordings of five real cabinets (1x12, 4x10, three 4x12) have 2 dB more
            // between 300 and 800 Hz than the calculation, with every microphone. A sixth one (2x12) and data sheets,
            // measured from afar, do not
            if (d_.mids == 0.0) return;
            const double a = std::pow(10.0, d_.mids / 40.0);
            for (int k = 1; k < bins_; ++k) {
                const double x1 = k * df_ / 530.0;
                const cd lift = cd(1.0 - x1 * x1, a * x1) / cd(1.0 - x1 * x1, x1 / a);
                p[static_cast<size_t>(k)] *= lift;
                u[static_cast<size_t>(k)] *= lift;
            }
        }

        // the same far away, times the distance: seen from the direction `angle` (0: on the axis, pi:
        // from behind), mean of all directions around the axis, of all speakers together. `box`: depth
        // of the cabinet. Phases count from the middle of the baffle
        void farField(double angle, double box, std::vector<cd>& p) const
        {
            p.assign(static_cast<size_t>(bins_), cd());
            const double c = std::cos(angle), s = std::sin(angle), dk = 2.0 * kPi * df_ / kSoundSpeed;
            constexpr int kEdge = 3;
            double edge[kEdge];
            for (int i = 0; i < kEdge; ++i) {
                const double a = 0.5 * kPi * (i + 0.5) / kEdge;
                edge[i] = std::min(0.5 * d_.width / std::cos(a), 0.5 * d_.height / std::sin(a));
            }
            for (int k = 1; k < bins_; ++k) {
                const double w = k * dk;
                cd front, back;
                for (size_t g = 0; g < rings_.size(); ++g) {
                    const cd q = flow_[g * static_cast<size_t>(bins_) + static_cast<size_t>(k)] * bessel0(w * rings_[g].r * s);
                    front += q * std::polar(1.0, w * rings_[g].z * c);
                    back += q;
                }
                // several speakers: each pair adds up or cancels, depending on the direction. Mean energy
                double array = 1.0 + d_.others;
                for (int o = 0; o < d_.others; ++o) {
                    array += 2.0 * bessel0(w * std::hypot(d_.otherX[o], d_.otherY[o]) * s);
                    for (int q = 0; q < o; ++q) array += 2.0 * bessel0(w * std::hypot(d_.otherX[o] - d_.otherX[q], d_.otherY[o] - d_.otherY[q]) * s);
                }
                cd around;   // over the edges of the cabinet
                for (const double e : edge) around += std::polar(bessel0(w * e * s) / kEdge, -w * e);
                around *= side_[static_cast<size_t>(k)];
                // in front one hears the cone, behind the cabinet only what comes over its edges. The
                // border between the two is soft, more so for long waves
                const double u = 2.0 * c * std::sqrt(w * 0.5 * (d_.width + d_.height));
                const double lit = 0.5 + 0.5 * u / std::sqrt(1.0 + u * u);
                cd sum = lit * front + (0.5 - lit) * around;
                if (d_.open > 0.0)
                    sum -= d_.open / cd(1.0, k * df_ / 1200.0)
                         * ((1.0 - lit) * back * std::polar(1.0, -w * (d_.around - box + box * c)) + (lit - 0.5) * around * std::polar(1.0, -w * d_.around));
                p[static_cast<size_t>(k)] = sum * std::sqrt(std::max(array, 0.0));
            }
        }

    private:
        struct Ring { double r, z; int element; };

        void addRing(size_t g, double x, double z, double nearest, double dk, std::vector<cd>& p, std::vector<cd>& u) const
        {
            const double r = rings_[g].r, h = z - rings_[g].z;
            const double lo = std::hypot(x - r, h), hi = std::hypot(x + r, h);
            // half the circle, the other half is the same; enough points for the change of the phase along it
            constexpr int kMax = 64;
            const int n = std::min(kMax - 4, 6 + static_cast<int>(std::ceil(100.0 * (hi - lo))));
            float re[kMax], im[kMax], sr[kMax], si[kMax], a[kMax], b[kMax], c[kMax];
            const int m = (n + 1 + 3) & ~3;
            for (int i = 0; i < m; ++i) {
                const double w = i > n ? 0.0 : ((i == 0 || i == n) ? 0.5 / n : 1.0 / n);
                const double R = std::sqrt(x * x + r * r - 2.0 * x * r * std::cos(kPi * std::min(i, n) / n) + h * h);
                const double step = -dk * (R - nearest);
                re[i] = 1.0f; im[i] = 0.0f;
                sr[i] = static_cast<float>(std::cos(step)); si[i] = static_cast<float>(std::sin(step));
                a[i] = static_cast<float>(w / R);
                b[i] = static_cast<float>(w / R * h / R);
                c[i] = static_cast<float>(w / R * h / R / R);
            }
            const cd* q = flow_.data() + g * static_cast<size_t>(bins_);
            for (int k = 1; k < bins_; ++k) {
                float s[6][4] = {};
                for (int i = 0; i < m; i += 4)
                    for (int l = 0; l < 4; ++l) {
                        const int j = i + l;
                        const float t = re[j] * sr[j] - im[j] * si[j];
                        im[j] = re[j] * si[j] + im[j] * sr[j];
                        re[j] = t;
                        s[0][l] += a[j] * re[j]; s[1][l] += a[j] * im[j];
                        s[2][l] += b[j] * re[j]; s[3][l] += b[j] * im[j];
                        s[4][l] += c[j] * re[j]; s[5][l] += c[j] * im[j];
                    }
                double t[6];
                for (int i = 0; i < 6; ++i) t[i] = static_cast<double>(s[i][0]) + s[i][1] + s[i][2] + s[i][3];
                const double ik = 1.0 / (k * dk);   // 1 / (j k) = -j / k
                const double qr = q[k].real(), qi = q[k].imag(), vr = t[2] + ik * t[5], vi = t[3] - ik * t[4];
                p[static_cast<size_t>(k)] += cd(qr * t[0] - qi * t[1], qr * t[1] + qi * t[0]);
                u[static_cast<size_t>(k)] += cd(qr * vr - qi * vi, qr * vi + qi * vr);
            }
        }
        // sound that left the speaker sideways: `way` m along the cabinet, then `across`, z to the microphone
        void addSide(double across, double way, double z, double gain, double lowpass, double nearest, double dk, std::vector<cd>& p, std::vector<cd>& u) const
        {
            const double R = std::hypot(across, z), path = way + R;
            const cd step = std::polar(1.0, -dk * (path - nearest));
            cd ph = 1.0;
            for (int k = 1; k < bins_; ++k) {
                ph *= step;
                cd q = side_[static_cast<size_t>(k)] * ph * (gain / path);
                if (lowpass > 0.0) q /= cd(1.0, k * df_ / lowpass);
                p[static_cast<size_t>(k)] += q;
                u[static_cast<size_t>(k)] += q * (z / R) * cd(1.0, -1.0 / (k * dk * R));
            }
        }
        static double bessel0(double x) noexcept   // Abramowitz & Stegun 9.4.1, 9.4.3
        {
            if (x < 3.0) {
                const double t = x * x / 9.0;
                return 1.0 + t * (-2.2499997 + t * (1.2656208 + t * (-0.3163866 + t * (0.0444479 + t * (-0.0039444 + t * 0.0002100)))));
            }
            const double t = 3.0 / x;
            const double f = 0.79788456 + t * (-0.00000077 + t * (-0.00552740 + t * (-0.00009512 + t * (0.00137237 + t * (-0.00041095 + t * 0.00013558)))));
            const double th = x - 0.78539816 + t * (-0.04166397 + t * (-0.00003954 + t * (0.00262573 + t * (-0.00054125 + t * (-0.00029333 + t * 0.00013558)))));
            return f * std::cos(th) / std::sqrt(x);
        }

        const CabinetDesign& d_;
        double df_;
        int bins_;
        std::vector<Ring> rings_;
        std::vector<cd> flow_;   // [ring][bin]: volume flow x j w rho / 2 pi, per volt
        std::vector<cd> side_;   // [bin]: all of them, as heard from the side
    };

    // The bass that BODY takes away at its left end, from all microphones alike. With the dynamic one,
    // the right end has the bass of the cabinets of 7.0, which were tuned by ear, and the left end what
    // the calculation gives with a capsule that is lean in the bass
    static constexpr double kBodyHz = 150.0, kBodyQ = 1.0, kBodyDb = 5.5;

    // what a microphone makes of pressure and velocity
    class Microphone {
    public:
        Microphone(int type, double fs, double df, int bins) : tone_(static_cast<size_t>(bins))
        {
            Biquad b[6];
            for (Biquad& q : b) q.setIdentity();
            switch (type) {
            case kMicRibbon:   // figure of eight, soft top. So close to a speaker, one switches in a low cut
                pressure_ = 0.0;
                b[0].setHighpass(fs, 35.0, 0.7);
                b[1].setLowShelf(fs, 140.0, 0.7, -4.0);
                b[2].setHighShelf(fs, 5000.0, 0.7, -3.0);
                b[3].setLowpass(fs, std::min(12000.0, 0.45 * fs), 0.6);
                break;
            case kMicCondenser:   // cardioid, open top
                pressure_ = 0.5;
                b[0].setHighpass(fs, 25.0, 0.7);
                b[1].setHighShelf(fs, 8000.0, 0.7, 2.5);
                break;
            default:   // dynamic: cardioid, less bass from afar, presence
                pressure_ = 0.5;
                b[0].setHighpass(fs, 50.0, 0.6);
                b[1].setLowShelf(fs, 130.0, 0.7, -4.0);
                b[2].setPeak(fs, 5800.0, 1.0, 5.0);
                b[3].setLowpass(fs, std::min(13000.0, 0.45 * fs), 0.7);
                b[5].setLowShelf(fs, kBodyHz, kBodyQ, kBodyDb);   // as full as in 7.0, BODY takes it away
                break;
            }
            // The one correction by ear and by comparison: close to the cone, the calculation
            // has a deeper hollow around 1.7 kHz than recordings of real cabinets
            b[4].setPeak(fs, 1700.0, 0.8, 2.5);
            for (int k = 1; k < bins; ++k) {
                const cd z1 = std::polar(1.0, -2.0 * kPi * k * df / fs), z2 = z1 * z1;
                cd h = 1.0;
                for (const Biquad& q : b) h *= (q.b0 + q.b1 * z1 + q.b2 * z2) / (1.0 + q.a1 * z1 + q.a2 * z2);
                tone_[static_cast<size_t>(k)] = h;
            }
        }
        cd operator()(int k, cd p, cd u) const noexcept { return (pressure_ * p + (1.0 - pressure_) * u) * tone_[static_cast<size_t>(k)]; }

    private:
        double pressure_ = 0.5;
        std::vector<cd> tone_;
    };

    // How loud a frequency is in the sound of an amp: about the same in every third of an octave from
    // 150 Hz to 4 kHz (mean of the presets, played on a real guitar), with the ear's K weighting
    static double weight(double f) noexcept
    {
        const double lo = 120.0 / f, hi = f / 5500.0, k = 1700.0 / f;
        return (1.0 + 1.5 / (1.0 + k * k * k * k)) / (f * (1.0 + lo * lo * lo * lo) * (1.0 + hi * hi * hi * hi));
    }
    // dB for a microphone at this position (0 .. 1). The distance does not change it: whoever
    // moves a microphone away turns up its preamp
    static double loudness(int which, int type, double position) noexcept
    {
        static const double centre[] = { 1.3, 1.9, 0.5 }, edge[] = { -2.7, -0.2, -3.3 };
        return design(which).level + centre[type] + (edge[type] - centre[type]) * position;
    }

private:
    explicit CabinetResponses(double fs) : fs_(fs)
    {
        // 43 ms for the calculation, the first 23 ms are used
        while (n_ < 0.040 * fs) n_ <<= 1;
        df_ = fs / n_;
        const double top = std::min(17000.0, 0.48 * fs), fade = 0.75 * top;
        bins_ = static_cast<int>(top / df_);
        parts_ = static_cast<int>(std::ceil(0.0225 * fs / B)) - 1;
        for (int t = 0; t < kNumMicTypes; ++t) mics_.emplace_back(t, fs, df_, bins_);
        weight_.assign(static_cast<size_t>(bins_), 0.0);
        shift_.assign(static_cast<size_t>(bins_), cd());
        double sum = 0.0;
        for (int k = 1; k < bins_; ++k) sum += weight(k * df_);
        for (int k = 1; k < bins_; ++k) {
            const double f = k * df_, w = f < fade ? 1.0 : 0.5 + 0.5 * std::cos(kPi * (f - fade) / (top - fade));
            weight_[static_cast<size_t>(k)] = weight(f) / sum;
            // 6 samples at 48 kHz for what the end at `top` lets ring before the first sound
            shift_[static_cast<size_t>(k)] = std::polar(w, -2.0 * kPi * f * kLead);
        }
        fft_ = InverseFft(n_);
        FixedFft<N>::get();
        // each cabinet on its own thread: about 0.4 s together
        std::vector<std::thread> threads;
        threads.reserve(kSets);
        int started = 1;
        try {
            for (; started < kSets; ++started) threads.emplace_back([this, c = started] { calculate(c); });
        } catch (const std::exception&) {}   // no more threads: then one after the other
        for (int c = started; c < kSets; ++c) calculate(c);
        calculate(0);
        for (std::thread& t : threads) t.join();
    }

    void calculate(int c)
    {
        data_[c].assign(static_cast<size_t>(stride()) * kNumMicTypes * kPositions * kRows, 0.0f);
        const Source source(c, df_, bins_);
        const int len = length(), tail = len / 4;
        std::vector<cd> p, u, h(static_cast<size_t>(n_));
        std::vector<float> ir[2] = { std::vector<float>(static_cast<size_t>(len)), std::vector<float>(static_cast<size_t>(len)) };
        float* where[2] = {};
        double gain[2] = {};
        int waiting = 0;
        // two real responses fit into one complex transform
        auto finish = [&] {
            if (waiting == 0) return;
            fft_.run(h);
            for (int s = 0; s < len; ++s) {
                const double w = (s < len - tail ? 1.0 : 0.5 + 0.5 * std::cos(kPi * (s - len + tail) / tail)) / n_;
                ir[0][static_cast<size_t>(s)] = static_cast<float>(w * gain[0] * h[static_cast<size_t>(s)].real());
                ir[1][static_cast<size_t>(s)] = static_cast<float>(w * gain[1] * h[static_cast<size_t>(s)].imag());
            }
            for (int i = 0; i < waiting; ++i) store(where[i], ir[i]);
            std::fill(h.begin(), h.end(), cd());
            waiting = 0;
        };
        for (int i = 0; i < kPositions; ++i)
            for (int j = 0; j < kRows; ++j) {
                const double position = i / (kPositions - 1.0);
                source.field(positionMeters(c, position), distanceMeters(j / (kDistances - 1.0)), p, u);
                for (int t = 0; t < kNumMicTypes; ++t) {
                    const cd turn = waiting == 0 ? cd(1.0, 0.0) : cd(0.0, 1.0);
                    double power = 0.0;
                    for (int k = 1; k < bins_; ++k) {
                        const size_t q = static_cast<size_t>(k);
                        const cd x = mics_[static_cast<size_t>(t)](k, p[q], u[q]);
                        power += weight_[q] * std::norm(x);
                        const cd y = x * shift_[q];
                        h[q] += turn * y;
                        h[static_cast<size_t>(n_ - k)] += turn * std::conj(y);
                    }
                    where[waiting] = const_cast<float*>(data(c, t, i, j));
                    gain[waiting] = std::pow(10.0, 0.05 * loudness(c, t, position)) / std::sqrt(power);
                    if (++waiting == 2) finish();
                }
            }
        finish();
    }
    static constexpr double kLead = 125e-6;

    void store(float* d, const std::vector<float>& ir) const
    {
        for (int i = 0; i < B; ++i) d[B - 1 - i] = ir[static_cast<size_t>(i)];
        for (int p = 0; p < parts_; ++p) {
            std::complex<float> x[N];
            for (int i = 0; i < B; ++i) x[i] = ir[static_cast<size_t>((p + 1) * B + i)] / static_cast<float>(N);   // 1/N of the inverse FFT
            FixedFft<N>::get().run(x, false);
            float* o = d + B + 2 * p * kStride;
            for (int k = 0; k < K; ++k) { o[k] = x[k].real(); o[kStride + k] = x[k].imag(); }
        }
    }

    double fs_, df_ = 0.0;
    int n_ = 2048, bins_ = 0, parts_ = 0;
    std::vector<Microphone> mics_;
    std::vector<double> weight_;
    std::vector<cd> shift_;
    InverseFft fft_;
    std::vector<float> data_[kSets];
};

} // namespace bf
