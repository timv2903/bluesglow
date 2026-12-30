// Bluesglow – complete signal chain
//
//  Input (-> Tuner) -> Gate -> Guitar & cable -> Transpose
//   -> pedals in any order (PedalOrder.hpp), as they come:
//      Wah -> Compressor
//   -> [ Fuzz -> Green Screamer -> Golden Blend -> Boost -> Vibe -> Bucket Echo
//        -> preamp circuit ]                                                  oversampled
//   -> Gate (2nd stage) -> Spring reverb + Tremolo
//   -> [ recovery stage, phase inverter, power amp, supply, transformer ]      oversampled
//   -> Cabinet + Mic (+ room, stereo)
//   -> EQ -> Doubler -> Delay -> Studio reverb -> Output
//
// The amp itself is a circuit simulation (dsp/circuit/CircuitAmp.hpp).
//
// The engine is independent of any plugin framework so it can be tested offline.
#pragma once

#include "BoosterPedals.hpp"
#include "BucketEcho.hpp"
#include "Cabinet.hpp"
#include "DrivePedals.hpp"
#include "Effects.hpp"
#include "Filters.hpp"
#include "FuzzPedal.hpp"
#include "Oversampler.hpp"
#include "Params.hpp"
#include "OptoCompressor.hpp"
#include "OctaveFuzz.hpp"
#include "PedalOrder.hpp"
#include "PureBoost.hpp"
#include "PitchDoubler.hpp"
#include "RoomMics.hpp"
#include "GuitarInput.hpp"
#include "Helper.hpp"
#include "Knobs.hpp"
#include "NoiseGate.hpp"
#include "OldProjects.hpp"
#include "SpringReverb.hpp"
#include "StudioReverb.hpp"
#include "Tuner.hpp"
#include "VibePedal.hpp"
#include "WahPedal.hpp"
#include "circuit/CircuitAmp.hpp"
#include "circuit/OptoTremolo.hpp"

#include <atomic>

namespace bf {

// ---------------------------------------------------------------------------
// The settings as the host, the interface and automation write them: any thread
// may do that at any time, also two at once. Every value stands for itself, so
// nobody can bring back an old value of another control
class SharedParams {
public:
    SharedParams() noexcept
    {
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) v_[i].store(kParamInfo[i].def, std::memory_order_relaxed);
    }
    void set(int id, float value) noexcept
    {
        if (std::isfinite(value)) v_[id].store(value, std::memory_order_relaxed);
    }
    float get(int id) const noexcept { return v_[id].load(std::memory_order_relaxed); }

private:
    std::atomic<float> v_[kNumInputParams];
    static_assert(std::atomic<float>::is_always_lock_free, "the audio thread must never wait");
};

// ---------------------------------------------------------------------------
// level matching of the circuit models (speaker volts at full power -> engine level)
inline double circuitOutTrim(int model) noexcept
{
    constexpr double kGain[kNumAmps] = { 0.265, 0.584, 0.353, 0.532, 0.45, 0.45, 0.30, 0.45 };
    constexpr double kDb[kNumAmps] = { -2.25, -2.2, -0.8, 0.5, -0.3, -0.85, 0.0, -2.0 };   // corrections since
    return kGain[model] * dbToGain(kDb[model]);
}
// input sensitivity: the amps get what the guitar gives. Only the Steel, which has a third gain stage
// behind its filters, is calibrated so that it starts to break up near the middle of the Gain knob
inline double circuitInputTrimDb(int model) noexcept { return model == 4 ? -7.0 : 0.0; }
// spring reverb send/return scaling for the circuit preamp (volts at the mixer)
inline double circuitSpringScale(int model) noexcept
{
    switch (model) {
    case 0:
    case 6: return 1.15;     // the plate in front of the 3.3M resistor, which leaves little: the driver gets it all
    case 2: return 0.0035;   // its master comes behind this point, not in front
    case 4: return 0.008;
    case 5: return 0.6;      // behind the 1M / 68k divider, too
    default: return 0.02;
    }
}
// spring return level
inline double circuitSpringReturn(int model) noexcept
{
    if (model == 0 || model == 6) return 0.98;   // makes up for the lows its coupling capacitor takes away
    return model == 1 || model == 3 || model == 7 ? 1.0 : 0.8;
}
// level of the driver stage: how loud the springs are at a given REVERB. Blackface and Texas: from the drawing and
// measured tanks (docs/real-devices.md). The others have no springs of their own; chosen by ear for the presets
inline double circuitSpringLevel(int model) noexcept
{
    constexpr double kDb[kNumAmps] = { 11.0, 6.0, 7.8, 5.9, 5.4, 7.7, 11.0, 5.9 };
    return dbToGain(kDb[model]);
}

// corner of the capacitor between the tank and the reverb knob in Hz. Blackface and Texas: 3 nF from the
// plate of the recovery stage (38k) into the 100k pot. The others: see SpringReverb::setReturn()
inline double circuitSpringCorner(int model) noexcept
{
    return model == 0 || model == 6 ? 384.0 : 0.0;
}

// ---------------------------------------------------------------------------
// the driver stage of the springs
class TankDriver {
public:
    void build(double fs) noexcept { stage_.build(ckt::ReverbDriverBlock::Config(), 1.0 / fs); reset(); }
    void setModel(int model) noexcept { level_ = circuitSpringLevel(model); }
    void reset() noexcept { stage_.initDC(kBPlus); }
    inline double process(double grid) noexcept { return stage_.process(grid, kBPlus) * level_; }

private:
    static constexpr double kBPlus = 400.0;
    double level_ = 1.0;
    ckt::ReverbDriverBlock stage_;
};

// ---------------------------------------------------------------------------
class AmpEngine {
public:
    // control interval in base rate samples: the controls are smoothed and passed
    // on every 32 samples, on a fixed grid that does not depend on how the host
    // splits its buffers. The audio is processed in pieces of at most this length
    static constexpr int kBlock = 32;
    static_assert(kBlock == ckt::CircuitAmp::kControlInterval, "the circuit glides over one control interval");
    static constexpr int kMaxFactor = 8;
    // the input is limited to +24 dBFS. No guitar gets there, but a broken
    // plugin in front may
    static constexpr double kMaxInput = 16.0;
    // circuit settling work per base-rate sample while silent (supply steps of ~0.1 us)
    static constexpr int kSettleBudgetPerSample = 60;

    void prepare(double sampleRate)
    {
        fs_ = sampleRate;
        takeParams();
        ckt::prebuildTables();   // never build tube tables on the audio thread
        if (useHelper_) helper_.start(); else helper_.stop();
        quality_ = -1;
        prepared_ = false;
        setQuality(qualityIndex(target_[kQuality]));

        comp_.prepare(fs_); compOs_.prepare(fs_); compOs_.setRate(fsOs_);
        wah_.prepare(fs_); wahOs_.prepare(fs_); wahOs_.setRate(fsOs_);
        prepared_ = true;
        tuner_.prepare(fs_);
        spring_.prepare(fs_);
        cab_.prepare(fs_);
        cabB_.prepare(fs_);
        room_.prepare(fs_);
        springB_.prepare(fs_);
        pitch_.prepare(fs_);
        guitar_.prepare(fs_);
        optoTrem_.prepare(fs_);
        buildReverbDrivers();
        doubler_.prepare(fs_);
        takeB_.prepare(fs_, 54321u);
        eq_.prepare(fs_);
        delay_.prepare(fs_);
        verb_.prepare(fs_);

        gate_.prepare(fs_);
        echoEnvK_ = 1.0 - std::exp(-1.0 / (0.030 * fs_));
        smoothK_ = 1.0 - std::exp(-kBlock / (0.025 * fs_));
        maxMove_ = kBlock / (kFullTravel * fs_);
        meterDecay_ = std::exp(-kBlock / (0.35 * fs_));
        meterHold_ = static_cast<int>(0.25 * fs_ / kBlock);
        fadeLen_ = static_cast<int>(0.006 * fs_);
        sleepLen_ = static_cast<int>(kSleepAfter * fs_);
        humDecay_ = std::exp(-1.0 / (0.25 * fs_));

        model_ = cab_type_ = verbType_ = modelB_ = -1;   // force a full re-configuration at the new rate
        dual_ = false;
        applyStructure(quality_, static_cast<int>(target_[kAmpModel] + 0.5f), static_cast<int>(target_[kCabinet] + 0.5f),
                       static_cast<int>(target_[kMicType] + 0.5f), static_cast<int>(target_[kMic2Type] + 0.5f),
                       static_cast<int>(target_[kVerbType] + 0.5f),
                       target_[kAmpBOn] > 0.5f, static_cast<int>(target_[kAmpBModel] + 0.5f),
                       static_cast<int>(target_[kRoomSize] + 0.5f), cabinetsOf131(target_[kCabinets131]));
        while (circuit_.settling()) circuit_.settleStep(1 << 30);   // not on the audio thread: settle at once
        while (dual_ && circuitB_.settling()) circuitB_.settleStep(1 << 30);
        first_ = true;
        reset();
    }

