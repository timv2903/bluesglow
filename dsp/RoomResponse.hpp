// Bluesglow – the room around the amp, as impulse responses to a pair of microphones
//
// A cabinet stands in a rectangular room, a few metres in front of it two microphones. What they
// hear is calculated in two parts:
//
//   * the first 60 ms from the geometry: the direct sound and every reflection as the sound of a
//     mirror image of the cabinet (image source method). Each one leaves the cabinet in its own
//     direction: bright on the axis, duller at the side, and behind an open cabinet the back of the
//     cone, out of phase. Floor, ceiling and walls swallow what their material swallows, and the
//     microphones are cardioids that point in a direction
//   * after that so many reflections arrive that only their statistics can be heard: noise that
//     gets the sound the cabinet sends out in all directions together, fades in every octave as
//     fast as the materials say (Eyring's formula and the damping of the air), and is as similar in
//     both microphones as a diffuse field is at that distance
//
// Both parts have the same level where one takes over from the other, because the number of
// reflections and their energy are known (4 pi c / V).
//
// The responses are as loud as a microphone close to the speaker. How much of it one hears is up
// to RoomMics.hpp, which plays them. See docs/room.md.
#pragma once

#include "CabinetResponse.hpp"

namespace bf {

enum RoomSize : int { kRoomSmall = 0, kRoomMedium, kRoomLarge, kNumRoomSizes };

struct RoomDesign {
    static constexpr int kOctaves = 7;       // 125 Hz .. 8 kHz
    double size[3];                          // m: along the axis of the speaker, across it, height
    double amp[3];                           // middle of the baffle
    double mic[3];                           // middle between the microphones
    double spread;                           // between them, m
    double turn;                             // how far they are turned outwards from the direction of the amp, rad
    double absorb[3][kOctaves];              // floor, ceiling, walls: absorbed part of the energy
};

// ---------------------------------------------------------------------------
class RoomResponses {
public:
    using cd = std::complex<double>;
    // the responses start at the lag 2 * kNear and are cut into blocks of kNear up to the lag
    // 2 * kFar, from there on into blocks of kFar
    static constexpr int kNear = 64, kFar = 512, kNearParts = 2 * kFar / kNear - 2;
    static constexpr int kNearStride = kNear + 4, kFarStride = kFar + 4;   // bins, padded
    static constexpr int kUser = CabinetResponses::kSets, kCabs = kUser + 1;   // the last one: for a user IR

    static const RoomDesign& design(int size) noexcept
    {
        // materials: published octave band tables (wood on joists, carpet, plasterboard, brick, plaster,
        // mineral wool), mixed as in rooms where music is recorded
        static const RoomDesign d[kNumRoomSizes] = {
            { { 4.3, 3.5, 2.5 }, { 0.93, 1.56, 0.42 }, { 2.62, 1.66, 1.35 }, 0.9, 1.9,     // carpet, much absorption
              { { .08, .12, .22, .32, .40, .45, .48 }, { .20, .24, .27, .28, .28, .28, .28 }, { .21, .20, .19, .18, .17, .18, .20 } } },
            { { 7.4, 5.7, 3.1 }, { 1.37, 2.58, 0.42 }, { 3.70, 2.76, 1.50 }, 1.3, 1.9,     // wooden floor with a rug
              { { .15, .13, .14, .16, .19, .22, .24 }, { .24, .28, .32, .32, .32, .32, .32 }, { .20, .20, .19, .18, .18, .19, .21 } } },
            { { 13.2, 9.3, 5.2 }, { 2.35, 4.21, 0.42 }, { 6.05, 4.52, 1.80 }, 2.0, 1.9,    // wood, brick, some absorption
              { { .15, .11, .10, .08, .08, .08, .09 }, { .24, .26, .28, .28, .28, .28, .28 }, { .15, .14, .14, .14, .15, .16, .18 } } },
        };
        return d[size];
    }

    struct Response {
        int farParts = 0;
        std::vector<float> spectra;   // left near, right near, left far, right far: [part][re, im]
        const float* nearPart(int side) const noexcept { return spectra.data() + side * kNearParts * 2 * kNearStride; }
        const float* farPart(int side) const noexcept { return spectra.data() + 2 * kNearParts * 2 * kNearStride + side * farParts * 2 * kFarStride; }
    };

