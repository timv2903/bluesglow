// Bluesglow – what the page "Inside the Amp" sees: the voltages and currents of the running simulation
//
// Nothing here changes the sound, and nobody measures as long as nobody looks. The window asks for an amp and
// a part of it (look()); the amp then adds up its values once per sample of the host and hands over a
// picture of them about 30 times a second: mean, lowest and highest value of every point, and the
// waveform of the part one looks at. The audio thread never waits: if the window is reading just now, the
// next picture is the one that arrives.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>

namespace bf {
namespace ckt {

// one value over the time of a picture
struct Reading {
    float mean = 0.0f, low = 0.0f, high = 0.0f;
    float swing() const noexcept { return high - low; }
};

struct TubeReading {
    Reading grid, plate, cathode;   // V against ground
    Reading current;                // mA, plate
    Reading gridCurrent;            // uA
    float cut = 0.0f;               // share of the time without plate current
    float drawing = 0.0f;           // share of the time in which the grid draws current
    float ra = 0.0f, rk = 0.0f, ck = 0.0f;   // its resistors at plate and cathode, the capacitor there (ohms, F; 0: none)
};

// one tube of a side of the output stage
struct PowerReading {
    Reading grid, plate, screen;    // V
    Reading current, screenCurrent, gridCurrent;   // mA
    float cut = 0.0f;
    float heat = 0.0f, screenHeat = 0.0f;          // W
};

// the parts of an amp, in the order of the signal, then what feeds them
enum AmpPart {
    kPartPreamp = 0,                // up to four of them
    kPartStage = 4,                 // between the springs and the inverter
    kPartInverter, kPartDriver, kPartPower, kPartTransformer, kPartSpeaker, kPartFeedback,
    kPartPlates, kPartScreens, kPartInverterSupply, kPartPreampSupply, kPartInputSupply, kPartBias, kPartRectifier,
    kNumAmpParts
};

struct AmpReading {
    static constexpr int kPreamp = 4, kPoints = 600;
    int model = -1;
    int preamp = 0;                 // number of tubes there
    TubeReading tube[kPreamp];      // in the order of the signal
    bool hasStage = false, hasDriver = false;
    TubeReading stage, inverter[2], driver[2];
    int tubes = 2;                  // power tubes
    PowerReading power[2];
    // the supply: 0 plates, 1 screens, 2 inverter, 3 preamp, 4 first tube (0 V: no filter of its own)
    Reading supply[5];
    float load[4] = {};             // mA, mean, what is drawn from each of them
    float filter[5] = {}, feed[5] = {};   // its capacitors (F), and the resistance in front of each (ohms; 0: the choke's own)
    float choke = 0.0f;             // H
    float bias = 0.0f, mains = 1.0f;
    float followers = 0.0f;         // negative supply of the driver
    int rectifier = 0;              // 0 tube, 1 silicon
    float overdrive = 0.0f;         // Gold ODS: 1 with the overdrive channel, 0 without
    float zpp = 0.0f, feedbackOhms = 0.0f;   // load of the output transformer between the plates; resistor of the feedback
    Reading feedback, speaker;      // V
    float speakerRms = 0.0f, watts = 0.0f;
    float travel = 0.0f;            // mm, the most
    float coilHeat = 0.0f;          // K above the room
    float flux = 0.0f;              // of the core of the output transformer, 1: saturated
    // the same without a signal
    bool restKnown = false;
    float restSupply[5] = {}, restLoad[4] = {}, restCurrent = 0.0f, restHeat = 0.0f;   // of one power tube: mA, W
    // small waveforms of the whole way of the signal, all from the same moment on
    static constexpr int kWaves = 160;
    enum Wave { kWaveGrid, kWaveTube, kWaveStage = kWaveTube + kPreamp, kWaveInverter, kWaveDriver, kWavePower, kWaveOther, kWaveSpeaker, kNumWaves };
    bool waves = false;             // complete
    float wavesTime = 0.0f;         // s, the whole width
    float wave[kNumWaves][kWaves] = {};
    // waveform of the part one looks at
    int part = -1;
    float scopeTime = 0.0f;         // s, the whole width
    float scope[2][kPoints] = {};
};

class AmpProbe {
public:
    // ---- the window
    // asks for a part of amp 0 or 1. Has to be repeated: nobody looks any more after a second or so without it
    void look(int amp, int part) noexcept
    {
        amp_.store(amp, std::memory_order_relaxed);
        part_.store(part, std::memory_order_relaxed);
        patience_.store(kPatience, std::memory_order_release);
    }
    // the last picture; its number tells whether it is a new one (0: none yet)
    unsigned read(AmpReading& r) noexcept
    {
        while (busy_.test_and_set(std::memory_order_acquire)) std::this_thread::yield();
        const unsigned n = number_;
        if (n != 0) r = shown_;
        busy_.clear(std::memory_order_release);
        return n;
    }