    void reset()
    {
        os1_.reset(); os2_.reset();
        comp_.reset(); compOs_.reset(); wahOs_.reset(); ts_.reset(); breaker_.reset(); boostPre_.reset(); boostPost_.reset(); takeB_.reset(); horse_.reset();
        wah_.reset(); fuzz_.reset(); vibe_.reset(); echo_.reset(); treble_.reset(); radio_.reset(); octave_.reset(); tuner_.reset();
        spring_.reset(); cab_.reset(); room_.reset();
        cabB_.reset(); springB_.reset(); os1B_.reset(); os2B_.reset(); pitch_.reset(); doubler_.reset(); guitar_.reset();
        optoTrem_.reset(); drvA_.reset(); drvB_.reset();
        eq_.reset(); delay_.reset(); verb_.reset();
        gate_.reset(); echoEnv_ = 0.0;
        tsRunning_ = breakerRunning_ = octaveRunning_ = horseRunning_ = compRunning_ = false;
        boostPreRunning_ = boostPostRunning_ = false;
        wahRunning_ = fuzzRunning_ = vibeRunning_ = echoRunning_ = trebleRunning_ = radioRunning_ = tunerRunning_ = false;
        guitarRunning_ = false;
        pitchRunning_ = doublerRunning_ = eqRunning_ = roomRunning_ = false;
        meterIn_ = meterOut_ = {};
        springRunning_ = true;   // everything is reset: starts without a fade
        springIn_.snap(1.0);
        delayRunning_ = false;
        ampAsleep_ = asleep_ = false;
        silent_ = outQuiet_ = 0;
        hum_ = 0.0;
        ampOut_.snap(1.0);
        grid_ = 0;
        settleCredit_ = 0;
        failed_ = false;
    }

    // the controls: from any thread, taken over at the next control interval
    void setParam(int id, float value) noexcept { shared_.set(id, value); }
    float param(int id) const noexcept { return shared_.get(id); }
    void setParams(const AmpParams& p) noexcept
    {
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) shared_.set(i, p[i]);
    }
    void setTempo(double bpm) noexcept { if (bpm > 20.0 && bpm < 999.0) bpm_ = bpm; }

    int oversamplingFactor() const noexcept { return factor_; }
    const ckt::CircuitAmp& circuit() const noexcept { return circuit_; }
    float tunerFrequency() const noexcept { return tunerRunning_ ? tuner_.frequency() : 0.0f; }

    // user cabinet IR (already prepared for this sample rate, see ImpulseResponse.hpp).
    // Call from a non-audio thread; it is switched in click-free. len 0 removes it.
    void setUserIr(const float* h, int len) { cab_.ir().install(h, len); cabB_.ir().install(h, len); }
    float inputLevelDb() const noexcept { return toDb(meterIn_.level); }
    float outputLevelDb() const noexcept { return toDb(meterOut_.level); }
    float inputNoiseDb() const noexcept { return static_cast<float>(gate_.noiseDb()); }
    bool gateOpen() const noexcept { return gate_.isOpen(); }
    void setHelper(bool on) noexcept { useHelper_ = on; }   // tests: before prepare()
    // the page "Inside the Amp" looks at the amps through this one (AmpProbe.hpp). Before the first sound
    void setProbe(ckt::AmpProbe* probe) noexcept { probe_ = probe; }
    bool ampAsleep() const noexcept { return ampAsleep_; }   // tests
    bool asleep() const noexcept { return asleep_; }
    // mean plate current of one power tube of amp A in mA
    float tubeCurrentMa() const noexcept
    {
        const double ma = 1e3 * circuit_.tubeCurrent();
        return static_cast<float>(ma > 0.0 && ma < 1000.0 ? ma : 0.0);
    }
    float compressionDb() const noexcept { return compRunning_ ? static_cast<float>(-compressor().gainReductionDb()) : 0.0f; }
    float radioLimitingDb() const noexcept { return radioRunning_ ? static_cast<float>(-radio_.gainReductionDb()) : 0.0f; }

    void process(const float* in, float* outL, float* outR, int frames) noexcept
    {
        int done = 0;
        while (done < frames) {
            if (grid_ == 0) updateControls();
            const int left = kBlock - grid_;
            const int n = (frames - done) < left ? (frames - done) : left;
            processBlock(in + done, outL + done, outR ? outR + done : nullptr, n);
            grid_ = (grid_ + n) % kBlock;
            done += n;
        }
    }