    // responses at this rate; not on the audio thread
    static const RoomResponses& get(double fs)
    {
        static std::mutex mutex;
        static std::vector<std::unique_ptr<const RoomResponses>> sets;
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& s : sets)
            if (s->fs_ == fs) return *s;
        sets.push_back(std::unique_ptr<const RoomResponses>(new RoomResponses(fs)));
        return *sets.back();
    }

    const Response& response(int cab, int size) const noexcept { return response_[cab][size]; }
    int farParts() const noexcept   // of the longest response
    {
        int n = 0;
        for (const auto& c : response_) for (const Response& r : c) n = std::max(n, r.farParts);
        return n;
    }

    // time in s for 60 dB in the diffuse field
    static double reverbTime(const RoomDesign& d, double f) noexcept
    {
        const double x = d.size[0], y = d.size[1], z = d.size[2];
        const double part[3] = { x * y, x * y, 2.0 * z * (x + y) }, all = part[0] + part[1] + part[2];
        double a = 0.0;
        for (int m = 0; m < 3; ++m) a += part[m] / all * absorption(d, m, f);
        return 0.161 * x * y * z / (-all * std::log(1.0 - a) + 4.0 * airLoss(f) * x * y * z);
    }

    // impulse responses as samples, left and right, before they are cut into blocks (measurements, tests)
    static void samples(int cab, int size, double fs, std::vector<float> out[2])
    {
        const Common common(fs);
        const Cab c(cab, common);
        calculate(c, size, common, out);
    }

private:
    static constexpr double kEarly = 0.045, kLate = 0.060;   // s: from the images to the noise
    static constexpr double kLead = 125e-6;                  // as in CabinetResponses
    static constexpr double kFirst = 0.0045;                 // the direct sound is never earlier
    static constexpr double kBox = 0.25;                     // depth of the cabinets, m
    static constexpr double kPressure = 0.5;                 // cardioid
    static constexpr int kAngles = 37;                       // 0 .. pi

    static double absorption(const RoomDesign& d, int material, double f) noexcept
    {
        const double o = std::min(RoomDesign::kOctaves - 1.0, std::max(0.0, std::log2(f / 125.0)));
        const int i = std::min(static_cast<int>(o), RoomDesign::kOctaves - 2);
        return d.absorb[material][i] + (o - i) * (d.absorb[material][i + 1] - d.absorb[material][i]);
    }
    // energy lost per m of air at 20 degrees and 50 % humidity (ISO 9613-1), neper
    static double airLoss(double f) noexcept { const double k = 0.001 * f; return 0.23 * 1e-3 * (1.1 * k + 1.55 * k * k); }

    // a small generator of its own: the same rooms on every platform
    class Random {
    public:
        explicit Random(uint32_t seed) : s_(seed) {}
        double next() noexcept   // 0 .. 1
        {
            s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5;
            return s_ / 4294967296.0;
        }
    private:
        uint32_t s_;
    };

    // for all rooms at this rate
    struct Common {
        explicit Common(double rate) : fs(rate), fft(4096)
        {
            while (fft.size() < 0.085 * fs) fft = InverseFft(2 * fft.size());
            df = fs / fft.size();
            const double top = std::min(17000.0, 0.48 * fs), fade = 0.75 * top;
            bins = static_cast<int>(top / df);
            weight.assign(static_cast<size_t>(bins), 0.0);
            tone.assign(static_cast<size_t>(bins), cd());
            Biquad low, high;   // the microphones: a low cut, a soft top
            low.setHighpass(fs, 45.0, 0.7);
            high.setHighShelf(fs, 9000.0, 0.7, -3.0);
            // the player starts at the lag 2 * kNear: only below 28 kHz this delays the room
            const double lead = std::max(kLead, 2.0 * kNear / fs - kFirst);
            double sum = 0.0;
            for (int k = 1; k < bins; ++k) sum += CabinetResponses::weight(k * df);
            for (int k = 1; k < bins; ++k) {
                const double f = k * df, w = f < fade ? 1.0 : 0.5 + 0.5 * std::cos(kPi * (f - fade) / (top - fade));
                weight[static_cast<size_t>(k)] = CabinetResponses::weight(f) / sum;
                const cd z1 = std::polar(1.0, -2.0 * kPi * f / fs), z2 = z1 * z1;
                cd h = std::polar(w, -2.0 * kPi * f * lead);
                for (const Biquad* q : { &low, &high }) h *= (q->b0 + q->b1 * z1 + q->b2 * z2) / (1.0 + q->a1 * z1 + q->a2 * z2);
                tone[static_cast<size_t>(k)] = h;
            }
        }
        double fs, df = 0.0;
        InverseFft fft;
        int bins = 0;
        std::vector<double> weight;
        std::vector<cd> tone;
    };