    // ---- the audio thread
    int wanted() const noexcept { return patience_.load(std::memory_order_acquire) > 0 ? amp_.load(std::memory_order_relaxed) : -1; }
    // from here on it belongs to one amp, at fs samples per second
    void start(double fs) noexcept
    {
        length_ = std::max(1, static_cast<int>(fs / 30.0));
        every_ = std::max(1, static_cast<int>(std::lround(fs / 24000.0)));
        step_ = every_ / fs;
        coarse_ = std::max(1, static_cast<int>(std::lround(fs / 8000.0)));
        coarseStep_ = coarse_ / fs;
        pre_.sample = post_.sample = 0;
        armWaves();
        quiet_ = 0;
        lastPlates_ = 0.0f;
        now = AmpReading();
        restart();
    }
    AmpReading now;   // values that are not added up, set by the amp

    // points that are added up. They are cleared with every picture
    struct Sum {
        double sum = 0.0, low = 1e30, high = -1e30;
        inline void add(double v) noexcept
        {
            sum += v;
            low = v < low ? v : low;
            high = v > high ? v : high;
        }
        Reading take(double invCount) const noexcept
        {
            return invCount > 0.0 && high >= low ? Reading { static_cast<float>(sum * invCount), static_cast<float>(low), static_cast<float>(high) } : Reading {};
        }
    };
    struct TubeSum {
        Sum grid, plate, cathode, current, gridCurrent;
        int cut = 0, drawing = 0;
        // volts; amperes
        inline void add(double g, double p, double k, double ip, double ig) noexcept
        {
            grid.add(g); plate.add(p); cathode.add(k);
            current.add(1e3 * ip);
            gridCurrent.add(1e6 * ig);
            cut += ip < 10e-6;
            drawing += ig > 1e-6;
        }
        void take(TubeReading& r, double inv) const noexcept
        {
            r.grid = grid.take(inv); r.plate = plate.take(inv); r.cathode = cathode.take(inv);
            r.current = current.take(inv); r.gridCurrent = gridCurrent.take(inv);
            r.cut = static_cast<float>(cut * inv);
            r.drawing = static_cast<float>(drawing * inv);
        }
    };
    struct PowerSum {
        Sum grid, plate, screen, current, screenCurrent, gridCurrent;
        double heat = 0.0, screenHeat = 0.0;
        int cut = 0;
        inline void add(double g, double p, double s, double ip, double is, double ig) noexcept
        {
            grid.add(g); plate.add(p); screen.add(s);
            current.add(1e3 * ip); screenCurrent.add(1e3 * is); gridCurrent.add(1e3 * ig);
            heat += p * ip;
            screenHeat += s * is;
            cut += ip < 1e-3;
        }
        void take(PowerReading& r, double inv) const noexcept
        {
            r.grid = grid.take(inv); r.plate = plate.take(inv); r.screen = screen.take(inv);
            r.current = current.take(inv); r.screenCurrent = screenCurrent.take(inv); r.gridCurrent = gridCurrent.take(inv);
            r.heat = static_cast<float>(heat * inv);
            r.screenHeat = static_cast<float>(screenHeat * inv);
            r.cut = static_cast<float>(cut * inv);
        }
    };
    struct Sums {
        int preampCount = 0, count = 0;   // the preamp runs a little ahead of the power amp
        TubeSum tube[AmpReading::kPreamp], stage, inverter[2], driver[2];
        PowerSum power[2];
        Sum supply[5], load[4], feedback, speaker;
        double square = 0.0, watts = 0.0, travel = 0.0, flux = 0.0;
    } sums;

    int part() const noexcept { return shownPart_; }
    // the two waveforms of the part one looks at, one value of each per sample
    inline void trace(double a, double b) noexcept
    {
        level_ += 0.002 * (a - level_);   // it starts where a comes up through its mean
        if (at_ < 0) {
            const bool up = last_ < level_ && a >= level_;
            last_ = a;
            if (!up && ++waited_ < 60 * length_ / 33) return;   // about 60 ms
            at_ = 0;
            skip_ = 0;
        }
        last_ = a;
        if (at_ >= AmpReading::kPoints || --skip_ > 0) return;
        skip_ = every_;
        wave_[0][at_] = static_cast<float>(a);
        wave_[1][at_] = static_cast<float>(b);
        ++at_;
    }
    // the small waveforms. The preamp runs up to one control interval ahead of the power amp, so each has its own
    // counter. They start where the voltage at the first grid (V) comes up through 0; true: this sample is one of theirs
    inline bool preampWave(double grid) noexcept
    {
        const std::int64_t n = pre_.sample++;
        if (waveStart_ < 0) {
            const bool up = lastGrid_ < 0.0 && grid >= 0.0;
            if (up || ++waveWaited_ > length_ / 2) waveStart_ = n;
        }
        lastGrid_ = grid;
        return pre_.takes(n, waveStart_, coarse_);
    }
    inline bool powerWave() noexcept
    {
        const std::int64_t n = post_.sample++;
        return post_.takes(n, waveStart_, coarse_);
    }
    void preampPoint(int wave, double v) noexcept { waves_[wave][pre_.at] = static_cast<float>(v); }
    void powerPoint(int wave, double v) noexcept { waves_[wave][post_.at] = static_cast<float>(v); }
    void preampDone() noexcept { ++pre_.at; }
    void powerDone() noexcept { ++post_.at; }

