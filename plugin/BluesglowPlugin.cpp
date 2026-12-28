// Bluesglow – vintage American combo amps + pedals
// DPF wrapper: builds CLAP, LV2 and VST3 from the same code.
#include "DistrhoPlugin.hpp"

#include "AmpEngine.hpp"
#include "ImpulseResponse.hpp"
#include "InsideLink.hpp"
#include "Presets.hpp"

#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>

#if defined(__SSE__) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

START_NAMESPACE_DISTRHO

// Flush denormals to zero while processing (avoids CPU spikes in reverb tails)
struct ScopedNoDenormals {
#if defined(__SSE__) || defined(__x86_64__)
    unsigned int old;
    ScopedNoDenormals() noexcept : old(_mm_getcsr()) { _mm_setcsr(old | 0x8040); }
    ~ScopedNoDenormals() noexcept { _mm_setcsr(old); }
#elif defined(__aarch64__)
    uint64_t old;
    ScopedNoDenormals() noexcept
    {
        asm volatile("mrs %0, fpcr" : "=r"(old));
        const uint64_t v = old | (1ULL << 24);
        asm volatile("msr fpcr, %0" : : "r"(v));
    }
    ~ScopedNoDenormals() noexcept { asm volatile("msr fpcr, %0" : : "r"(old)); }
#endif
};