    // one cabinet: what it sends out in every direction
    struct Cab {
        Cab(int cab, const Common& c) : direction(kAngles), all(static_cast<size_t>(c.bins), 0.0), weight(c.weight)
        {
            const bool user = cab == kUser;
            const CabinetResponses::Source source(user ? 0 : cab, c.df, c.bins);
            std::vector<cd> p;
            std::vector<double> axis;
            for (int a = 0; a < kAngles; ++a) {
                const double angle = kPi * a / (kAngles - 1);
                source.farField(angle, kBox, p);
                if (user) {
                    // speaker and microphone are part of the IR: only how much duller than on the axis
                    std::vector<double> m = smooth(p);
                    if (a == 0) {
                        axis = m;
                        double sum = 0.0;   // that IR has a sound, too
                        for (size_t k = 1; k < weight.size(); ++k) sum += weight[k] *= m[k] * m[k];
                        for (double& w : weight) w /= sum;
                    }
                    for (size_t k = 1; k < p.size(); ++k) p[k] = m[k] / axis[k];
                }
                std::vector<std::complex<float>>& d = direction[static_cast<size_t>(a)];
                d.resize(p.size());
                // part of the sphere between the angles half way to the neighbours
                const double from = std::max(0.0, angle - 0.5 * kPi / (kAngles - 1)), to = std::min(kPi, angle + 0.5 * kPi / (kAngles - 1));
                const double part = 0.5 * (std::cos(from) - std::cos(to));
                for (size_t k = 1; k < p.size(); ++k) {
                    all[k] += part * std::norm(p[k]);
                    p[k] *= c.tone[k];
                    d[k] = std::complex<float>(p[k]);
                }
            }
            for (size_t k = 1; k < all.size(); ++k) all[k] *= std::norm(c.tone[k]);
        }
        // magnitude, mean over a third of an octave
        static std::vector<double> smooth(const std::vector<cd>& p)
        {
            const size_t n = p.size();
            std::vector<double> sum(n + 1, 0.0), m(n, 0.0);
            for (size_t k = 0; k < n; ++k) sum[k + 1] = sum[k] + std::norm(p[k]);
            for (size_t k = 1; k < n; ++k) {
                const size_t lo = std::max<size_t>(1, static_cast<size_t>(0.89 * k)), hi = std::min(n - 1, static_cast<size_t>(1.12 * k + 1.0));
                m[k] = std::sqrt((sum[hi + 1] - sum[lo]) / static_cast<double>(hi - lo + 1)) + 1e-12;
            }
            return m;
        }

        std::vector<std::vector<std::complex<float>>> direction;   // [angle][bin]: pressure x distance
        std::vector<double> all;                                    // energy, mean of all directions
        std::vector<double> weight;                                 // how loud each bin is
    };

