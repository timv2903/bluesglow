// Bluesglow – user cabinet impulse responses
//
//  * readWav():     16/24/32 bit PCM and 32/64 bit float WAV files (mono or
//                   multichannel, the first channel is used)
//  * prepareIr():   resamples to the engine rate (windowed sinc), removes
//                   leading silence, shortens to at most 1 s (kIrMaxSeconds) with a soft
//                   fade-out and matches the loudness of the built-in cabinets
// The convolver itself is in IrConvolver.hpp.
//
// All of them allocate: never call them on the audio thread.
#pragma once

#include "Cabinet.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace bf {

// ---------------------------------------------------------------------------
// fopen() for UTF-8 paths (Windows needs the wide-character API for non-ASCII names)
inline std::FILE* openUtf8(const char* path)
{
#ifdef _WIN32
    std::wstring w;
    const unsigned char* s = reinterpret_cast<const unsigned char*>(path);
    while (*s) {
        uint32_t cp = *s++;
        int extra = 0;
        if (cp >= 0xF0) { cp &= 0x07; extra = 3; }
        else if (cp >= 0xE0) { cp &= 0x0F; extra = 2; }
        else if (cp >= 0xC0) { cp &= 0x1F; extra = 1; }
        for (int i = 0; i < extra && (*s & 0xC0) == 0x80; ++i)
            cp = (cp << 6) | (*s++ & 0x3F);
        if (cp >= 0x10000) {
            cp -= 0x10000;
            w.push_back(static_cast<wchar_t>(0xD800 + (cp >> 10)));
            w.push_back(static_cast<wchar_t>(0xDC00 + (cp & 0x3FF)));
        } else {
            w.push_back(static_cast<wchar_t>(cp));
        }
    }
    return _wfopen(w.c_str(), L"rb");
#else
    return std::fopen(path, "rb");
#endif
}

// samples beyond this only come from damaged files; they would overflow in the resampler
static constexpr float kIrAbsurd = 1e6f;

// ---------------------------------------------------------------------------
// returns false and sets `error` if the file cannot be used
inline bool readWav(const char* path, std::vector<float>& out, double& rate, std::string& error)
{
    out.clear();
    rate = 0.0;
    std::FILE* f = openUtf8(path);
    if (!f) { error = "cannot open file"; return false; }

    std::vector<unsigned char> data;
    {
        unsigned char buf[65536];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
            data.insert(data.end(), buf, buf + n);
            if (data.size() > 64u * 1024u * 1024u) break;   // no IR is that large
        }
        std::fclose(f);
    }
    auto u16 = [&](size_t o) { return static_cast<uint32_t>(data[o] | (data[o + 1] << 8)); };
    auto u32 = [&](size_t o) { return static_cast<uint32_t>(data[o] | (data[o + 1] << 8) | (data[o + 2] << 16))
                                      | (static_cast<uint32_t>(data[o + 3]) << 24); };

    if (data.size() < 12 || std::string(data.begin(), data.begin() + 4) != "RIFF"
        || std::string(data.begin() + 8, data.begin() + 12) != "WAVE") {
        error = "not a WAV file";
        return false;
    }
    uint32_t format = 0, channels = 0, srate = 0, bits = 0;
    size_t dataPos = 0, dataLen = 0;
    size_t pos = 12;
    while (pos + 8 <= data.size()) {
        const std::string id(data.begin() + pos, data.begin() + pos + 4);
        const size_t len = u32(pos + 4);
        const size_t body = pos + 8;
        const size_t avail = data.size() - body;
        if (id == "fmt " && len >= 16 && avail >= 16) {
            format = u16(body);
            channels = u16(body + 2);
            srate = u32(body + 4);
            bits = u16(body + 14);
            if (format == 0xFFFE && len >= 26 && avail >= 26)   // WAVE_FORMAT_EXTENSIBLE
                format = u16(body + 24);
        } else if (id == "data") {
            dataPos = body;
            dataLen = len < avail ? len : avail;
            break;
        }
        pos = body + len + (len & 1);
    }
    if (dataPos == 0 || channels == 0 || srate < 8000 || srate > 768000) {
        error = "unsupported or damaged";
        return false;
    }
    const bool isFloat = format == 3;
    if (!((format == 1 && (bits == 16 || bits == 24 || bits == 32)) || (isFloat && (bits == 32 || bits == 64)))) {
        error = "only 16/24/32 bit PCM or float";
        return false;
    }
    const size_t bytes = bits / 8;
    const size_t frame = bytes * channels;
    size_t frames = dataLen / frame;
    if (frames > srate) frames = srate;   // the first second is more than enough
    if (frames < 2) { error = "the file contains no audio"; return false; }

    out.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        const size_t o = dataPos + i * frame;   // first channel
        double v = 0.0;
        if (isFloat) {
            if (bits == 32) {
                const uint32_t u = u32(o);
                float x;
                std::memcpy(&x, &u, 4);
                v = x;
            } else {
                const uint64_t u = static_cast<uint64_t>(u32(o)) | (static_cast<uint64_t>(u32(o + 4)) << 32);
                double x;
                std::memcpy(&x, &u, 8);
                v = x;
            }
        } else if (bits == 16) {
            v = static_cast<int16_t>(u16(o)) / 32768.0;
        } else if (bits == 24) {
            int32_t x = static_cast<int32_t>(data[o] | (data[o + 1] << 8) | (data[o + 2] << 16));
            if (x & 0x800000) x -= 0x1000000;
            v = x / 8388608.0;
        } else {
            v = static_cast<int32_t>(u32(o)) / 2147483648.0;
        }
        out[i] = std::fabs(v) < kIrAbsurd ? static_cast<float>(v) : 0.0f;
    }
    rate = srate;
    return true;
}