private:
    static float toDb(double lin) noexcept
    {
        const double db = 20.0 * std::log10(lin + 1e-9);
        return static_cast<float>(db < -60.0 ? -60.0 : db);
    }

    // transparent below -1 dBFS, then rounds off smoothly towards 0 dBFS (no digital overs)
    static inline double safetyClip(double x) noexcept
    {
        const double a = std::fabs(x);
        if (a <= 0.89)
            return x;
        const double y = 0.89 + 0.11 * std::tanh((a - 0.89) / 0.11);
        return x < 0.0 ? -y : y;
    }

    void takeParams() noexcept
    {
        bool news = false;
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
            const float v = shared_.get(i);
            news |= v != given_[i];
            given_[i] = v;
        }
        if (!news && !first_) return;
        target_ = given_;
        useNewScales(target_);   // older projects
    }

    static bool isContinuous(int i) noexcept
    {
        const PType t = kParamInfo[i].type;
        return t == PType::Knob || t == PType::Value;
    }

    // oversampling factor: 4x (High: 8x) up to 50 kHz, half of that up to 100 kHz, ...
    static int qualityIndex(float v) noexcept { return v > 1.5f ? 2 : (v > 0.5f ? 1 : 0); }

    void setQuality(int q) noexcept
    {
        quality_ = q;
        const int base = fs_ <= 50000.0 ? 4 : (fs_ <= 100000.0 ? 2 : 1);
        // 0 Normal, 1 High (twice the rate), 2 Eco (half the rate: for slow CPUs)
        factor_ = q == 1 ? base * 2 : (q == 2 ? (base > 1 ? base / 2 : 1) : base);
        fsOs_ = fs_ * factor_;
        os1_.prepare(fs_, factor_);
        os2_.prepare(fs_, factor_);
        os1B_.prepare(fs_, factor_);
        os2B_.prepare(fs_, factor_);
        ts_.prepare(fsOs_);
        breaker_.prepare(fsOs_);
        boostPre_.prepare(fsOs_);
        boostPost_.prepare(fsOs_);
        horse_.prepare(fsOs_);
        fuzz_.prepare(fsOs_);
        vibe_.prepare(fsOs_);
        echo_.prepare(fsOs_);
        treble_.prepare(fsOs_);
        radio_.prepare(fsOs_);
        octave_.prepare(fsOs_);
        if (prepared_) {   // else prepare() does it
            compOs_.setRate(fsOs_);
            wahOs_.setRate(fsOs_);
        }
        if (chain_.compOs) compRunning_ = false;
        if (chain_.wahOs) wahRunning_ = false;
        tsRunning_ = breakerRunning_ = horseRunning_ = fuzzRunning_ = vibeRunning_ = echoRunning_ = trebleRunning_ = radioRunning_ = octaveRunning_ = false;
        boostPreRunning_ = boostPostRunning_ = false;
        model_ = -1;   // the circuit is rebuilt at the new rate
        modelB_ = -1;
    }

    void buildReverbDrivers() noexcept
    {
        for (TankDriver* d : { &drvA_, &drvB_ }) d->build(fs_);
    }

    // ---- the pedals between guitar and amp -----------------------------------------
    // Wah and compressor hardly distort: at the start of the chain they run at the base rate. Behind another pedal they
    // get what that one makes of the signal, so they run oversampled like the rest, with circuits of their own.
    // The boost in "Pre" is a second one, so that switching between Pre and Post is a crossfade
    static constexpr int kBoostBefore = kNumPedals, kNumSteps = kNumPedals + 1;
    struct Chain {
        int step[kNumSteps] = {}, count = 0, base = 0;   // Pedal or kBoostBefore; the first `base` ones run at the base rate
        unsigned in = 0;                                 // the same as bits. What is missing stands on the shelf
        bool wahOs = false, compOs = false;
        void add(int s) noexcept { step[count++] = s; in |= 1u << s; }
        bool has(int s) const noexcept { return (in >> s & 1u) != 0; }
        bool operator==(const Chain& c) const noexcept
        {
            for (int k = 0; k < kNumSteps; ++k) if (step[k] != c.step[k]) return false;
            return count == c.count;
        }
    };
    static Chain chainFor(const AmpParams& p) noexcept
    {
        Chain c;
        bool before = false;
        for (const int pedal : pedalPlaces(p)) {
            if (kPedalPlaces[pedal].drive() && !before) { c.add(kBoostBefore); before = true; }
            c.add(pedal);
        }
        while (c.base < c.count && (c.step[c.base] == kPedalWah || c.step[c.base] == kPedalComp)) ++c.base;
        c.wahOs = c.compOs = true;
        for (int k = 0; k < c.base; ++k) (c.step[k] == kPedalWah ? c.wahOs : c.compOs) = false;
        return c;
    }
    static bool inUse(const Ramp& r) noexcept { return r.value > 0.0 || r.target > 0.0; }
    Ramp& mixOf(int step) noexcept
    {
        switch (step) {
        case kPedalWah: return wahMix_;
        case kPedalComp: return compMix_;
        case kPedalFuzz: return fuzzMix_;
        case kPedalScreamer: return tsMix_;
        case kPedalHorse: return horseMix_;
        case kPedalBoost: return boostPostMix_;
        case kPedalVibe: return vibeMix_;
        case kPedalEcho: return echoMix_;
        case kPedalTreble: return trebleMix_;
        case kPedalRadio: return radioMix_;
        case kPedalBreaker: return breakerMix_;
        case kPedalOctave: return octaveMix_;
        default: return boostPreMix_;
        }
    }
    // switched on, and not on the shelf
    static bool isOn(int step, const Chain& c, const AmpParams& p) noexcept
    {
        if (!c.has(step)) return false;
        if (step == kBoostBefore || step == kPedalBoost) return p[kBoostOn] > 0.5f && c.has(kPedalBoost) && boostInFront(p) == (step == kBoostBefore);
        return p[kPedalPlaces[step].onParam] > 0.5f;
    }
    // the same pedals that sound in the same order: nobody hears the change
    bool soundsTheSame(const Chain& a, const Chain& b) noexcept
    {
        const auto heard = [&](const Chain& c, int k) { return isOn(c.step[k], c, target_) || inUse(mixOf(c.step[k])); };
        int i = 0, k = 0;
        for (;;) {
            while (i < a.count && !heard(a, i)) ++i;
            while (k < b.count && !heard(b, k)) ++k;
            if (i == a.count || k == b.count) return i == a.count && k == b.count;
            if (a.step[i] != b.step[k] || (i < a.base) != (k < b.base)) return false;
            ++i; ++k;
        }
    }
    void setChain(const Chain& c) noexcept
    {
        // what comes from the shelf, goes there or changes its rate begins anew
        unsigned anew = c.in ^ chain_.in;
        if (c.wahOs != chain_.wahOs) anew |= 1u << kPedalWah;
        if (c.compOs != chain_.compOs) anew |= 1u << kPedalComp;
        for (int step = 0; step < kNumSteps; ++step) {
            if (!(anew >> step & 1u)) continue;
            stopped(step);
            mixOf(step).snap(isOn(step, c, target_) ? 1.0 : 0.0);
        }
        chain_ = c;
    }
    void stopped(int step) noexcept
    {
        switch (step) {
        case kPedalWah: wahRunning_ = false; break;
        case kPedalComp: compRunning_ = false; break;
        case kPedalFuzz: fuzzRunning_ = false; break;
        case kPedalScreamer: tsRunning_ = false; break;
        case kPedalHorse: horseRunning_ = false; break;
        case kPedalBoost: boostPostRunning_ = false; break;
        case kPedalVibe: vibeRunning_ = false; break;
        case kPedalEcho: echoRunning_ = false; break;
        case kPedalTreble: trebleRunning_ = false; break;
        case kPedalRadio: radioRunning_ = false; break;
        case kPedalBreaker: breakerRunning_ = false; break;
        case kPedalOctave: octaveRunning_ = false; break;
        default: boostPreRunning_ = false; break;
        }
    }
    // nothing but cable between the guitar and this pedal
    bool firstBehindGuitar(int pedal, const AmpParams& p) const noexcept
    {
        for (int k = 0; k < chain_.count && chain_.step[k] != pedal; ++k)
            if (isOn(chain_.step[k], chain_, p)) return false;
        return true;
    }
    Wah& wah() noexcept { return chain_.wahOs ? wahOs_ : wah_; }
    OptoCompressor& compressor() noexcept { return chain_.compOs ? compOs_ : comp_; }
    const OptoCompressor& compressor() const noexcept { return chain_.compOs ? compOs_ : comp_; }

    // a pedal with its crossfade between off and on, n samples in place
    template <class P>
    static void insert(P& pedal, Ramp& mix, bool& running, double* x, int n) noexcept
    {
        if (mix.remaining == 0 && mix.value <= 1e-6) { running = false; return; }
        for (int i = 0; i < n; ++i) {
            const double m = mix.next();
            if (m > 1e-6) {
                if (!running) { pedal.reset(); running = true; }
                x[i] += m * (pedal.process(x[i]) - x[i]);
            } else {
                running = false;
            }
        }
    }
    void runPedal(int step, double* x, int n) noexcept   // oversampled
    {
        switch (step) {
        case kPedalWah: insert(wahOs_, wahMix_, wahRunning_, x, n); break;
        case kPedalComp: insert(compOs_, compMix_, compRunning_, x, n); break;
        case kPedalFuzz: insert(fuzz_, fuzzMix_, fuzzRunning_, x, n); break;
        case kPedalHorse: insert(horse_, horseMix_, horseRunning_, x, n); break;
        case kPedalVibe: insert(vibe_, vibeMix_, vibeRunning_, x, n); break;
        case kPedalTreble: insert(treble_, trebleMix_, trebleRunning_, x, n); break;
        case kPedalRadio: insert(radio_, radioMix_, radioRunning_, x, n); break;
        case kPedalScreamer: insert(ts_, tsMix_, tsRunning_, x, n); break;
        case kPedalBreaker: insert(breaker_, breakerMix_, breakerRunning_, x, n); break;
        case kPedalOctave: insert(octave_, octaveMix_, octaveRunning_, x, n); break;
        case kBoostBefore:
            // Pre and Post hand over to each other so that both together boost as much as one: two boosts
            // in a row, each halfway, would be louder than either
            if (boostPreMix_.remaining == 0 && boostPreMix_.value <= 1e-6) { boostPreRunning_ = false; break; }
            for (int i = 0; i < n; ++i) {
                const double bm = boostPreMix_.next() / (1.0 + postMix_[i] * (boostPre_.gain() - 1.0));
                if (bm > 1e-6) {
                    if (!boostPreRunning_) { boostPre_.reset(); boostPreRunning_ = true; }
                    x[i] += bm * (boostPre_.process(x[i]) - x[i]);
                } else {
                    boostPreRunning_ = false;
                }
            }
            break;
        case kPedalBoost:   // its ramp has already run
            if (boostPostMix_.remaining == 0 && boostPostMix_.value <= 1e-6 && postMix_[0] <= 1e-6) { boostPostRunning_ = false; break; }
            for (int i = 0; i < n; ++i) {
                if (postMix_[i] > 1e-6) {
                    if (!boostPostRunning_) { boostPost_.reset(); boostPostRunning_ = true; }
                    x[i] += postMix_[i] * (boostPost_.process(x[i]) - x[i]);
                } else {
                    boostPostRunning_ = false;
                }
            }
            break;
        case kPedalEcho:
            if (echoMix_.remaining == 0 && echoMix_.value <= 1e-6) { echoRunning_ = false; break; }
            for (int i = 0; i < n; ++i) {
                const double em = echoMix_.next();
                if (em > 1e-6) {
                    if (!echoRunning_) { echo_.reset(); echoRunning_ = true; }
                    const double wet = em * (echo_.process(x[i]) - x[i]);
                    x[i] += wet;
                    echoPeak_[i / factor_] = maxOf(echoPeak_[i / factor_], std::fabs(wet));
                } else {
                    echoRunning_ = false;
                }
            }
            break;
        default: break;
        }
    }

    // ---- structural changes (quality, amp model, cabinet, mic, reverb type, IR) --
    void applyStructure(int quality, int model, int cab, int mic, int mic2, int verbType, bool dual, int modelB, int roomSize, bool cabs131) noexcept
    {
        if (quality != quality_)
            setQuality(quality);
        if (cab_.ir().pending())
            cab_.ir().flip();   // retried on the next block if the loader holds the lock
        if (cabB_.ir().pending())
            cabB_.ir().flip();
        const bool rebuildCircuit = model != model_;
        const bool rebuildB = dual && (rebuildCircuit || !dual_ || modelB != modelB_);
        model_ = model;
        if (cab != cab_type_) {
            cab_type_ = cab;
            if (!rebuildCircuit) circuit_.setCabinet(cab);
            if (dual && !rebuildB) circuitB_.setCabinet(cab);
        }
        cabs131_ = cabs131;
        cab_.setType(cab, cabs131);
        cabB_.setType(cab, cabs131);
        if (rebuildCircuit) {
            // a few ms of work: happens while the output is faded out
            // the settling runs in slices on the next blocks while the output is silent
            circuitCc_ = circuitControls(target_);
            circuit_.begin(fs_, factor_, model_, cab_type_, circuitCc_);
            spring_.setReturn(circuitSpringCorner(model_));
            drvA_.setModel(model_);
            spring_.reset();
            os1_.reset(); os2_.reset();
        }
        if (rebuildB) {   // second amp (dual): settles in slices like the first
            modelB_ = modelB;
            circuitCcB_ = circuitControlsB(target_);
            circuitB_.begin(fs_, factor_, modelB_, cab_type_, circuitCcB_);
            springB_.setReturn(circuitSpringCorner(modelB_));
            drvB_.setModel(modelB_);
            springB_.reset();
            os1B_.reset(); os2B_.reset();
            cabB_.reset();
        }
        roomSize_ = roomSize;
        if (cab_.room() >= 0) room_.setRoom(cab_.room(), roomSize_);
        dual_ = dual;
        mic_ = mic; mic2_ = mic2;   // applied in updateControls via setMic
        if (verbType != verbType_) { verbType_ = verbType; verb_.setType(verbType); }
    }

    // ---- control mapping (pot tapers) ------------------------------------------
    template <class Values>
    ckt::CircuitControls circuitControls(const Values& v) const noexcept
    {
        return circuitControls(v, static_cast<int>(target_[kAmpModel] + 0.5f), kGain);
    }
    // amp B: its own model and gain, all other controls shared with amp A
    template <class Values>
    ckt::CircuitControls circuitControlsB(const Values& v) const noexcept
    {
        return circuitControls(v, static_cast<int>(target_[kAmpBModel] + 0.5f), kAmpBGain);
    }
    template <class Values>
    ckt::CircuitControls circuitControls(const Values& v, int model, int gainId) const noexcept
    {
        auto knob = [&](int id) { return static_cast<double>(v[id]) / 10.0; };
        ckt::CircuitControls c;
        const AmpPots& pots = ampPots(model);
        c.volume = potShare(knob(gainId), pots.volume);
        c.treble = potShare(knob(kTreble), pots.treble);
        c.middle = model == 0 || model == 6 ? blackfaceMiddle(knob(kMiddle)) : potShare(knob(kMiddle), pots.middle);
        c.bass = potShare(knob(kBass), pots.bass);
        if (model == 2) {
            const GoldPots gold = goldPots(knob(gainId));
            c.volume = gold.volume;
            c.odDrive = gold.level;
            c.odMix = gold.overdrive;
        }
        if (model == 7) c.volume2 = potShare(knob(kGain2), pots.volume);   // it has two
        c.bright = static_cast<double>(v[kBright]);
        c.mid = static_cast<double>(v[kMidSwitch]);
        c.deep = static_cast<double>(v[kDeepSwitch]);
        c.lowFilter = static_cast<double>(v[kLowFilter]);
        c.highFilter = static_cast<double>(v[kHighFilter]);
        c.master = masterShare(knob(kMaster), model);
        c.presence = knob(kPresence);
        c.sag = knob(kSag);
        c.bias = knob(kBias);
        c.variac = knob(kVariac);
        const int rect = static_cast<int>(target_[kRectifier] + 0.5f);
        c.rectifier = rect == 0 ? ckt::nativeRectifier(model) : rect - 1;
        c.tubeAge = knob(kTubeAge);
        const double sd = knob(kSpeakerDrive);
        c.speakerDrive = sd * (1.0 + 2.0 * sd);   // 5: the real speaker, 10: three times the travel
        return c;
    }

    bool circuitBusy() const noexcept
    {
        return circuit_.settling() || (dual_ && circuitB_.settling());
    }

    static bool sameControls(const ckt::CircuitControls& a, const ckt::CircuitControls& b) noexcept
    {
        return a.treble == b.treble && a.middle == b.middle && a.bass == b.bass && a.volume == b.volume && a.volume2 == b.volume2
            && a.mid == b.mid && a.deep == b.deep && a.lowFilter == b.lowFilter && a.highFilter == b.highFilter
            && a.odMix == b.odMix && a.odDrive == b.odDrive && a.bright == b.bright && a.master == b.master
            && a.presence == b.presence && a.sag == b.sag && a.bias == b.bias && a.variac == b.variac
            && a.rectifier == b.rectifier && a.tubeAge == b.tubeAge && a.speakerDrive == b.speakerDrive;
    }

    // a value that is not a number got into the filters or circuits (never
    // expected): start again from silence instead of staying dead
    void recover() noexcept
    {
        reset();
        circuit_.restartSettling();
        if (dual_) circuitB_.restartSettling();
        fade_.snap(0.0);
        fadeTarget_ = 0.0;
    }

    // ---- parameter smoothing & mapping (once per control interval) ----------
    void updateControls() noexcept
    {
        constexpr int n = kBlock;
        if (failed_ || (!circuitBusy() && !(circuit_.ok() && (!dual_ || circuitB_.ok())))) {
            if (!first_) recover();
        }
        meterIn_.fall(meterDecay_);
        meterOut_.fall(meterDecay_);
        if (tunerRunning_) tuner_.work(16);

        const int side = probe_ != nullptr ? probe_->wanted() : -1;
        watched_ = side == 0 || (side == 1 && dual_);
        circuit_.watch(side == 0 ? probe_ : nullptr);
        circuitB_.watch(side == 1 && dual_ ? probe_ : nullptr);

        takeParams();
        const AmpParams& p = target_;
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
            if (first_ || !isContinuous(i)) { sm_[i] = p[i]; speed_[i] = 0.0; continue; }
            // a jump over more than half the travel is limited in speed, and it does not start with full
            // speed: its first steps would be heard
            const double full = maxMove_ * (kParamInfo[i].max - kParamInfo[i].min);
            const double most = std::min(full, speed_[i] + kSoftStart * full);
            const double move = clamp(smoothK_ * (p[i] - sm_[i]), -most, most);
            speed_[i] = std::fabs(move);
            sm_[i] += move;
        }
        // the switches at the tone controls close within 30 ms
        const double brightStep = n / (0.030 * fs_);
        for (int k = 0; k < 3; ++k) {
            const int id = k == 0 ? kBright : (k == 1 ? kMidSwitch : kDeepSwitch);
            const double to = p[id] > 0.5f ? 1.0 : 0.0;
            switch_[k] = first_ ? to : switch_[k] + clamp(to - switch_[k], -brightStep, brightStep);
            sm_[id] = switch_[k];
        }
        // the filter switches as well, 30 ms per position
        for (int k = 0; k < 2; ++k) {
            const int id = k ? kHighFilter : kLowFilter;
            filter_[k] = first_ ? p[id] : filter_[k] + clamp(static_cast<double>(p[id]) - filter_[k], -brightStep, brightStep);
            sm_[id] = filter_[k];
        }
        auto knob = [&](int id) { return sm_[id] / 10.0; };
        auto on = [&](int id) { return p[id] > 0.5f ? 1.0 : 0.0; };

        // structural changes: fade out, switch, fade in (no clicks)
        const int wantModel = static_cast<int>(p[kAmpModel] + 0.5f);
        const int wantCab = static_cast<int>(p[kCabinet] + 0.5f);
        const int wantMic = static_cast<int>(p[kMicType] + 0.5f);
        const int wantMic2 = static_cast<int>(p[kMic2Type] + 0.5f);
        if (static_cast<int>(p[kRoomSize] + 0.5f) != roomSize_ && !roomRunning_ && cab_.room() >= 0) {   // nor this
            roomSize_ = static_cast<int>(p[kRoomSize] + 0.5f);
            room_.setRoom(cab_.room(), roomSize_);
        }
        if (wantMic2 != mic2_ && cab_.micSilent(1) && cabB_.micSilent(1)) mic2_ = wantMic2;   // nobody hears it
        const int wantVerb = static_cast<int>(p[kVerbType] + 0.5f);
        const int wantQuality = qualityIndex(p[kQuality]);
        const bool wantDual = p[kAmpBOn] > 0.5f;
        const int wantModelB = static_cast<int>(p[kAmpBModel] + 0.5f);
        const int wantRoomSize = static_cast<int>(p[kRoomSize] + 0.5f);
        const Chain wantChain = chainFor(p);
        if (!(wantChain == chain_) && (first_ || soundsTheSame(chain_, wantChain))) setChain(wantChain);
        const bool wantCabs131 = cabinetsOf131(p[kCabinets131]);
        const bool changed = wantModel != model_ || wantCab != cab_type_ || wantCabs131 != cabs131_ || wantMic != mic_ || wantMic2 != mic2_ || wantVerb != verbType_
                          || wantQuality != quality_ || cab_.ir().pending() || cabB_.ir().pending()
                          || wantDual != dual_ || (wantDual && wantModelB != modelB_) || wantRoomSize != roomSize_
                          || !(wantChain == chain_);
        if (first_) {
            applyStructure(wantQuality, wantModel, wantCab, wantMic, wantMic2, wantVerb, wantDual, wantModelB, wantRoomSize, wantCabs131);
            // parameters set after prepare(): settle the circuit at the operating point they give
            if (!sameControls(circuitCc_, circuitControls(target_))) {
                circuitCc_ = circuitControls(target_);
                circuit_.begin(fs_, factor_, model_, cab_type_, circuitCc_);
            }
            if (dual_ && !sameControls(circuitCcB_, circuitControlsB(target_))) {
                circuitCcB_ = circuitControlsB(target_);
                circuitB_.begin(fs_, factor_, modelB_, cab_type_, circuitCcB_);
            }
            if (circuitBusy()) { fade_.snap(0.0); fadeTarget_ = 0.0; }
            else { fade_.snap(1.0); fadeTarget_ = 1.0; }
        } else if (changed) {
            if (fade_.value <= 0.0 && fade_.remaining == 0) {
                applyStructure(wantQuality, wantModel, wantCab, wantMic, wantMic2, wantVerb, wantDual, wantModelB, wantRoomSize, wantCabs131);
                setChain(wantChain);
                if (!circuitBusy()) { fade_.setTarget(1.0, fadeLen_); fadeTarget_ = 1.0; }
            } else if (fadeTarget_ != 0.0) {
                fade_.setTarget(0.0, fadeLen_); fadeTarget_ = 0.0;
            }
        } else if (circuitBusy()) {
            // the circuit settles in slices (see processBlock), the output stays silent meanwhile
        } else if (fadeTarget_ != 1.0) {
            fade_.setTarget(1.0, fadeLen_); fadeTarget_ = 1.0;
        }
        // before the pedals change places the guitar is faded out as well: none of them gets a jump
        const double feed = wantChain == chain_ ? 1.0 : 0.0;
        if (first_) chainIn_.snap(feed);
        else if (chainIn_.target != feed) chainIn_.setTarget(feed, fadeLen_);

        const int nOs = n * factor_;
        const int rOs = first_ ? 0 : nOs;
        const int rB = first_ ? 0 : n;
        auto glideB = [&](Ramp& r, double v) { first_ ? r.snap(v) : r.setTarget(v, rB); };
        // switching something on or off: a crossfade of 10 ms, slow enough to
        // stay click-free while a note sounds
        auto fadeOs = [&](Ramp& r, double v) {
            if (first_) r.snap(v);
            else if (r.target != v) r.setTarget(v, static_cast<int>(kSwitchFade * fsOs_));
        };
        auto fadeB = [&](Ramp& r, double v) {
            if (first_) r.snap(v);
            else if (r.target != v) r.setTarget(v, static_cast<int>(kSwitchFade * fs_));
        };

        glideB(inGain_, dbToGain(sm_[kInput]));
        glideB(inVolts_, fullScaleVolts(sm_[kInterface]));
        gate_.set(p[kGate], p[kGateRelease]);
        const auto pedal = [&](int step) { return isOn(step, chain_, p) ? 1.0 : 0.0; };
        fadeB(gateEcho_, pedal(kPedalEcho));

        chain_.wahOs ? fadeOs(wahMix_, pedal(kPedalWah)) : fadeB(wahMix_, pedal(kPedalWah));
        wah().set(knob(kWahPedal), p[kWahMode] > 0.5f, knob(kWahSens), knob(kWahReso));
        fadeOs(fuzzMix_, pedal(kPedalFuzz));
        fadeOs(boostPreMix_, pedal(kBoostBefore));
        fadeOs(boostPostMix_, pedal(kPedalBoost));
        // FAT closes within 20 ms
        const double fatStep = first_ || !(boostPreRunning_ || boostPostRunning_) ? 1.0 : n / (0.020 * fs_);
        boostFat_ += clamp(on(kBoostFat) - boostFat_, -fatStep, fatStep);
        if (inUse(boostPreMix_)) boostPre_.set(knob(kBoostGain), boostFat_, boostPreRunning_ ? rOs : 0);
        if (inUse(boostPostMix_)) boostPost_.set(knob(kBoostGain), boostFat_, boostPostRunning_ ? rOs : 0);
        fadeOs(vibeMix_, pedal(kPedalVibe));
        vibe_.set(knob(kVibeSpeed), knob(kVibeIntensity), p[kVibeMode] > 0.5f, rOs);
        fadeOs(echoMix_, pedal(kPedalEcho));
        echo_.set(sm_[kEchoTime], knob(kEchoRepeats), knob(kEchoMix), rOs);
        tunerOn_ = p[kTunerOn] > 0.5f;
        fadeB(muteGain_, tunerOn_ && p[kTunerMute] > 0.5f ? 0.0 : 1.0);

        chain_.compOs ? fadeOs(compMix_, pedal(kPedalComp)) : fadeB(compMix_, pedal(kPedalComp));
        compressor().set(knob(kCompSustain), knob(kCompLevel), knob(kCompBlend), chain_.compOs ? rOs : rB);

        // the pedals that are circuits get new matrices when a knob moves: only while they are heard
        fadeOs(tsMix_, pedal(kPedalScreamer));
        if (inUse(tsMix_)) ts_.set(knob(kTsDrive), knob(kTsTone), knob(kTsLevel), tsRunning_ ? rOs : 0);
        fadeOs(breakerMix_, pedal(kPedalBreaker));
        if (inUse(breakerMix_)) breaker_.set(knob(kBreakerGain), knob(kBreakerTone), knob(kBreakerVolume), breakerRunning_ ? rOs : 0);
        fadeOs(horseMix_, pedal(kPedalHorse));
        if (inUse(horseMix_)) horse_.set(knob(kHorseGain), knob(kHorseTreble), knob(kHorseOutput), horseRunning_ ? rOs : 0);

        glideB(springGain_, reverbShare(knob(kSpring)));
        const double send = 2.0 * knob(kSpringSend);   // 5: 1, 10: +12 dB
        glideB(springSend_, send * send);
        for (SpringReverb* s : { &spring_, &springB_ }) {
            s->setTank(static_cast<int>(p[kSpringTank] + 0.5f));
            if (first_) s->reset();
        }
        optoTrem_.set(knob(kTremSpeed), knob(kTremDepth), rB);

        const double micLevel2 = p[kMic2On] > 0.5f ? dbToGain(sm_[kMic2Level]) : 0.0;
        for (Cabinet* c : { &cab_, &cabB_ }) {
            c->setMic(0, mic_, knob(kMicPosition), knob(kMicDistance));
            c->setMic(1, mic2_, knob(kMic2Position), knob(kMic2Distance));
            c->setMix(dbToGain(sm_[kMicLevel]), knob(kMicPan), micLevel2, knob(kMic2Pan));
            c->setBody(knob(kCabBody), rB);
            if (first_) c->snapMic();
        }
        // the room gets louder with the knob, but not the whole sound
        const double room = roomGain(knob(kRoom));
        const double direct = 1.0 / std::sqrt(1.0 + room * room);
        glideB(roomLevel_, room * direct * cab_.loudness());
        glideB(roomDirect_, cab_.room() < 0 ? 1.0 : direct);

        // transpose: off at 0 semitones (then there is no delay at all)
        const int semis = static_cast<int>(std::lround(p[kPitchShift]));
        if (semis != pitchSemis_) {
            pitchSemis_ = semis;
            if (semis != 0) pitch_.setRatio(std::pow(2.0, semis / 12.0));
        }
        fadeB(pitchMix_, p[kPitchOn] > 0.5f && semis != 0 ? 1.0 : 0.0);
        glideB(pitchWet_, knob(kPitchMix));

        fadeB(doublerMix_, on(kDoublerOn));

        // guitar pickup, volume pot and cable
        const bool guitarOn = p[kGuitarOn] > 0.5f;
        fadeB(guitarMix_, guitarOn ? 1.0 : 0.0);
        const int pickup = guitarOn ? static_cast<int>(p[kGuitarPickup] + 0.5f) : 0;
        const double cableM = guitarOn ? sm_[kGuitarCable] : GuitarInput::kRefCableM;
        const double guitarVolume = guitarOn ? sm_[kGuitarVolume] / 10.0 : 1.0;
        if (guitarOn) guitar_.set(pickup, cableM, guitarVolume, GuitarInput::kRefLoad);
        // a pedal with a low input impedance hangs on the pickup, if no other one is in front of it
        const bool straight = !(p[kPitchOn] > 0.5f && semis != 0);
        const auto sourceOf = [&](int step, PedalSource& s, bool running) -> const PedalSource& {
            const PedalSource to = straight && firstBehindGuitar(step, p) ? PedalSource::guitar(pickup, cableM, guitarVolume) : PedalSource::pedal();
            if (running) s.glide(to, smoothK_);
            else s = to;
            return s;
        };
        if (inUse(wahMix_)) wah().setSource(sourceOf(kPedalWah, wahSource_, wahRunning_));
        if (inUse(fuzzMix_)) {   // a fuzz is a different one through that
            fuzz_.setSource(sourceOf(kPedalFuzz, fuzzSource_, fuzzRunning_));
            fuzz_.set(knob(kFuzzFuzz), knob(kFuzzVolume), knob(kFuzzBias), fuzzRunning_ ? rOs : 0);
        }
        fadeOs(trebleMix_, pedal(kPedalTreble));
        if (inUse(trebleMix_)) {   // and a treble booster even more
            treble_.setSource(sourceOf(kPedalTreble, trebleSource_, trebleRunning_));
            treble_.set(knob(kTrebleBoost), static_cast<int>(p[kTrebleRange] + 0.5f), trebleRunning_ ? rOs : 0);
        }
        fadeOs(radioMix_, pedal(kPedalRadio));
        if (inUse(radioMix_)) {
            radio_.setSource(sourceOf(kPedalRadio, radioSource_, radioRunning_));
            radio_.set(knob(kRadioInput), knob(kRadioLimit), knob(kRadioOutput), radioRunning_ ? rOs : 0);
        }
        fadeOs(octaveMix_, pedal(kPedalOctave));
        if (inUse(octaveMix_)) {
            octave_.setSource(sourceOf(kPedalOctave, octaveSource_, octaveRunning_));
            octave_.set(knob(kOctaveFuzz), knob(kOctaveVolume), p[kOctaveSwitch] > 0.5f, octaveRunning_ ? rOs : 0);
        }
        doubler_.setTime(p[kDoublerTime]);   // glides by itself
        takeB_.setTime(p[kDoublerTime]);
        if (first_) { doubler_.snap(); takeB_.snap(); }

        fadeB(eqMix_, on(kEqOn));
        const double eqDb[PostEq::kBands] = { sm_[kEq80], sm_[kEq250], sm_[kEq800], sm_[kEq2k5], sm_[kEq6k] };
        eq_.set(eqDb, eqRunning_ ? rB : 0);

        // delay (free time or synced to the host tempo)
        double timeMs = sm_[kDelayTime];
        static constexpr double beats[] = { 0.0, 2.0, 1.0, 0.75, 0.5, 2.0 / 3.0, 0.25 };
        const int sync = static_cast<int>(p[kDelaySync] + 0.5f);
        if (sync > 0 && sync < 7) timeMs = 60000.0 / bpm_ * beats[sync];
        while (timeMs > StereoDelay::kMaxMs) timeMs *= 0.5;   // very slow song: half the note stays on the beat
        delay_.set(timeMs, knob(kDelayFeedback), knob(kDelayMix), knob(kDelayMod), knob(kDelayTone), on(kDelayPingPong) > 0.5);
        if (first_) delay_.snap();
        fadeB(delaySend_, on(kDelayOn));

        verb_.set(knob(kVerbDecay), sm_[kVerbPredelay], knob(kVerbTone), rB);
        fadeB(verbSend_, on(kVerbOn));
        glideB(verbMix_, 1.3 * knob(kVerbMix));

        if (!circuitBusy()) {
            circuit_.setControls(circuitControls(sm_));
            if (dual_) circuitB_.setControls(circuitControlsB(sm_));
        }
        ampInA_ = dbToGain(circuitInputTrimDb(model_));
        springScale_ = circuitSpringScale(model_);
        // dual amp: blend (equal power) and stereo placement (A left, B right)
        double aL = 1.0, aR = 1.0, bL = 0.0, bR = 0.0;
        if (dual_) {
            const double b = knob(kAmpBBlend), sp = knob(kAmpBSpread);
            const double gA = std::cos(0.5 * kPi * b) * dbToGain(sm_[kAmpALevel]);
            const double gB = std::sin(0.5 * kPi * b) * dbToGain(sm_[kAmpBLevel]) * circuitOutTrim(modelB_) / circuitOutTrim(model_);
            const double angA = 0.25 * kPi * (1.0 - sp), angB = 0.25 * kPi * (1.0 + sp);
            aL = gA * std::sqrt(2.0) * std::cos(angA); aR = gA * std::sqrt(2.0) * std::sin(angA);
            bL = gB * std::sqrt(2.0) * std::cos(angB); bR = gB * std::sqrt(2.0) * std::sin(angB);
            ampInB_ = dbToGain(circuitInputTrimDb(modelB_));
            springScaleB_ = circuitSpringScale(modelB_);
        }
        glideB(dualAL_, aL); glideB(dualAR_, aR); glideB(dualBL_, bL); glideB(dualBR_, bR);
        glideB(outGain_, dbToGain(sm_[kOutput]) * 0.75 * circuitOutTrim(model_));
        settling_ = circuitBusy();   // for the whole interval
        first_ = false;
        updateSleep();
    }

    // ---- sleep ------------------------------------------------------------------
    // Without a signal (nothing comes in or the gate is closed) and once all
    // that rings has faded, the amp is frozen in its idle state after 2 s, and
    // the whole engine once the effects behind it are silent as well. The hum
    // of the idle amp is faded out before, and only if it is hardly audible.
    // The first sample with a signal wakes everything up at once, without a
    // fade: the circuits go on from their idle state, no attack gets lost.
    // Decided on the control grid, so that it does not depend on the host's
    // buffer size. A control that moves keeps the amp awake: the circuits
    // have to follow it to their new operating point
    void updateSleep() noexcept
    {
        bool moved = settling_ || fadeTarget_ != 1.0 || watched_;   // (while somebody looks into it, it stays on)
        for (int i = 0; i < static_cast<int>(kNumInputParams); ++i) {
            moved |= target_[i] != awakeParams_[i];
            awakeParams_[i] = target_[i];
        }
        if (moved) {
            wakeUp();
            if (ampOut_.target != 1.0) ampOut_.setTarget(1.0, static_cast<int>(0.020 * fs_));
            return;
        }
        if (ampAsleep_) {
            // the longest cabinet IR has 1 s
            if (!asleep_ && outQuiet_ >= sleepLen_ && delay_.empty() && verb_.empty()) {
                asleep_ = true;
                delayRunning_ = false;   // starts with the settings of that moment
            }
        } else if (silent_ < sleepLen_) {
            if (ampOut_.target != 1.0) ampOut_.snap(1.0);
        } else if (ampOut_.target == 1.0) {
            if (ampOut_.remaining == 0 && hum_ < kHumLimit) ampOut_.setTarget(0.0, static_cast<int>(0.300 * fs_));
        } else if (ampOut_.remaining == 0) {
            ampAsleep_ = true;
            outQuiet_ = 0;
            slept_ = 0;
        }
    }

    void wakeUp() noexcept
    {
        if (ampAsleep_) {   // the loudspeakers have cooled down meanwhile
            circuit_.rest(static_cast<double>(slept_) / fs_);
            if (dual_) circuitB_.rest(static_cast<double>(slept_) / fs_);
        }
        ampAsleep_ = asleep_ = false;
        silent_ = outQuiet_ = 0;
    }

    // ---- audio ------------------------------------------------------------------
    void processBlock(const float* in, float* outL, float* outR, int n) noexcept
    {
        double peakIn = 0.0;
        bool sleeping = ampAsleep_;
        int wake = n;   // first sample with a signal

        if (tunerOn_ && !tunerRunning_) { tuner_.reset(); tunerRunning_ = true; }
        else if (!tunerOn_) tunerRunning_ = false;

        // input, gate, wah and compressor if they come first (base rate)
        for (int i = 0; i < n; ++i) {
            double x = in[i];
            if (!(std::fabs(x) <= kMaxInput)) x = std::isfinite(x) ? std::copysign(kMaxInput, x) : 0.0;
            x *= inGain_.next();
            const double ax = std::fabs(x);
            if (ax > peakIn) peakIn = ax;
            if (tunerRunning_)
                tuner_.push(x);
            gateKey_[i] = gate_.detect(x);
            x *= gate_.inputGain(gateKey_[i], gateEcho_.next());
            silentIn_[i] = std::fabs(x) <= kSilence;
            if (sleeping) {   // no knob has moved for seconds: the ramps below stand still
                if (silentIn_[i]) { bufA_[i] = 0.0; continue; }
                sleeping = false;
                wake = i;
            }
            x *= inVolts_.next();   // from here on volts
            const double gm = guitarMix_.next();
            if (gm > 1e-6) {
                if (!guitarRunning_) { guitar_.reset(); guitarRunning_ = true; }
                x += gm * (guitar_.process(x) - x);
            } else {
                guitarRunning_ = false;
            }
            const double pm = pitchMix_.next(), pw = pitchWet_.next();
            if (pm > 1e-6) {
                if (!pitchRunning_) { pitch_.restart(); pitchRunning_ = true; }
                const double y = pitch_.process(x);
                x += pm * pw * (y - x);
            } else {
                pitchRunning_ = false;
                pitch_.feed(x);
            }
            if (chainIn_.remaining > 0 || chainIn_.value != 1.0) {   // rounded: a corner would ring in the wah
                const double c = chainIn_.next();
                x *= c * c * (3.0 - 2.0 * c);
            }
            for (int k = 0; k < chain_.base; ++k) {
                if (chain_.step[k] == kPedalWah) insert(wah_, wahMix_, wahRunning_, &x, 1);
                else insert(comp_, compMix_, compRunning_, &x, 1);
            }
            bufA_[i] = x;
        }
        meterIn_.take(peakIn, meterHold_);

        if (!ampAsleep_) {
            processAmp(0, n);
            processPost(outL, outR, 0, n);
            return;
        }
        slept_ += wake;
        if (wake > 0) {
            if (asleep_) {
                for (int i = 0; i < wake; ++i) { outL[i] = 0.0f; if (outR) outR[i] = 0.0f; }
            } else {
                processPost(outL, outR, 0, wake);
            }
        }
        if (wake < n) {
            wakeUp();
            ampOut_.snap(1.0);
            processAmp(wake, n - wake);
            processPost(outL, outR, wake, n - wake);
        }
    }

    // pedals and amp, n samples of bufA_ (and into bufB_) from `from` on
    void processAmp(int from, int n) noexcept
    {
        double* const bufA = bufA_ + from;
        double* const bufB = bufB_ + from;
        const bool* const gateKey = gateKey_ + from;
        const bool* const silentIn = silentIn_ + from;

        // ---- oversampled: pedals
        os1_.upsample(bufA, bufOs_, n);
        const int nOs = n * factor_;
        const bool settling = settling_;   // silent until the circuit is settled
        // real-time safe: a slice of the work with every sample. Counted per sample, the
        // sound returns at the same moment whatever the buffer size
        for (int i = 0; i < n && circuitBusy(); ++i) {
            settleCredit_ += kSettleBudgetPerSample;
            if (settleCredit_ <= 0) continue;
            settleCredit_ = (circuit_.settling() ? circuit_ : circuitB_).settleStep(settleCredit_);
            if (!circuitBusy()) {
                settleCredit_ = 0;
                circuit_.resume();   // the one that was running has been paused meanwhile
                if (dual_) circuitB_.resume();
            }
        }
        // one pedal after the other, in the order of the board
        for (int i = 0; i < nOs; ++i) postMix_[i] = boostPostMix_.next();
        for (int i = 0; i < n; ++i) echoPeak_[i] = 0.0;
        for (int k = chain_.base; k < chain_.count; ++k) runPedal(chain_.step[k], bufOs_, nOs);
        for (int i = 0; i < n; ++i) {   // level of the echoes, for the gate
            echoEnv_ = echoPeak_[i] > echoEnv_ ? echoPeak_[i] : echoEnv_ + echoEnvK_ * (echoPeak_[i] - echoEnv_);
            echoKey_[i] = echoEnv_;
        }
        double prePeak = 0.0;
        for (int i = 0; i < nOs; ++i) {
            const double x = bufOs_[i];
            prePeak = maxOf(prePeak, std::fabs(x));
            if (i % factor_ == factor_ - 1) {   // how long nothing has reached the amp
                heard_[i / factor_] = !silentIn[i / factor_] || prePeak > kPedalSilence || settling;
                if (heard_[i / factor_]) silent_ = 0;
                else if (silent_ < sleepLen_) ++silent_;
                prePeak = 0.0;
            }
            bufOs_[i] = x * ampInA_;
            if (dual_) bufOsB_[i] = x * ampInB_;
        }
        // what both amps share at the base rate: gate, spring reverb knob, tremolo
        const double echoThr = 0.25 * gate_.threshold() * inVolts_.target;
        for (int i = 0; i < n; ++i) {
            // second gate stage, behind the distortion of the preamp
            ampGate_[i] = gate_.ampGain(gateKey[i] || echoKey_[i] > echoThr);
            // the knob at 0: nobody hears the tank
            const double sg = springGain_.next(), sendGain = springSend_.next();
            springOn_[i] = sg > 1e-6 || springGain_.target > 1e-6;
            springMix_[i] = sg;
            if (springOn_[i]) {
                if (!springRunning_) startSpring();   // only ever before the first sample with springOn_
                springDrive_[i] = springIn_.next() * 2.0 * kDriverIn * sendGain;
            } else {
                springRunning_ = false;
            }
            tremolo_[i] = optoTrem_.process();   // optical tremolo (neon lamp + photo resistor)
        }

        // from here on the two amps have nothing in common: the second one runs on the
        // helper thread. A loud attack takes more than half of a small buffer's time per amp
        const bool dual = dual_;
        AmpPath a { this, &circuit_, &os1_, &os2_, &spring_, &drvA_, bufOs_, bufA, springScale_,
                    circuitSpringReturn(model_) / springScale_, n, settling };
        AmpPath b { this, &circuitB_, &os1B_, &os2B_, &springB_, &drvB_, bufOsB_, bufB, springScaleB_,
                    dual ? circuitSpringReturn(modelB_) / springScaleB_ : 1.0, n, settling };
        if (dual) helper_.post([](void* p) { runAmp(*static_cast<AmpPath*>(p)); }, &b);
        runAmp(a);
        if (dual) helper_.finish();

        // the hum of the idle amp, and its fade before the amp falls asleep
        const double g = std::fabs(outGain_.target);
        for (int i = 0; i < n; ++i) {
            hum_ = maxOf(hum_ * humDecay_, g * maxOf(std::fabs(bufA[i]), dual ? std::fabs(bufB[i]) : 0.0));
            if (heard_[i] && ampOut_.target != 1.0) ampOut_.snap(1.0);   // a note right in the fade
            const double o = ampOut_.next();
            if (o != 1.0) {
                bufA[i] *= o;
                if (dual) bufB[i] *= o;
            }
        }
    }

    // one amp, from the pedals to the speaker terminals
    struct AmpPath {
        const AmpEngine* e;
        ckt::CircuitAmp* amp;
        Oversampler *os1, *os2;
        SpringReverb* spring;
        TankDriver* driver;
        double *os, *buf;   // in: os (oversampled), out: buf (base rate)
        double springScale, springRet;
        int n;
        bool settling;
    };
    static void runAmp(const AmpPath& p) noexcept
    {
        const AmpEngine& e = *p.e;
        const int nOs = p.n * e.factor_;
        for (int i = 0; i < nOs; ++i)
            p.os[i] = p.settling ? 0.0 : p.amp->preamp(p.os[i]);
        p.os1->downsample(p.os, p.buf, p.n);

        // ---- base rate: spring reverb (mixed in like the original circuit) + tremolo
        for (int i = 0; i < p.n; ++i) {
            double a = p.buf[i] * e.ampGate_[i];
            if (e.springOn_[i]) {   // simulated 12AT7 driver into the tank
                const double wet = p.spring->processDriven(p.driver->process(a * p.springScale * e.springDrive_[i]));
                a += e.springMix_[i] * wet * p.springRet;
            }
            p.buf[i] = a * e.tremolo_[i];
        }

        // ---- oversampled section 2: recovery stage + power amp
        p.os2->upsample(p.buf, p.os, p.n);
        for (int i = 0; i < nOs; ++i)
            p.os[i] = p.settling ? 0.0 : p.amp->power(p.os[i]);
        p.os2->downsample(p.os, p.buf, p.n);
    }

    // level of the room microphones. 5: -10 dB, 10: as loud as those at the speaker
    static double roomGain(double knob) noexcept { return knob < 0.005 ? 0.0 : std::pow(knob, 1.7); }

    void startSpring() noexcept
    {
        springRunning_ = true;
        spring_.reset(); springB_.reset();
        drvA_.reset(); drvB_.reset();
        springIn_.snap(0.0);
        springIn_.setTarget(1.0, static_cast<int>(0.030 * fs_));
    }

    // cabinet and everything behind it, n samples from `from` on
    void processPost(float* outL, float* outR, int from, int n) noexcept
    {
        const bool dual = dual_;
        double peakOut = 0.0;
        // ---- base rate: cabinet/mic, EQ, delay, reverb
        if (dual != wasDual_) {   // the other take line takes over: nothing old in it
            wasDual_ = dual;
            if (dual) takeB_.reset(); else doubler_.reset();
        }
        for (int i = from; i < from + n; ++i) {
            double x = ampAsleep_ ? 0.0 : bufA_[i];
            if (ampAsleep_) bufB_[i] = 0.0;
            double l, r;
            const double dbm = doublerMix_.next();
            if (dbm <= 1e-6) doublerRunning_ = false;
            else if (!doublerRunning_) { doubler_.restart(); takeB_.snap(); doublerRunning_ = true; }
            if (dual) {
                // doubler with two amps: the second one plays the second take
                if (doublerRunning_) bufB_[i] += dbm * (takeB_.process(bufB_[i]) - bufB_[i]);
                else takeB_.feed(bufB_[i]);
                // A and B placed in the stereo field, each side through its own cabinet
                const double a = x, b = bufB_[i];
                const double ml = dualAL_.next() * a + dualBL_.next() * b;
                const double mr = dualAR_.next() * a + dualBR_.next() * b;
                double unused;
                cab_.process(ml, l, unused);
                cabB_.process(mr, unused, r);
            } else {
                cab_.process(x, l, r);
            }
            const double rm = roomLevel_.next(), dm = roomDirect_.next();
            if (rm > 1e-6) {
                if (!roomRunning_) { room_.reset(); roomRunning_ = true; }
                double rl, rr;
                room_.process(dual ? 0.5 * (cab_.toRoom() + cabB_.toRoom()) : cab_.toRoom(), rl, rr);
                l = dm * l + rm * rl;
                r = dm * r + rm * rr;
            } else {
                roomRunning_ = false;
            }
            const double eqm = eqMix_.next();
            if (eqm > 1e-6) {
                if (!eqRunning_) { eq_.reset(); eqRunning_ = true; }
                double el = l, er = r;
                eq_.process(el, er);
                l += eqm * (el - l);
                r += eqm * (er - r);
            } else {
                eqRunning_ = false;
            }

            if (doublerRunning_ && !dual) {
                double dl = l, dr = r;
                doubler_.process(dl, dr);
                l += dbm * (dl - l);
                r += dbm * (dr - r);
            } else if (!dual) {
                doubler_.feed(l, r);
            }

            const double ds = delaySend_.next();
            if (ds > 0.0 || !delay_.empty()) {
                if (!delayRunning_) { delay_.snap(); delayRunning_ = true; }
                double dl, dr;
                delay_.process(l * ds, r * ds, dl, dr);
                l += dl - l * ds;   // delay_ returns send + echoes: keep the dry path untouched
                r += dr - r * ds;
            } else {
                delayRunning_ = false;
            }

            const double vs = verbSend_.next(), vm = verbMix_.next();
            if (vs > 0.0 || !verb_.empty()) {
                double wl, wr;
                verb_.process(l * vs, r * vs, wl, wr);
                l += vm * wl;
                r += vm * wr;
            }

            const double g = outGain_.next() * smoothstep(fade_.next()) * smoothstep(muteGain_.next());
            l = safetyClip(l * g);
            r = safetyClip(r * g);
            const double a = std::fabs(l) > std::fabs(r) ? std::fabs(l) : std::fabs(r);
            if (a > peakOut) peakOut = a;
            if (a > 1e-6) outQuiet_ = 0;
            else if (outQuiet_ < sleepLen_) ++outQuiet_;
            if (!std::isfinite(l + r)) { failed_ = true; l = r = 0.0; }
            outL[i] = static_cast<float>(l);
            if (outR) outR[i] = static_cast<float>(r);
            else outL[i] = static_cast<float>(0.5 * (l + r));
        }

        meterOut_.take(peakOut, meterHold_);
    }

    double fs_ = 48000.0, fsOs_ = 192000.0, bpm_ = 120.0;
    int factor_ = 4, quality_ = 0;
    bool first_ = true, prepared_ = false;
    static constexpr double kFullTravel = 0.080;   // s, the fastest a control goes from end to end
    static constexpr double kSoftStart = 0.0625;   // of the full speed, more in each control interval
    double speed_[kNumInputParams] {};
    double smoothK_ = 0.1, maxMove_ = 0.011, meterDecay_ = 0.99;
    int meterHold_ = 0;
    int fadeLen_ = 256;
    int grid_ = 0;                 // position in the control interval
    int settleCredit_ = 0;         // work saved up for the settling (see processBlock)
    bool settling_ = false, failed_ = false, useHelper_ = true;
    double switch_[3] = { 1.0, 0.0, 0.0 }, filter_[2] = { 2.0, 3.0 };

    SharedParams shared_;          // written by any thread
    AmpParams target_;             // the audio thread's copy of the current control interval
    AmpParams given_;              // as they came, before useNewScales()
    double sm_[kNumInputParams] {};

    int model_ = -1, cab_type_ = -1, mic_ = 0, mic2_ = 1, verbType_ = -1;
    ckt::CircuitAmp circuit_;
    ckt::CircuitControls circuitCc_ {};
    // dual amp (second circuit amp, its own oversamplers, spring and cabinet side)
    ckt::CircuitAmp circuitB_;
    ckt::CircuitControls circuitCcB_ {};
    int modelB_ = -1;
    bool dual_ = false;
    double ampInA_ = 1.0, ampInB_ = 1.0;   // sensitivity of the amps, see circuitInputTrimDb()
    double springScaleB_ = 0.05;
    Oversampler os1B_, os2B_;
    SpringReverb springB_;
    Cabinet cabB_;
    RoomMics room_;                // one for both amps
    Ramp roomLevel_, roomDirect_;
    int roomSize_ = kRoomMedium;
    bool cabs131_ = false;
    bool roomRunning_ = false;
    Ramp dualAL_, dualAR_, dualBL_, dualBR_;
    // transpose, doubler
    PitchShifter pitch_;
    Doubler doubler_;
    TakeDelay takeB_;
    Ramp pitchMix_, pitchWet_, doublerMix_;
    int pitchSemis_ = 0;
    bool pitchRunning_ = false, doublerRunning_ = false, wasDual_ = false;
    static constexpr double kSwitchFade = 0.010;   // s
    GuitarInput guitar_;
    Ramp guitarMix_;
    PedalSource wahSource_, fuzzSource_, trebleSource_, radioSource_, octaveSource_;
    bool guitarRunning_ = false;
    double springScale_ = 0.05;

    Oversampler os1_, os2_;
    Chain chain_ = chainFor(AmpParams());
    Ramp chainIn_;
    OptoCompressor comp_, compOs_;
    TubeScreamer ts_;
    SoftBreaker breaker_;
    PureBoost boostPre_, boostPost_;
    GoldenBlend horse_;
    Wah wah_, wahOs_;
    Fuzz fuzz_;
    Vibe vibe_;
    BucketEcho echo_;
    TrebleBooster treble_;
    RadioBooster radio_;
    OctaveFuzz octave_;
    Tuner tuner_;
    SpringReverb spring_;
    Cabinet cab_;
    PostEq eq_;
    StereoDelay delay_;
    StudioReverb verb_;

    Ramp inGain_, inVolts_, compMix_, boostPreMix_, boostPostMix_, tsMix_, breakerMix_, octaveMix_, horseMix_;
    Ramp springGain_, springSend_, delaySend_, verbSend_, verbMix_, outGain_, fade_;
    Ramp wahMix_, fuzzMix_, vibeMix_, echoMix_, trebleMix_, radioMix_, muteGain_, eqMix_;
    double fadeTarget_ = 1.0, boostFat_ = 0.0;
    bool boostPreRunning_ = false, boostPostRunning_ = false, breakerRunning_ = false, octaveRunning_ = false;
    bool tsRunning_ = false, horseRunning_ = false, compRunning_ = false, eqRunning_ = false;
    bool wahRunning_ = false, fuzzRunning_ = false, vibeRunning_ = false, echoRunning_ = false, tunerRunning_ = false, tunerOn_ = false;
    bool trebleRunning_ = false, radioRunning_ = false;
    NoiseGate gate_;
    Ramp gateEcho_;
    double echoEnv_ = 0.0, echoEnvK_ = 0.001;
    bool gateKey_[kBlock] {};
    double echoKey_[kBlock] {}, echoPeak_[kBlock] {};
    // reverb driver stages and the optical tremolo
    TankDriver drvA_, drvB_;
    ckt::OptoTremolo optoTrem_;
    static constexpr double kDriverIn = 10.0;   // send level (as in 4.x) -> grid volts
    // stands at a peak for a moment before it falls: a window that is slow to look at it still sees how loud it was
    struct Meter {
        double level = 0.0;
        int holds = 0;
        void take(double peak, int hold) noexcept { if (peak >= level) { level = peak; holds = hold; } }
        void fall(double decay) noexcept { if (holds > 0) --holds; else level *= decay; }
    };
    Meter meterIn_, meterOut_;

    // effects that are off and have rung out are not computed
    bool springRunning_ = false, delayRunning_ = false;
    Ramp springIn_;                // the drive is faded in when the tank starts
    // sleep: see updateSleep()
    static constexpr double kSleepAfter = 2.0;       // s of silence
    static constexpr double kSilence = 2.5e-7;       // input, 1 = 0 dBFS: dither of a 24 bit track
    static constexpr double kPedalSilence = 1e-6;    // V, behind the pedals
    static constexpr double kHumLimit = 2.5e-4;      // -72 dBFS: louder hum is part of the sound
    AmpParams awakeParams_;
    int sleepLen_ = 96000, silent_ = 0, outQuiet_ = 0;
    long long slept_ = 0;   // samples since the amp is asleep
    double hum_ = 0.0, humDecay_ = 0.999;
    bool ampAsleep_ = false, asleep_ = false;
    ckt::AmpProbe* probe_ = nullptr;
    bool watched_ = false;
    Ramp ampOut_;
    bool silentIn_[kBlock] {}, heard_[kBlock] {};

    // the same for both amps of Dual Amp, see runAmp()
    double ampGate_[kBlock] {}, springMix_[kBlock] {}, springDrive_[kBlock] {}, tremolo_[kBlock] {};
    bool springOn_[kBlock] {};

    double bufA_[kBlock] {};
    double bufOs_[kBlock * kMaxFactor] {};
    double postMix_[kBlock * kMaxFactor] {};   // crossfade of the boost at its own place
    double bufB_[kBlock] {};
    double bufOsB_[kBlock * kMaxFactor] {};
    Helper helper_;   // last: stopped before anything it works on goes
};

} // namespace bf