    static void calculate(const Cab& cab, int size, const Common& c, std::vector<float> out[2])
    {
        const RoomDesign& d = design(size);
        const size_t bins = static_cast<size_t>(c.bins);
        std::vector<cd> h(static_cast<size_t>(c.fft.size()));
        double loud = 0.0;
        {
            std::vector<float> re(bins), im(bins);
            for (int side = 0; side < 2; ++side) {
                images(cab, d, side, c, re, im);
                const cd turn = side == 0 ? cd(1.0, 0.0) : cd(0.0, 1.0);
                for (size_t k = 1; k < bins; ++k) {
                    const cd x(re[k], im[k]);
                    loud += 0.5 * cab.weight[k] * std::norm(x);
                    h[k] += turn * x;
                    h[h.size() - k] += turn * std::conj(x);
                }
            }
        }
        c.fft.run(h);

        // the diffuse part, in overlapping pieces
        const double middle = reverbTime(d, 700.0), volume = d.size[0] * d.size[1] * d.size[2];
        const int frame = c.fft.size() / 4, hop = frame / 2, start = static_cast<int>(kEarly * c.fs);
        const int length = static_cast<int>((kEarly + 0.85 * middle) * c.fs);
        const InverseFft fft(frame);
        for (int side = 0; side < 2; ++side) out[side].assign(static_cast<size_t>(std::max(length, c.fft.size())), 0.0f);
        const double scale = 1.0 / c.fft.size();
        for (int i = 0; i < c.fft.size(); ++i) {
            out[0][static_cast<size_t>(i)] = static_cast<float>(scale * h[static_cast<size_t>(i)].real());
            out[1][static_cast<size_t>(i)] = static_cast<float>(scale * h[static_cast<size_t>(i)].imag());
        }
        const int step = c.fft.size() / frame;   // bins of the early part per bin here
        const int used = (c.bins - 1) / step;
        std::vector<double> level(static_cast<size_t>(used + 1), 0.0), fade(level), same(level);
        for (int k = 1; k <= used; ++k) {
            const double f = k * step * c.df, rate = 13.8155 / reverbTime(d, f), x = 2.0 * kPi * f * d.spread / kSoundSpeed;
            const double e = 4.0 * kPi * kSoundSpeed / volume * cab.all[static_cast<size_t>(k * step)]
                           * (kPressure * kPressure + (1.0 - kPressure) * (1.0 - kPressure) / 3.0);
            level[static_cast<size_t>(k)] = std::sqrt(frame * e / c.fs) / frame;
            fade[static_cast<size_t>(k)] = 0.5 * rate / c.fs;
            same[static_cast<size_t>(k)] = std::sin(x) / x;
            for (int i = 0; i < step; ++i)
                loud += cab.weight[static_cast<size_t>(std::min(c.bins - 1, k * step + i))] * e * std::exp(-rate * 0.5 * (kEarly + kLate)) / rate;
        }
        Random random(0x5EED0001u + static_cast<uint32_t>(size));
        std::vector<cd> x(static_cast<size_t>(frame));
        for (int at = start - hop; at < length; at += hop) {
            std::fill(x.begin(), x.end(), cd());
            for (int k = 1; k <= used; ++k) {
                const size_t q = static_cast<size_t>(k);
                const double a = level[q] * std::exp(-fade[q] * (at + hop));
                const cd l = std::polar(a, 2.0 * kPi * random.next()), n = std::polar(a, 2.0 * kPi * random.next());
                const cd r = same[q] * l + std::sqrt(1.0 - same[q] * same[q]) * n;
                x[q] += l + cd(0.0, 1.0) * r;
                x[x.size() - q] += std::conj(l) + cd(0.0, 1.0) * std::conj(r);
            }
            fft.run(x);
            for (int i = 0; i < frame; ++i) {
                const int t = at + i;
                if (t < start || t >= length) continue;
                double w = std::sin(kPi * (i + 0.5) / frame) * fadeIn(t / c.fs);
                if (t > length - 2 * frame) w *= 0.5 - 0.5 * std::cos(kPi * (length - t) / (2.0 * frame));
                out[0][static_cast<size_t>(t)] += static_cast<float>(w * x[static_cast<size_t>(i)].real());
                out[1][static_cast<size_t>(t)] += static_cast<float>(w * x[static_cast<size_t>(i)].imag());
            }
        }
        const float gain = static_cast<float>(1.0 / std::sqrt(loud));
        for (int side = 0; side < 2; ++side) for (float& v : out[side]) v *= gain;
    }
    static double fadeIn(double t) noexcept   // of the noise. The images: sqrt(1 - fadeIn^2)
    {
        return t <= kEarly ? 0.0 : (t >= kLate ? 1.0 : std::sin(0.5 * kPi * (t - kEarly) / (kLate - kEarly)));
    }