// ---------------------------------------------------------------------------
// windowed-sinc resampling, at most maxOut output samples
inline std::vector<float> resampleIr(const std::vector<float>& in, double inRate, double outRate, int maxOut)
{
    std::vector<float> out;
    if (in.empty() || inRate <= 0.0 || outRate <= 0.0)
        return out;
    const double ratio = outRate / inRate;
    size_t n = static_cast<size_t>(std::ceil(in.size() * ratio));
    if (n > static_cast<size_t>(maxOut)) n = static_cast<size_t>(maxOut);
    out.resize(n);
    if (std::fabs(ratio - 1.0) < 1e-9) {
        for (size_t i = 0; i < n; ++i) out[i] = in[i];
        return out;
    }
    const double fc = 0.5 * (ratio < 1.0 ? ratio : 1.0) * 0.96;   // cycles per input sample
    const double zeros = 24.0;
    const double half = zeros / (2.0 * fc);                      // kernel half width in input samples
    const long last = static_cast<long>(in.size()) - 1;
    for (size_t j = 0; j < n; ++j) {
        const double t = j / ratio;
        long k0 = static_cast<long>(std::ceil(t - half));
        long k1 = static_cast<long>(std::floor(t + half));
        if (k0 < 0) k0 = 0;
        if (k1 > last) k1 = last;
        double acc = 0.0;
        for (long k = k0; k <= k1; ++k) {
            const double u = t - k;
            const double x = 2.0 * fc * u;
            const double sinc = std::fabs(x) < 1e-9 ? 1.0 : std::sin(kPi * x) / (kPi * x);
            const double r = u / half;   // -1 .. 1
            // Blackman window
            const double w = 0.42 + 0.5 * std::cos(kPi * r) + 0.08 * std::cos(2.0 * kPi * r);
            acc += in[static_cast<size_t>(k)] * 2.0 * fc * sinc * w;
        }
        out[j] = static_cast<float>(acc);
    }
    return out;
}

// Energy an impulse response is scaled to: the mean of the first six cabinets with a close dynamic microphone
// and BODY at its end, so that an own response is as loud as the cabinets here
inline double referenceCabEnergy(double fs) { return 10340.0 / fs; }

// raw IR (any rate) -> IR ready for the convolver at `fs`; empty on failure
inline std::vector<float> prepareIr(const std::vector<float>& raw, double rawRate, double fs)
{
    std::vector<float> clean(raw);
    for (float& v : clean)
        if (!(std::fabs(v) < kIrAbsurd)) v = 0.0f;   // also not a number
    std::vector<float> h = resampleIr(clean, rawRate, fs, irMaxTaps(fs) + 4096);
    if (h.empty())
        return h;
    // remove leading silence; keep a few samples before the onset (more after resampling,
    // so the band-limited pre-ringing of the resampler stays intact)
    float peak = 0.0f;
    for (float v : h) peak = std::fmax(peak, std::fabs(v));
    if (!(peak > 1e-9f))
        return {};
    size_t onset = 0;
    while (onset < h.size() && std::fabs(h[onset]) < 0.01f * peak) ++onset;
    const size_t keep = std::fabs(rawRate - fs) < 0.5 ? 2 : 32;
    onset = onset > keep ? onset - keep : 0;
    h.erase(h.begin(), h.begin() + static_cast<long>(onset));
    if (h.size() > static_cast<size_t>(irMaxTaps(fs)))
        h.resize(static_cast<size_t>(irMaxTaps(fs)));
    // soft fade-out over the last 15 %
    const size_t n = h.size();
    const size_t fadeLen = n / 7 > 1 ? n / 7 : 1;
    for (size_t i = 0; i < fadeLen; ++i) {
        const double x = static_cast<double>(i + 1) / fadeLen;   // 0..1 towards the end
        h[n - fadeLen + i] *= static_cast<float>(0.5 + 0.5 * std::cos(kPi * x));
    }
    double e = 0.0;
    for (float v : h) e += static_cast<double>(v) * v;
    if (!(e > 1e-18))
        return {};
    const double g = std::sqrt(referenceCabEnergy(fs) / e);
    for (float& v : h) v = static_cast<float>(v * g);
    return h;
}

// can the plugin use this file? Reads all of it by the same rules, for the message in the interface
inline bool checkIr(const char* path, double fs, std::string& error)
{
    std::vector<float> raw;
    double rate = 0.0;
    if (!readWav(path, raw, rate, error))
        return false;
    if (prepareIr(raw, rate, fs > 0.0 ? fs : 48000.0).empty()) { error = "the file contains only silence"; return false; }
    return true;
}

} // namespace bf