class BluesglowPlugin : public Plugin {
public:
    BluesglowPlugin()
        : Plugin(bf::kNumParams, bf::kNumPresets, 3)
    {
        for (int i = bf::kNumInputParams; i < static_cast<int>(bf::kNumParams); ++i) setMeter(i, bf::kParamInfo[i].def);
        setMeter(bf::kMeterInside, static_cast<float>(inside_.number()));
        engine_.setProbe(inside_.probe());
        engine_.prepare(getSampleRate());
    }

protected:
    const char* getLabel() const override { return "Bluesglow"; }
    const char* getDescription() const override
    {
        return "Eight tube amps from 1957 to 2006, American, British and boutique, calculated part by part, with twelve "
               "pedals (wah, compressor, fuzzes, overdrives, boosters, vibe, analogue echo), spring reverb, tremolo, "
               "cabinets and microphones or your own IR, delay, studio reverb, EQ and tuner. Zero latency.";
    }
    const char* getMaker() const override { return "timv2903"; }
    const char* getHomePage() const override { return "https://github.com/timv2903/bluesglow"; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(BLUESGLOW_VERSION_MAJOR, BLUESGLOW_VERSION_MINOR, BLUESGLOW_VERSION_PATCH); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override
    {
        port.groupId = input ? kPortGroupMono : kPortGroupStereo;
        Plugin::initAudioPort(input, index, port);
    }

    void initParameter(uint32_t index, Parameter& p) override
    {
        if (index >= bf::kNumParams)
            return;
        const bf::ParamInfo& info = bf::kParamInfo[index];
        p.name = info.name;
        p.symbol = info.symbol;
        p.shortName = info.shortName;
        p.unit = info.unit;
        p.ranges.min = info.min;
        p.ranges.max = info.max;
        p.ranges.def = info.def;

        switch (info.type) {
        case bf::PType::Knob:
        case bf::PType::Value:
            p.hints = kParameterIsAutomatable;
            if (index == bf::kPitchShift || bf::isOrderParam(static_cast<int>(index))) p.hints |= kParameterIsInteger;   // whole semitones, places
            break;
        case bf::PType::Toggle:
            p.hints = kParameterIsAutomatable | kParameterIsBoolean | kParameterIsInteger;
            break;
        case bf::PType::Enum: {
            p.hints = kParameterIsAutomatable | kParameterIsInteger;
            ParameterEnumerationValue* v = new ParameterEnumerationValue[info.numLabels];
            for (int i = 0; i < info.numLabels; ++i)
                v[i] = ParameterEnumerationValue(static_cast<float>(i), info.labels[i]);
            p.enumValues.count = static_cast<uint8_t>(info.numLabels);
            p.enumValues.restrictedMode = true;
            p.enumValues.values = v;
            break;
        }
        case bf::PType::Meter:
            p.hints = kParameterIsOutput;
            if (index == bf::kMeterInside) p.hints |= kParameterIsInteger | kParameterIsHidden;
            break;
        }
        if (bf::isLegacyParam(static_cast<int>(index)))
            p.hints = (p.hints & ~kParameterIsAutomatable) | kParameterIsHidden;
    }

    float getParameterValue(uint32_t index) const override
    {
        if (index < bf::kNumInputParams)
            return engine_.param(static_cast<int>(index));
        if (index < bf::kNumParams)
            return meters_[index - bf::kNumInputParams].load(std::memory_order_relaxed);
        return 0.0f;
    }

    void setParameterValue(uint32_t index, float value) override
    {
        if (index >= bf::kNumInputParams || !std::isfinite(value))
            return;
        const bf::ParamInfo& info = bf::kParamInfo[index];
        if (value < info.min) value = info.min;
        if (value > info.max) value = info.max;
        engine_.setParam(static_cast<int>(index), value);
    }

    void initProgramName(uint32_t index, String& name) override
    {
        if (index < static_cast<uint32_t>(bf::kNumPresets))
            name = bf::kPresets[index].name;
    }

    void loadProgram(uint32_t index) override
    {
        if (index >= static_cast<uint32_t>(bf::kNumPresets))
            return;
        bf::AmpParams p;
        p[bf::kInterface] = engine_.param(bf::kInterface);
        bf::applyPreset(p, static_cast<int>(index));
        for (int i = 0; i < static_cast<int>(bf::kNumInputParams); ++i)
            if (!bf::isGlobalParam(i)) engine_.setParam(i, p[i]);
        presetNamed_.store(false);   // may be the audio thread: no string work here
    }

    // ---- state: path of the user cabinet IR; name of the preset and A/B slots of the GUI -------------
    void initState(uint32_t index, State& state) override
    {
        if (index == 1) {
            // "factory/<name>" or "user/<name>": the GUI finds its preset again
            // when it is opened or the project is loaded
            state.key = "preset";
            state.label = "Preset Name";
            state.defaultValue = "";
            return;
        }
        if (index == 2) {
            state.key = "compare";   // see CompareSlots.hpp
            state.label = "A/B Compare";
            state.defaultValue = "";
            return;
        }
        if (index != 0)
            return;
        state.key = "ir_file";
        state.label = "Cabinet IR File";
        state.defaultValue = "";
        state.hints = kStateIsFilenamePath;
        state.description = "WAV impulse response used by the \"User IR\" cabinet";
    }

    String getState(const char* key) const override
    {
        if (std::strcmp(key, "preset") == 0) {
            std::lock_guard<std::mutex> lock(presetMutex_);
            return presetNamed_.load() ? String(presetName_.c_str()) : String();
        }
        if (std::strcmp(key, "compare") == 0) {
            std::lock_guard<std::mutex> lock(presetMutex_);
            return String(compare_.c_str());
        }
        if (std::strcmp(key, "ir_file") != 0)
            return String();
        std::lock_guard<std::mutex> lock(irMutex_);
        return String(irPath_.c_str());
    }

    // called from a non-realtime thread (host main thread or LV2 worker)
    void setState(const char* key, const char* value) override
    {
        if (std::strcmp(key, "preset") == 0) {
            std::lock_guard<std::mutex> lock(presetMutex_);
            presetName_ = value != nullptr ? value : "";
            presetNamed_.store(true);
            return;
        }
        if (std::strcmp(key, "compare") == 0) {
            std::lock_guard<std::mutex> lock(presetMutex_);
            compare_ = value != nullptr ? value : "";
            return;
        }
        if (std::strcmp(key, "ir_file") != 0)
            return;
        std::lock_guard<std::mutex> lock(irMutex_);
        irPath_ = value != nullptr ? value : "";
        irRaw_.clear();
        irRate_ = 0.0;
        int status = 0;
        if (!irPath_.empty()) {
            std::string err;
            status = bf::readWav(irPath_.c_str(), irRaw_, irRate_, err) ? 1 : 2;
            if (status == 2) {
                d_stderr("Bluesglow: cannot load IR \"%s\": %s", irPath_.c_str(), err.c_str());
                irRaw_.clear();
            }
        }
        status = installIr(getSampleRate()) ? status : (irPath_.empty() ? 0 : 2);
        irStatus_.store(status);
    }

    void activate() override
    {
        engine_.prepare(getSampleRate());
        std::lock_guard<std::mutex> lock(irMutex_);
        installIr(getSampleRate());
    }

    void sampleRateChanged(double newSampleRate) override
    {
        engine_.prepare(newSampleRate);
        std::lock_guard<std::mutex> lock(irMutex_);
        installIr(newSampleRate);
    }

    void run(const float** inputs, float** outputs, uint32_t frames) override
    {
        const ScopedNoDenormals noDenormals;
        const TimePosition& tp = getTimePosition();
        if (tp.bbt.valid)
            engine_.setTempo(tp.bbt.beatsPerMinute);
        engine_.process(inputs[0], outputs[0], outputs[1], static_cast<int>(frames));
        setMeter(bf::kMeterIn, engine_.inputLevelDb());
        setMeter(bf::kMeterOut, engine_.outputLevelDb());
        setMeter(bf::kMeterComp, engine_.compressionDb());
        setMeter(bf::kMeterRadio, engine_.radioLimitingDb());
        setMeter(bf::kMeterTuner, engine_.tunerFrequency());
        setMeter(bf::kMeterIr, static_cast<float>(irStatus_.load()));
        setMeter(bf::kMeterNoise, engine_.inputNoiseDb());
        setMeter(bf::kMeterGate, engine_.gateOpen() ? 1.0f : 0.0f);
        setMeter(bf::kMeterTubes, engine_.tubeCurrentMa());
    }

private:
    void setMeter(int id, float value) noexcept { meters_[id - bf::kNumInputParams].store(value, std::memory_order_relaxed); }

    // (re)build the IR for the engine's sample rate; irMutex_ must be held. false if unusable.
    bool installIr(double fs)
    {
        if (irRaw_.empty()) {
            engine_.setUserIr(nullptr, 0);
            return false;
        }
        const std::vector<float> h = bf::prepareIr(irRaw_, irRate_, fs);
        engine_.setUserIr(h.empty() ? nullptr : h.data(), static_cast<int>(h.size()));
        return !h.empty();
    }

    mutable std::mutex irMutex_;
    std::string irPath_;
    std::vector<float> irRaw_;
    double irRate_ = 0.0;
    std::atomic<int> irStatus_ { 0 };

    mutable std::mutex presetMutex_;
    std::string presetName_, compare_;
    std::atomic<bool> presetNamed_ { false };

    bf::InsideLink inside_;   // the window looks at the running amp through it
    std::atomic<float> meters_[bf::kNumParams - bf::kNumInputParams];   // written by the audio thread, read by the host
    bf::AmpEngine engine_;   // holds the settings as well

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BluesglowPlugin)
};

Plugin* createPlugin()
{
    return new BluesglowPlugin();
}

END_NAMESPACE_DISTRHO