    // sum of all images one microphone hears within the first 60 ms
    static void images(const Cab& cab, const RoomDesign& d, int side, const Common& c, std::vector<float>& re, std::vector<float>& im)
    {
        std::fill(re.begin(), re.end(), 0.0f);
        std::fill(im.begin(), im.end(), 0.0f);
        const size_t bins = re.size();
        const double reach = kLate * kSoundSpeed, sign = side == 0 ? 1.0 : -1.0;
        const double mic[3] = { d.mic[0], d.mic[1] + sign * 0.5 * d.spread, d.mic[2] };
        // the axis of the microphone, turned away from the amp
        const double toAmp = std::atan2(d.amp[1] - mic[1], d.amp[0] - mic[0]), axis = toAmp - sign * d.turn;
        const double ax = std::cos(axis), ay = std::sin(axis);

        // what is left after n reflections from floor, ceiling and walls, and of 1 m of air
        int most[3];
        std::vector<float> left[3], air(bins, 0.0f);
        for (int m = 0; m < 3; ++m) {
            most[m] = m < 2 ? static_cast<int>(reach / (2.0 * d.size[2])) + 2 : static_cast<int>(reach / d.size[1]) + static_cast<int>(reach / d.size[0]) + 4;
            left[m].assign(bins * static_cast<size_t>(most[m] + 1), 1.0f);
        }
        for (size_t k = 1; k < bins; ++k) {
            const double f = static_cast<double>(k) * c.df;
            for (int m = 0; m < 3; ++m) {
                const float r = static_cast<float>(std::sqrt(1.0 - absorption(d, m, f)));
                for (int n = 1; n <= most[m]; ++n) left[m][static_cast<size_t>(n) * bins + k] = left[m][static_cast<size_t>(n - 1) * bins + k] * r;
            }
            air[k] = static_cast<float>(airLoss(f));
        }

        Random random(0xACE1u);   // the same for both microphones
        const int nx = static_cast<int>(reach / (2.0 * d.size[0])) + 1, ny = static_cast<int>(reach / (2.0 * d.size[1])) + 1;
        const int nz = static_cast<int>(reach / (2.0 * d.size[2])) + 1;
        for (int ix = -nx; ix <= nx; ++ix)
        for (int iy = -ny; iy <= ny; ++iy)
        for (int iz = -nz; iz <= nz; ++iz)
        for (int q = 0; q < 8; ++q) {
            const int qx = q & 1, qy = (q >> 1) & 1, qz = q >> 2;
            double at[3] = { (1 - 2 * qx) * d.amp[0] + 2.0 * ix * d.size[0], (1 - 2 * qy) * d.amp[1] + 2.0 * iy * d.size[1],
                             (1 - 2 * qz) * d.amp[2] + 2.0 * iz * d.size[2] };
            const int walls = std::abs(ix - qx) + std::abs(ix) + std::abs(iy - qy) + std::abs(iy), floor = std::abs(iz - qz), ceiling = std::abs(iz);
            const double jitter[3] = { random.next(), random.next(), random.next() };
            // no real room is perfectly rectangular: without this, the distant images line up and whistle
            if (walls + floor + ceiling > 1) for (int i = 0; i < 3; ++i) at[i] += 0.16 * (jitter[i] - 0.5);
            const double x = at[0] - mic[0], y = at[1] - mic[1], z = at[2] - mic[2], r = std::sqrt(x * x + y * y + z * z);
            if (r >= reach) continue;
            const double hears = kPressure + (1.0 - kPressure) * (x * ax + y * ay) / r;
            const double fade = fadeIn(r / kSoundSpeed), gain = hears * std::sqrt(1.0 - fade * fade) / r;
            const double angle = std::acos(std::min(1.0, std::max(-1.0, -(1 - 2 * qx) * x / r))) * (kAngles - 1) / kPi;
            const int a = std::min(static_cast<int>(angle), kAngles - 2);
            const float b = static_cast<float>(angle - a);
            add(cab.direction[static_cast<size_t>(a)].data(), cab.direction[static_cast<size_t>(a + 1)].data(), b,
                &left[0][static_cast<size_t>(floor) * bins], &left[1][static_cast<size_t>(ceiling) * bins], &left[2][static_cast<size_t>(walls) * bins],
                air.data(), gain, r, c.df, re.data(), im.data(), static_cast<int>(bins));
        }
    }
    // one image. Four bins at a time, each with its own turning phase
    static void add(const std::complex<float>* da, const std::complex<float>* db, float b, const float* w1, const float* w2, const float* w3,
                    const float* air, double gain, double r, double df, float* re, float* im, int bins)
    {
        const double step = -2.0 * kPi * df * r / kSoundSpeed;
        const cd turn = std::polar(1.0, 4.0 * step);
        double pr[4], pi[4];
        for (int l = 0; l < 4; ++l) { pr[l] = gain * std::cos(l * step); pi[l] = gain * std::sin(l * step); }
        const float *fa = reinterpret_cast<const float*>(da), *fb = reinterpret_cast<const float*>(db);
        const float loss = static_cast<float>(-0.5 * r);
        const double tr = turn.real(), ti = turn.imag();
        for (int k = 0; k + 4 <= bins; k += 4) {
            for (int l = 0; l < 4; ++l) {
                const int i = k + l;
                const float sr = fa[2 * i] + b * (fb[2 * i] - fa[2 * i]), si = fa[2 * i + 1] + b * (fb[2 * i + 1] - fa[2 * i + 1]);
                const float e = loss * air[i], w = w1[i] * w2[i] * w3[i] * (1.0f + e * (1.0f + 0.5f * e));
                const float c = w * static_cast<float>(pr[l]), s = w * static_cast<float>(pi[l]);
                re[i] += sr * c - si * s;
                im[i] += sr * s + si * c;
            }
            for (int l = 0; l < 4; ++l) {
                const double t = pr[l] * tr - pi[l] * ti;
                pi[l] = pr[l] * ti + pi[l] * tr;
                pr[l] = t;
            }
        }
    }

