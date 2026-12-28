// Bluesglow – zero-latency IIR oversampler
//
// Linear-phase FIR oversamplers add tens of samples of latency. For a guitar
// amp that is played live this is undesirable, so we use minimum-phase IIR
// anti-imaging / anti-aliasing filters instead and report 0 samples latency.
//
// v3: 10th order elliptic filters (0.1 dB ripple, 100 dB stopband) replace the
// 8th order Butterworth filters of v1/v2. Passband up to 0.42 x the base rate
// (20 kHz at 48 kHz), full attenuation from 0.58 x the base rate: everything
// that could fold back into the audible range is suppressed by >= 100 dB
// instead of 12..40 dB. The designs only depend on the factor (normalised
// frequencies), so they work for any base sample rate.
#pragma once

#include "Filters.hpp"

namespace bf {

class Oversampler {
public:
    static constexpr int kSections = 5;
    static constexpr int kMaxFactor = 8;

    void prepare(double /*baseRate*/, int factor) noexcept
    {
        factor_ = factor >= 8 ? 8 : (factor >= 4 ? 4 : (factor >= 2 ? 2 : 1));
        if (factor_ > 1) {
            const int t = factor_ == 2 ? 0 : (factor_ == 4 ? 1 : 2);
            for (int i = 0; i < kSections; ++i) {
                const double* c = kSos[t][i];
                for (Biquad* b : { &up_[i], &down_[i] }) {
                    b->b0 = c[0]; b->b1 = c[1]; b->b2 = c[2]; b->a1 = c[3]; b->a2 = c[4];
                }
            }
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : up_) b.reset();
        for (auto& b : down_) b.reset();
    }

    int factor() const noexcept { return factor_; }

    // in: n samples, out: n * factor samples
    void upsample(const double* in, double* out, int n) noexcept
    {
        if (factor_ == 1) {
            for (int i = 0; i < n; ++i) out[i] = in[i];
            return;
        }
        const double g = static_cast<double>(factor_);
        for (int i = 0; i < n; ++i) {
            for (int k = 0; k < factor_; ++k) {
                double x = (k == 0) ? in[i] * g : 0.0;
                for (auto& b : up_) x = b.process(x);
                out[i * factor_ + k] = x;
            }
        }
    }

    // in: n * factor samples, out: n samples
    void downsample(const double* in, double* out, int n) noexcept
    {
        if (factor_ == 1) {
            for (int i = 0; i < n; ++i) out[i] = in[i];
            return;
        }
        for (int i = 0; i < n; ++i) {
            double y = 0.0;
            for (int k = 0; k < factor_; ++k) {
                double x = in[i * factor_ + k];
                for (auto& b : down_) x = b.process(x);
                y = x;
            }
            out[i] = y;
        }
    }

private:
    // scipy.signal.ellip(10, 0.1, 100, 0.84 / factor, output='sos'): b0 b1 b2 a1 a2
    static constexpr double kSos[3][kSections][5] = {
    // factor 2
    {
        { 0.0016126181773463445, 0.0030139521362431022, 0.0016126181773463445, -1.1670194128058478, 0.3814009447485911 },
        { 1, 1.1651690890352882, 1, -0.95921386729654823, 0.52413021524381875 },
        { 1, 0.551687765956695, 0.99999999999999989, -0.71068641530465648, 0.7018247513422875 },
        { 1, 0.21557211480180843, 1, -0.53615226178376107, 0.84518917569934227 },
        { 1, 0.076460774831958608, 1, -0.45963240922362392, 0.95209857542565901 },
    },
    // factor 4
    {
        { 0.00010072401550586622, 0.00014178741149807058, 0.00010072401550586622, -1.5984920030126748, 0.65176128359257579 },
        { 1, -0.30062876837704899, 1.0000000000000002, -1.5751064323853188, 0.72119544150792847 },
        { 1, -0.97785554025331101, 0.99999999999999989, -1.5472592717507951, 0.81649488834312511 },
        { 1, -1.2208794191698229, 1.0000000000000002, -1.5335596467590593, 0.9014339734757244 },
        { 1, -1.3049303613171124, 1.0000000000000004, -1.5454480425853641, 0.96918788070743211 },
    },
    // factor 8
    {
        { 2.3457381865391077e-05, 7.1513367554558901e-06, 2.3457381865391083e-05, -1.797985823548151, 0.81196875522375378 },
        { 1, -1.4054911263176413, 1.0000000000000002, -1.8111369235339365, 0.84947953302761103 },
        { 1, -1.6998555644767066, 0.99999999999999978, -1.8304493357258935, 0.90103669850505175 },
        { 1, -1.7836871577373485, 1, -1.8508905431675895, 0.94701969586377155 },
        { 1, -1.8105932417037811, 1, -1.8736526538327698, 0.98356069985169847 },
    },

    };

    int factor_ = 1;
    Biquad up_[kSections];
    Biquad down_[kSections];
};

} // namespace bf
