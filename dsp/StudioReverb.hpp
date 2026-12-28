// Bluesglow – stereo studio reverb (plate / hall / room)
//
// Pre-delay -> 4 series all-pass diffusers -> 8-line feedback delay network
// with a normalised Hadamard matrix. Every line is slightly modulated (lush,
// no metallic ringing) and has a low-pass in its loop so that the treble
// decays faster than the body, like a real room. The room type adds early
// reflections. The wet signal is high-passed to keep the guitar tight.
#pragma once

#include "Filters.hpp"

namespace bf {

class StudioReverb {
public:
    enum Type { kPlate = 0, kHall = 1, kRoom = 2, kNumTypes = 3 };

    void prepare(double fs)
    {
        fs_ = fs;
        pre_.allocate(static_cast<size_t>(0.25 * fs));
        quietLen_ = static_cast<int>(0.30 * fs);   // longer than any of the lines
        static constexpr double apMs[kDiffusers] = { 4.77, 3.59, 12.73, 9.31 };
        for (int i = 0; i < kDiffusers; ++i) {
            diff_[i].len = static_cast<size_t>(apMs[i] * 0.001 * fs);
            diff_[i].line.allocate(diff_[i].len + 4);
        }
        for (int i = 0; i < kLines; ++i)
            lines_[i].allocate(static_cast<size_t>(0.110 * fs));   // longest hall line + modulation
        er_.allocate(static_cast<size_t>(0.060 * fs));
        wetHpL_.setHighpass(fs, 140.0, 0.707);
        wetHpR_.setHighpass(fs, 140.0, 0.707);
        type_ = -1;
        setType(kPlate);
        set(0.5, 20.0, 0.5, 0);
        reset();
    }

    void reset() noexcept
    {
        pre_.clear();
        er_.clear();
        for (auto& d : diff_) d.line.clear();
        for (int i = 0; i < kLines; ++i) {
            lines_[i].clear();
            damp_[i].reset();
        }
        wetHpL_.reset(); wetHpR_.reset();
        send_.snap(1.0);
        quiet_ = quietLen_ + 1;
    }

    // nothing above -120 dBFS in the lines any more: with a silent input
    // process() could only return silence
    bool empty() const noexcept { return quiet_ > quietLen_; }

    // to be called while the output is muted. The new type starts empty, and a note
    // that sounds at that moment comes in softly: its first reflections would click
    void setType(int type) noexcept
    {
        if (type == type_)
            return;
        type_ = type;
        if (!empty()) { send_.snap(0.0); send_.setTarget(1.0, static_cast<int>(0.020 * fs_)); }
        pre_.clear();
        er_.clear();
        for (auto& d : diff_) d.line.clear();
        static constexpr double plate[kLines] = { 14.3, 17.9, 21.1, 24.7, 28.9, 32.3, 37.1, 41.9 };
        static constexpr double hall[kLines] = { 29.7, 37.1, 43.9, 51.7, 59.3, 67.1, 77.9, 89.3 };
        static constexpr double room[kLines] = { 7.9, 10.3, 12.7, 15.1, 18.7, 21.9, 25.3, 29.9 };
        const double* ms = type == kHall ? hall : (type == kRoom ? room : plate);
        const double modMs = type == kHall ? 0.45 : (type == kRoom ? 0.12 : 0.25);
        for (int i = 0; i < kLines; ++i) {
            len_[i] = ms[i] * 0.001 * fs_;
            modDepth_[i] = modMs * 0.001 * fs_;
            lfoInc_[i] = (0.31 + 0.11 * i) / fs_;
            lfoPhase_[i] = 0.137 * i;
        }
        diffG_ = type == kPlate ? 0.75 : (type == kHall ? 0.68 : 0.6);
        valid_ = false;
        for (int i = 0; i < kLines; ++i) {
            lines_[i].clear();
            damp_[i].reset();
        }
    }