    bool complete() const noexcept { return sums.count >= length_; }
    // the picture is complete: over to the window
    void hand() noexcept
    {
        const double inv = 1.0 / sums.count, pre = sums.preampCount > 0 ? 1.0 / sums.preampCount : 0.0;
        for (int t = 0; t < now.preamp; ++t) sums.tube[t].take(now.tube[t], pre);
        if (now.hasStage) sums.stage.take(now.stage, inv);
        for (int k = 0; k < 2; ++k) {
            sums.inverter[k].take(now.inverter[k], inv);
            if (now.hasDriver) sums.driver[k].take(now.driver[k], inv);
            sums.power[k].take(now.power[k], inv);
        }
        for (int k = 0; k < 5; ++k) now.supply[k] = sums.supply[k].take(inv);
        for (int k = 0; k < 4; ++k) now.load[k] = sums.load[k].take(inv).mean;
        now.feedback = sums.feedback.take(inv);
        now.speaker = sums.speaker.take(inv);
        now.speakerRms = static_cast<float>(std::sqrt(sums.square * inv));
        now.watts = static_cast<float>(sums.watts * inv);
        now.travel = static_cast<float>(sums.travel);
        now.flux = static_cast<float>(sums.flux);
        findRest();
        if (at_ >= AmpReading::kPoints) {
            now.part = shownPart_;
            now.scopeTime = static_cast<float>(step_ * AmpReading::kPoints);
            std::copy(&wave_[0][0], &wave_[0][0] + 2 * AmpReading::kPoints, &now.scope[0][0]);
            arm();
        }
        if (pre_.at >= AmpReading::kWaves && post_.at >= AmpReading::kWaves) {
            now.waves = true;
            now.wavesTime = static_cast<float>(coarseStep_ * AmpReading::kWaves);
            std::copy(&waves_[0][0], &waves_[0][0] + AmpReading::kNumWaves * AmpReading::kWaves, &now.wave[0][0]);
            armWaves();
        }
        if (!busy_.test_and_set(std::memory_order_acquire)) {
            shown_ = now;
            if (++number_ == 0) number_ = 1;
            busy_.clear(std::memory_order_release);
        }
        patience_.fetch_sub(1, std::memory_order_relaxed);
        restart();
    }

private:
    static constexpr int kPatience = 30;   // pictures

    struct Clock {
        std::int64_t sample = 0;
        int at = 0;
        bool takes(std::int64_t n, std::int64_t start, int every) const noexcept { return start >= 0 && at < AmpReading::kWaves && n >= start && (n - start) % every == 0; }
    };
    void arm() noexcept { at_ = -1; waited_ = 0; }
    void armWaves() noexcept
    {
        waveStart_ = -1;
        waveWaited_ = 0;
        pre_.at = post_.at = 0;
    }
    void restart() noexcept
    {
        sums = Sums();
        const int p = part_.load(std::memory_order_relaxed);
        if (p != shownPart_) {
            shownPart_ = p;
            level_ = last_ = 0.0;
            arm();
        }
    }
    // half a second without a signal: these are the values at rest
    void findRest() noexcept
    {
        const PowerReading& p = now.power[0];
        const bool still = p.current.swing() < 0.15f * p.current.mean && std::fabs(now.supply[0].mean - lastPlates_) < 0.4f;
        lastPlates_ = now.supply[0].mean;
        quiet_ = still ? quiet_ + 1 : 0;
        if (quiet_ < 15) return;
        now.restKnown = true;
        for (int k = 0; k < 5; ++k) now.restSupply[k] = now.supply[k].mean;
        for (int k = 0; k < 4; ++k) now.restLoad[k] = now.load[k];
        now.restCurrent = 0.5f * (now.power[0].current.mean + now.power[1].current.mean);
        now.restHeat = 0.5f * (now.power[0].heat + now.power[1].heat);
    }

    std::atomic<int> amp_ { 0 }, part_ { 0 }, patience_ { 0 };
    std::atomic_flag busy_ = ATOMIC_FLAG_INIT;
    AmpReading shown_;        // both belong to whoever holds busy_
    unsigned number_ = 0;

    int length_ = 1600, every_ = 2, shownPart_ = -1, quiet_ = 0;
    double step_ = 1.0 / 24000.0;
    float lastPlates_ = 0.0f;
    int at_ = -1, waited_ = 0, skip_ = 0;
    double level_ = 0.0, last_ = 0.0;
    float wave_[2][AmpReading::kPoints] = {};
    // the small waveforms
    Clock pre_, post_;
    int coarse_ = 6, waveWaited_ = 0;
    double coarseStep_ = 1.0 / 8000.0, lastGrid_ = 0.0;
    std::int64_t waveStart_ = -1;
    float waves_[AmpReading::kNumWaves][AmpReading::kWaves] = {};
};

} // namespace ckt
} // namespace bf