    explicit RoomResponses(double fs) : fs_(fs)
    {
        FixedFft<2 * kNear>::get();
        FixedFft<2 * kFar>::get();
        const Common common(fs);
        // each cabinet on its own thread
        std::vector<std::thread> threads;
        threads.reserve(kCabs);
        int started = 1;
        const auto one = [this, &common](int cab) {
            const Cab c(cab, common);
            for (int size = 0; size < kNumRoomSizes; ++size) {
                std::vector<float> h[2];
                calculate(c, size, common, h);
                store(response_[cab][size], h);
            }
        };
        try {
            for (; started < kCabs; ++started) threads.emplace_back(one, started);
        } catch (const std::exception&) {}   // no more threads: then one after the other
        for (int c = started; c < kCabs; ++c) one(c);
        one(0);
        for (std::thread& t : threads) t.join();
    }

    template <int B>
    static void transform(const std::vector<float>* h, int lag, float* left, float* right, int stride)
    {
        constexpr int N = 2 * B;
        alignas(32) float xr[N] = {}, xi[N] = {}, re[N], im[N];
        for (int i = 0; i < B; ++i) {
            const size_t t = static_cast<size_t>(lag + i);
            if (t < h[0].size()) { xr[i] = h[0][t] / N; xi[i] = h[1][t] / N; }   // 1/N of the inverse FFT
        }
        FixedFft<N>::get().template run<false>(xr, xi, re, im);
        for (int k = 0; k <= B; ++k) {   // two real signals in one transform
            const int m = (N - k) & (N - 1);
            left[k] = 0.5f * (re[k] + re[m]); left[stride + k] = 0.5f * (im[k] - im[m]);
            right[k] = 0.5f * (im[k] + im[m]); right[stride + k] = 0.5f * (re[m] - re[k]);
        }
    }
    static void store(Response& r, const std::vector<float>* h)
    {
        r.farParts = std::max(0, (static_cast<int>(h[0].size()) - 2 * kFar + kFar - 1) / kFar);
        r.spectra.assign(static_cast<size_t>(4 * (kNearParts * kNearStride + r.farParts * kFarStride)), 0.0f);
        for (int p = 0; p < kNearParts; ++p) {
            const int at = p * 2 * kNearStride;
            transform<kNear>(h, (p + 2) * kNear, const_cast<float*>(r.nearPart(0)) + at, const_cast<float*>(r.nearPart(1)) + at, kNearStride);
        }
        for (int p = 0; p < r.farParts; ++p) {
            const int at = p * 2 * kFarStride;
            transform<kFar>(h, (p + 2) * kFar, const_cast<float*>(r.farPart(0)) + at, const_cast<float*>(r.farPart(1)) + at, kFarStride);
        }
    }

    double fs_;
    Response response_[kCabs][kNumRoomSizes];
};

} // namespace bf