    // decay 0..1, pre-delay in ms, tone 0..1 (dark .. bright); the pre-delay gets there in `ramp` samples
    void set(double decay, double predelayMs, double tone, int ramp) noexcept
    {
        predelay_.setTarget(clamp(predelayMs, 0.0, 240.0) * 0.001 * fs_, ramp);
        if (valid_ && decay == decay_ && tone == tone_)
            return;
        decay_ = decay; tone_ = tone; valid_ = true;
        double tMin = 0.5, tMax = 5.0;
        if (type_ == kHall) { tMin = 1.0; tMax = 9.0; }
        if (type_ == kRoom) { tMin = 0.25; tMax = 2.2; }
        // x1.18: the in-loop treble damping shortens the broadband decay, compensate for it
        const double t60 = 1.18 * tMin * std::pow(tMax / tMin, decay);
        for (int i = 0; i < kLines; ++i) {
            g_[i] = std::pow(10.0, -3.0 * len_[i] / (t60 * fs_));
            damp_[i].setLowpass(fs_, 2000.0 * std::pow(6.0, tone) * (type_ == kPlate ? 1.3 : 1.0));
        }
    }

    inline void process(double inL, double inR, double& outL, double& outR) noexcept
    {
        const double in = 0.5 * (inL + inR) * smoothstep(send_.next());
        pre_.push(in);
        const double pd = predelay_.next();
        double x = pd >= 1.0 ? pre_.read(pd) : in + pd * (pre_.tap(1) - in);

        double erL = 0.0, erR = 0.0;
        if (type_ == kRoom) {
            er_.push(x);
            static constexpr int tapsL[4] = { 211, 487, 773, 1103 };   // in samples @ 48k, scaled below
            static constexpr int tapsR[4] = { 293, 557, 859, 1201 };
            static constexpr double gains[4] = { 0.55, -0.55 * 0.75, 0.55 * 0.5625, -0.55 * 0.421875 };   // 0.75 each
            const double sc = fs_ / 48000.0;
            for (int i = 0; i < 4; ++i) {
                erL += gains[i] * er_.tap(static_cast<size_t>(tapsL[i] * sc));
                erR += gains[i] * er_.tap(static_cast<size_t>(tapsR[i] * sc));
            }
        }

        for (auto& d : diff_) x = d.process(x, diffG_);

        double y[kLines];
        for (int i = 0; i < kLines; ++i) {
            lfoPhase_[i] += lfoInc_[i];
            if (lfoPhase_[i] >= 1.0) lfoPhase_[i] -= 1.0;
            const double d = len_[i] + modDepth_[i] * sinCycle(lfoPhase_[i]);
            y[i] = damp_[i].process(lines_[i].read(d)) * g_[i];
        }

        // fast Walsh-Hadamard transform (orthogonal mixing)
        double h[kLines], energy = in * in + x * x;
        for (int i = 0; i < kLines; ++i) { h[i] = y[i]; energy += y[i] * y[i]; }
        if (energy > 1e-12) quiet_ = 0;
        else if (!empty()) ++quiet_;
        for (int len = 1; len < kLines; len <<= 1)
            for (int i = 0; i < kLines; i += len << 1)
                for (int j = i; j < i + len; ++j) {
                    const double a = h[j], b = h[j + len];
                    h[j] = a + b;
                    h[j + len] = a - b;
                }
        const double norm = 0.35355339059327373;   // 1/sqrt(8)
        for (int i = 0; i < kLines; ++i)
            lines_[i].push(h[i] * norm + x * ((i & 1) ? -0.5 : 0.5));

        // disjoint line sets per side -> decorrelated (wide, but mono compatible)
        const double l = y[0] - y[2] + y[4] - y[6];
        const double r = y[1] - y[3] + y[5] - y[7];
        outL = wetHpL_.process(0.55 * l + erL);
        outR = wetHpR_.process(0.55 * r + erR);
    }

private:
    static constexpr int kLines = 8;
    static constexpr int kDiffusers = 4;

    struct Diffuser {
        DelayLine line;
        size_t len = 100;
        inline double process(double x, double g) noexcept
        {
            const double v = line.tap(len - 1);
            const double w = x + g * v;
            line.push(w);
            return v - g * w;
        }
    };

    double fs_ = 48000.0;
    int type_ = -1;
    int quiet_ = 0, quietLen_ = 14400;   // samples since something audible went into the lines
    bool valid_ = false;
    double decay_ = -1.0, tone_ = -1.0, diffG_ = 0.7;
    Ramp predelay_, send_;
    DelayLine pre_, er_;
    Diffuser diff_[kDiffusers];
    DelayLine lines_[kLines];
    OnePole damp_[kLines];
    double len_[kLines] {}, g_[kLines] {}, modDepth_[kLines] {}, lfoInc_[kLines] {}, lfoPhase_[kLines] {};
    Biquad wetHpL_, wetHpR_;
};

} // namespace bf
