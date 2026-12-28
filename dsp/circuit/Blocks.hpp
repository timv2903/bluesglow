// Bluesglow – circuit simulation: the building blocks of the amplifiers
//
// Every block is one nodal DK system (Netlist + DKBlock + tube device). Stages
// that act on each other are solved together in one block (6.1): the whole
// preamp up to the mixer or master, both overdrive stages. The amp is only cut
// where the coupling is weak and almost one-directional (a high impedance grid
// after a voltage divider). At such a cut the driving block delivers the
// open-circuit voltage, and the driven block sees it through the source
// impedance of the cut, so loading, grid current and Miller capacitance
// still act on the right impedance. Feedback paths that span blocks (the speaker feedback to the
// phase inverter, cathode voltage of a cathode-biased power stage, B+ from
// the power supply) are passed with one sample of delay, which is
// negligible at the oversampled rate.
//
// Port current directions: a port (a, b) carries the device current from a
// to b, so a tube plate port is (plate, cathode).
#pragma once

#include "AmpProbe.hpp"
#include "DKBlock.hpp"
#include "Netlist.hpp"
#include "Speaker.hpp"
#include "Transformer.hpp"
#include "Tubes.hpp"

#include <cmath>

namespace bf {
namespace ckt {

// Newton tolerance (volts at the ports). The remaining error after the last
// step is second order in it: 1e-3 V keeps the output error below -160 dB
// (measured against 1e-8 V on all four amps).
#ifndef BF_NEWTON_TOL
#define BF_NEWTON_TOL 1e-3
#endif
constexpr double kNewtonTol = BF_NEWTON_TOL;
constexpr int kPredictor = 1;   // linear extrapolation of the port voltages

// the bright switch as a resistor in series with the bright cap: 0 = open,
// 1 = closed. In between (while switching over) it runs through the range where
// it matters next to a capacitor of 100 - 500 pF
inline double brightR(double on) noexcept
{
    if (on <= 0.0) return 1e9;
    return on >= 1.0 ? 1.0 : std::pow(10.0, 7.5 - 4.0 * on);
}

// relative change test used to avoid needless recompiles
inline bool changed(double a, double b) noexcept { return std::fabs(a - b) > 1e-4 * (std::fabs(a) + std::fabs(b)) + 1e-9; }

// ---------------------------------------------------------------------------
// tube devices

// NT triodes (ports 2t: plate-cathode, 2t+1: grid-cathode), then ND control
// grid diodes of power tubes (one port each: grid-cathode)
template <int NT, int ND>
struct TubeDevice {
    static constexpr int P = 2 * NT + ND;
    const TriodeLut* tri[NT > 0 ? NT : 1] = {};
    double gain[NT > 0 ? NT : 1] = {};   // of the plate current, less with age
    const PentodeLut* pen = nullptr;
    double gridScale = 1.0;

    // Jacobian structure: 2x2 blocks per triode (the grid current depends on
    // Vgk only), diagonal for the grid diodes
    static constexpr bool nz(int k, int b) noexcept
    {
        if (k >= 2 * NT || b >= 2 * NT) return k == b;
        return k / 2 == b / 2 && (k % 2 == 0 || b == k);
    }
    // a grid without current, one by one (see PortSolver.hpp)
    static constexpr auto kIdle = [] {
        std::array<unsigned, NT + ND> set {};
        for (int t = 0; t < NT; ++t) set[static_cast<size_t>(t)] = 1u << (2 * t + 1);
        for (int d = 0; d < ND; ++d) set[static_cast<size_t>(NT + d)] = 1u << (2 * NT + d);
        return set;
    }();

    void reset() noexcept {}
    void commit(const double*) noexcept {}
    // what a Newton step means for the tubes: a change of the plate voltage
    // bends the curves far less than one at the grid
    inline double stepSize(const double* d) const noexcept
    {
        double m = 0.0;
        for (int t = 0; t < NT; ++t)
            m = maxOf(m, maxOf(0.4 * std::fabs(d[2 * t]), std::fabs(d[2 * t + 1])));
        for (int k = 2 * NT; k < P; ++k) m = maxOf(m, std::fabs(d[k]));
        return m;
    }
    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        const auto set = [&](int t, const TriodeOut& o) BF_ALWAYS_INLINE {
            const int a = 2 * t, b = a + 1;
            i[a] = o.ip;
            i[b] = o.ig;
            J[a * P + a] = o.dip_dvpk;
            J[a * P + b] = o.dip_dvgk;
            J[b * P + b] = o.dig_dvgk;
        };
        for (int t = 0; t + 1 < NT; t += 2) {
            TriodeOut o[2];
            triodes(*tri[t], *tri[t + 1], gain + t, Vec2 { v[2 * t], v[2 * t + 2] }, Vec2 { v[2 * t + 1], v[2 * t + 3] }, o);
            set(t, o[0]);
            set(t + 1, o[1]);
        }
        if constexpr (NT % 2 != 0) set(NT - 1, triode(*tri[NT - 1], gain[NT - 1], v[2 * NT - 2], v[2 * NT - 1]));
        for (int d = 0; d < ND; ++d) {
            const int a = 2 * NT + d;
            double dg;
            i[a] = gridScale * pen->m.gridK * pen->grid.eval(v[a], dg);
            J[a * P + a] = gridScale * pen->m.gridK * dg;
        }
    }
};

// ---------------------------------------------------------------------------
// what the triode blocks have in common: input 0 the signal, input 1 the
// supply; output 0 the signal, output 1 the current of the supply source
template <int SM, int NT>
class TriodeBlock {
public:
    void initDC(double bplus) noexcept
    {
        const double u[2] = { 0.0, bplus };
        dk_.initDC(dev_, u);
        cur_ = -dk_.dcOutput(1);
    }
    inline double process(double vin, double bplus) noexcept
    {
        const double u[2] = { vin, bplus };
        double y[2];
        dk_.process(dev_, u, y);
        cur_ = -y[1];
        return y[0];
    }
    double current() const noexcept { return cur_; }   // drawn from B+
    // tube wear: scales the current of all tubes
    void setKg1(double s) noexcept
    {
        for (int t = 0; t < NT; ++t) dev_.gain[t] = 1.0 / (kg1_[t] * s);
    }
    // the same without the thump (see DKBlock::rebias)
    // returns the change of the DC supply current
    double rebiasKg1(double s, double bplus) noexcept
    {
        const double u[2] = { 0.0, bplus };
        double d = 0.0;
        dk_.rebias(dev_, u, [&] { setKg1(s); }, 1, &d);
        return -d;
    }
    bool ok() const noexcept { return dk_.compiled() && dk_.finite(); }
    const DKBlock<SM, 2 * NT, 2, 2>& dk() const noexcept { return dk_; }
    // samples split into small steps, see DKBlock (setSubSteps() before build())
    using Saved = typename DKBlock<SM, 2 * NT, 2, 2>::Saved;
    void setSubSteps(int n) noexcept { dk_.setSubSteps(n); }
    int subSteps() const noexcept { return dk_.subSteps(); }
    void setFine(bool on) noexcept { dk_.setFine(on, net_); }
    double bend() const noexcept { return dk_.bend(); }
    void save(Saved& o) const noexcept { dk_.save(o); }
    void restore(const Saved& o) noexcept { dk_.restore(o); }
    void setExact(bool on) noexcept { dk_.setExact(on); }   // tests: fully converged solution

    // ---- for the page "Inside the Amp" (AmpProbe.hpp)
    static constexpr int kTubes = NT;
    // what is soldered to a tube
    void parts(int t, TubeReading& r) const noexcept
    {
        const Pins& p = pins_[t];
        const Element* const load = p.plate == supply_ ? nullptr : net_.find(ElType::R, p.plate, 1e3);   // (a follower has none)
        r.ra = load != nullptr ? static_cast<float>(load->value) : 0.0f;
        r.rk = static_cast<float>(p.rk);
        r.ck = static_cast<float>(p.ck);
    }
    // out: where its signal leaves it, the plate or the cathode of a follower
    void measure(int t, double bplus, AmpProbe::TubeSum& sum, double* grid = nullptr, double* out = nullptr) const noexcept
    {
        const Pins& p = pins_[t];
        const double vpk = dk_.portVoltage(2 * t), vgk = dk_.portVoltage(2 * t + 1);
        const double ip = dk_.portCurrent(2 * t), ig = dk_.portCurrent(2 * t + 1);
        double vk;
        if (p.plate == supply_) vk = bplus - vpk;   // cathode follower
        else if (p.cap >= 0) vk = dk_.capVoltage(p.cap) + p.rFoot * (ip + ig);
        else vk = p.rk * (ip + ig);
        sum.add(vk + vgk, vk + vpk, vk, ip, ig);
        if (grid != nullptr) *grid = vk + vgk;
        if (out != nullptr) *out = p.plate == supply_ ? vk : vk + vpk;
    }

protected:
    void start(int nodes, int in, int bp) noexcept
    {
        net_.clear(nodes);
        net_.V(in, 0, 0);
        vsB_ = net_.V(bp, 0, 1);
        supply_ = bp;
        tubes_ = 0;
    }
    void triodeAt(int g, int p, int k, const TriodeModel& m, double kg1) noexcept
    {
        net_.port(p, k);
        net_.port(g, k);
        pins_[tubes_] = Pins();
        pins_[tubes_].plate = p;
        pins_[tubes_].cathode = k;
        dev_.tri[tubes_] = &TriodeLut::get(m);
        kg1_[tubes_] = kg1;
        dev_.gain[tubes_] = 1.0 / kg1;
        ++tubes_;
    }
    bool finish(int out, double T) noexcept
    {
        net_.outVoltage(out);
        net_.outCurrent(vsB_);
        for (Pins& p : pins_) {   // cathode resistor and capacitor, for measure()
            const Element* const r = net_.find(ElType::R, p.cathode);
            p.rk = r != nullptr ? r->value : 0.0;
            const int foot = r == nullptr ? 0 : r->a == p.cathode ? r->b : r->a;
            const Element* const c = net_.find(ElType::C, p.cathode, 1e-7);
            p.cap = c != nullptr && (c->a == p.cathode ? c->b : c->a) == foot ? c->index : -1;
            p.ck = p.cap >= 0 ? c->value : 0.0;
            const Element* const below = foot != 0 ? net_.find(ElType::R, foot, 0.0, p.cathode) : nullptr;
            p.rFoot = below != nullptr ? below->value : 0.0;
        }
        dk_.setPredictor(kPredictor);
        dk_.setTolerance(kNewtonTol);
        T_ = T;
        return dk_.compile(net_, T);
    }
    void recompile() noexcept { dk_.compile(net_, T_); }

    Netlist net_;

private:
    struct Pins { int plate = 0, cathode = 0, cap = -1; double rk = 0.0, ck = 0.0, rFoot = 0.0; };
    DKBlock<SM, 2 * NT, 2, 2> dk_;
    TubeDevice<NT, 0> dev_;
    double kg1_[NT] = {};
    Pins pins_[NT];
    int vsB_ = 0, supply_ = 0, tubes_ = 0;
    double T_ = 1.0, cur_ = 0.0;
};

// ---------------------------------------------------------------------------
// component values of one common-cathode stage: grid, plate load, cathode,
// coupling cap -> divider rTop / rBot (pot or mixer), optional bright cap
// across rTop, optional feedback resistor from behind the coupling cap to the grid
struct StageValues {
    TriodeModel tube = tubes::k12AX7;
    double ra = 100e3, rk = 1.5e3, ck = 25e-6, cc = 22e-9, cgp = 1.7e-12;
    double rTop = 10.0, rBot = 1e6, brightC = 0.0;
    double kg1 = 1.0;
    double rFb = 0.0;
};

// what the grid at a cut sees of the stage in front of it: that stage's
// coupling capacitor (c) with the resistors on its way to the tap (rs), parallel
// to the leak resistor (rDc). A grid that draws current charges this capacitor
// like in the uncut circuit, the bias shift of an overdriven stage
struct CutSource {
    double rDc = 220e3, rs = 260e3, c = 22e-9;
};

// ---------------------------------------------------------------------------
// one common-cathode triode stage behind a cut, with an output divider.
// Output: open-circuit voltage at the divider tap.
class StageBlock : public TriodeBlock<5, 1> {
public:
    bool build(const StageValues& c, const CutSource& src, double T) noexcept
    {
        top_ = bot_ = -1.0;   // set() must re-apply the pots after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, potR(src.rDc));
        net_.C(In, S, src.c);
        net_.R(S, G, potR(src.rs));
        net_.C(G, P, c.cgp);
        net_.R(K, 0, c.rk);
        if (c.ck > 0.0) net_.C(K, 0, c.ck);
        net_.R(BP, P, c.ra);
        net_.C(P, O, c.cc);
        eTop_ = net_.R(O, W, potR(c.rTop));
        eBot_ = net_.R(W, 0, potR(c.rBot));
        if (c.rFb > 0.0) net_.R(O, G, c.rFb);
        triodeAt(G, P, K, c.tube, c.kg1);
        return finish(W, T);
    }

    // divider (pot) values; recompiles on change
    void set(double rTop, double rBot) noexcept
    {
        if (!changed(rTop, top_) && !changed(rBot, bot_)) return;
        top_ = rTop; bot_ = rBot;
        net_.setValue(eTop_, potR(rTop));
        net_.setValue(eBot_, potR(rBot));
        recompile();
    }
    // source resistance seen at the divider tap (for the next block)
    double outputR() const noexcept
    {
        const double src = cfg_.ra * 0.6 + potR(top_);   // plate ~ ra || rp, then rTop
        const double b = potR(bot_);
        return src * b / (src + b);
    }

private:
    enum { In = 1, S, G, K, P, BP, O, W, N = W };
    StageValues cfg_ {};
    int eTop_ = 0, eBot_ = 0;
    double top_ = -1.0, bot_ = -1.0;
};

// ---------------------------------------------------------------------------
// spring reverb driver (AB763 style): both halves of a 12AT7 in parallel,
// cathode biased and bypassed, driving the tank through a transformer
// (22.8 kOhm : 8 Ohm). The coupling cap into the grid takes the bass off the
// send. The coil of the tank is almost only an inductance (8 Ohm at 1 kHz), and
// what moves the springs is its current: with the resistance of tubes and
// windings in front of it, the current falls from about 900 Hz on. Output: the
// current of the coil in A (nominal: 28 mA). When pushed hard the tube clips like
// the real one - the "splash" of a cranked reverb. Runs at the base rate.
class ReverbDriverBlock {
public:
    struct Config {
        TriodeModel tube = tubes::k12AT7;
        double cin = 500e-12, rg = 1e6, rk = 2.2e3, ck = 25e-6;
        double ratio2 = 2850.0;                          // square of the turns ratio
        double lPri = 20.0, rPri = 1.92e3, rSec = 1.2;   // windings, measured on an original; lPri assumed
        double lTank = 1.27e-3, rTank = 0.81;            // coil of a tank of 8 Ohm (type 4, A)
    };

    bool build(const Config& c, double T) noexcept
    {
        net_.clear(N);
        net_.V(In, 0, 0);
        vsB_ = net_.V(BP, 0, 1);
        net_.C(In, G, c.cin);
        net_.R(G, 0, c.rg);
        net_.C(G, P, 2.0 * 1.5e-12);   // Miller capacitance of both halves
        net_.R(K, 0, c.rk);
        net_.C(K, 0, c.ck);
        const double r = (c.rSec + c.rTank) * c.ratio2;
        net_.R(BP, W, c.rPri);
        net_.L(W, P, c.lPri);
        net_.R(W, X, r);
        net_.L(X, P, c.lTank * c.ratio2);
        scale_ = std::sqrt(c.ratio2) / r;
        net_.port(P, K);
        net_.port(G, K);
        net_.outVoltage(W, X);
        net_.outCurrent(vsB_);
        dev_.tri[0] = &TriodeLut::get(c.tube);
        dev_.gain[0] = 2.0;   // two triodes in parallel
        dk_.setPredictor(kPredictor);
        dk_.setTolerance(kNewtonTol);
        return dk_.compile(net_, T);
    }
    void initDC(double bplus) noexcept
    {
        const double u[2] = { 0.0, bplus };
        dk_.initDC(dev_, u);
        cur_ = -dk_.dcOutput(1);
    }
    inline double process(double vin, double bplus) noexcept
    {
        const double u[2] = { vin, bplus };
        double y[2];
        dk_.process(dev_, u, y);
        cur_ = -y[1];
        return y[0] * scale_;
    }
    double current() const noexcept { return cur_; }
    bool ok() const noexcept { return dk_.compiled() && dk_.finite(); }

private:
    enum { In = 1, G, K, P, BP, W, X, N = X };
    Netlist net_;
    DKBlock<5, 2, 2, 2> dk_;
    TubeDevice<1, 0> dev_;
    int vsB_ = 0;
    double cur_ = 0.0, scale_ = 1.0;
};

// ---------------------------------------------------------------------------
// tone stack values (the Fender/Marshall "TMB" topology, D. T. Yeh's analysis)
struct StackValues {
    double c1, c2, c3;    // treble, bass, mid caps
    double r1;            // slope resistor
    double rt, rb, rm;    // treble, bass, mid pots
};

// treble pot (wiper = output), bass and mid pots as rheostats
struct StackPots {
    double tTop, tBot, bass, mid;
    static StackPots make(const StackValues& s, double t, double m, double b) noexcept
    {
        return { s.rt * (1.0 - t), s.rt * t, s.rb * b, s.rm * m };
    }
};

// ---------------------------------------------------------------------------
// Fender style preamp in one circuit: V1A driving the tone stack from its
// plate, volume pot with bright cap, V1B, coupling cap and channel mixer. The
// input (Miller) capacitance of V1B loads the volume pot and the stack.
// Output: open-circuit voltage at the mixer node.
class FenderPreampBlock : public TriodeBlock<10, 2> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rin = 34e3, ra = 100e3, rk = 1.5e3, ck = 25e-6;
        StackValues st {};
        double volR = 1e6, brightC = 120e-12;
        double kg1 = 1.0;
        double mixC = 0.0;          // capacitor across the resistor into the mixer node
        double rSend = 0.0;         // what else hangs on V1B's output (the reverb driver), 0 = nothing
    };

    bool build(const Config& c, const StageValues& v1b, double mixR, double mixLoad, double T) noexcept
    {
        vt_ = vb_ = -1.0;     // set() must re-apply the pots after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, c.rin);
        net_.C(G, P, 1.7e-12);
        if (c.mixC <= 0.0) net_.C(G, K, 1.6e-12);   // (a hundredth of what the grid sees: not with mixC, the matrix is full)
        net_.R(K, 0, c.rk);
        if (c.ck > 0.0) net_.C(K, 0, c.ck);
        net_.R(BP, P, c.ra);
        net_.C(P, A, c.st.c1);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(P, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, M, c.st.rb * 0.5);
        net_.C(X, M, c.st.c3);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eVt_ = net_.R(W, V, c.volR * 0.5);
        eVb_ = net_.R(V, 0, c.volR * 0.5);
        net_.C(W, BR, c.brightC);
        eBr_ = net_.R(BR, V, 1e9);
        net_.C(V, P2, v1b.cgp);
        net_.R(K2, 0, v1b.rk);
        if (v1b.ck > 0.0) net_.C(K2, 0, v1b.ck);
        net_.R(BP, P2, v1b.ra);
        net_.C(P2, O2, v1b.cc);
        net_.R(O2, W2, mixR);
        net_.R(W2, 0, mixLoad);
        if (c.mixC > 0.0) net_.C(O2, W2, c.mixC);
        if (c.rSend > 0.0) net_.R(O2, 0, c.rSend);
        triodeAt(G, P, K, c.tube, c.kg1);
        triodeAt(V, P2, K2, v1b.tube, v1b.kg1);
        return finish(W2, T);
    }

    // t, m, b: pot rotations after taper (0..1); vol: volume pot share (0..1)
    void set(double t, double m, double b, double vol, double bright) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double vt = cfg_.volR * (1.0 - vol), vb = cfg_.volR * vol, br = brightR(bright);
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !changed(vt, vt_) && !changed(vb, vb_) && br == br_)
            return;
        pots_ = sp; vt_ = vt; vb_ = vb; br_ = br;
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eVt_, potR(vt));
        net_.setValue(eVb_, potR(vb));
        net_.setValue(eBr_, br);
        recompile();
    }

private:
    enum { In = 1, G, K, P, BP, A, W, D, X, M, V, BR, K2, P2, O2, W2, N = W2 };
    Config cfg_ {};
    int eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eVt_ = 0, eVb_ = 0, eBr_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double vt_ = -1.0, vb_ = -1.0, br_ = 0.0;
};

// ---------------------------------------------------------------------------
// Marshall/Bassman style preamp in one circuit: V1A, volume pot with bright
// cap, the mixing resistors of the two channels (the volume of the other one
// is down, so its resistor halves the signal), V2A, DC-coupled cathode
// follower, tone stack driven from the follower's cathode, master pot as load.
// Output: open-circuit voltage at the master wiper.
class CfPreampBlock : public TriodeBlock<9, 3> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double ra = 100e3, rk = 820.0, ck = 0.68e-6, rkCf = 100e3;
        StackValues st {};
        double masterR = 1e6;
        double mixR = 270e3, mixLoad = 270e3;   // mixing resistors of both channels
        double mixC = 0.0;                      // capacitor across that of this channel
        double kg1a = 1.0, kg1b = 1.0;
    };

    bool build(const StageValues& a, const Config& c, double rin, double T) noexcept
    {
        vt_ = vb_ = mt_ = mb_ = -1.0;     // set() must re-apply the pots after a rebuild
        in_ = a;
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, rin);
        net_.C(G, P, a.cgp);
        net_.R(K, 0, a.rk);
        if (a.ck > 0.0) net_.C(K, 0, a.ck);
        net_.R(BP, P, a.ra);
        net_.C(P, O, a.cc);
        eVt_ = net_.R(O, V, a.rTop);
        eVb_ = net_.R(V, 0, a.rBot);
        if (a.brightC > 0.0) {
            net_.C(O, BR, a.brightC);
            eBr_ = net_.R(BR, V, 1e9);
        } else {
            net_.R(BR, 0, 1e6);
            eBr_ = -1;
        }
        net_.R(V, G2, c.mixR);
        net_.R(G2, 0, c.mixLoad);
        if (c.mixC > 0.0) net_.C(V, G2, c.mixC);
        net_.C(G2, P2, 1.7e-12);
        net_.R(K2, 0, c.rk);
        if (c.ck > 0.0) net_.C(K2, 0, c.ck);
        net_.R(BP, P2, c.ra);
        net_.R(KC, 0, c.rkCf);
        net_.C(KC, A, c.st.c1);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(KC, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, M, c.st.rb * 0.5);
        net_.C(X, M, c.st.c3);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eMt_ = net_.R(W, MW, c.masterR * 0.5);
        eMb_ = net_.R(MW, 0, c.masterR * 0.5);
        triodeAt(G, P, K, a.tube, a.kg1);
        triodeAt(G2, P2, K2, c.tube, c.kg1a);
        triodeAt(P2, BP, KC, c.tube, c.kg1b);   // follower: plate at B+, grid = V2A plate
        return finish(MW, T);
    }

    void set(double t, double m, double b, double vol, double bright, double master) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double pot = in_.rTop + in_.rBot;
        const double vt = pot * (1.0 - vol), vb = pot * vol, br = brightR(bright);
        const double mt = cfg_.masterR * (1.0 - master), mb = cfg_.masterR * master;
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !changed(mt, mt_) && !changed(mb, mb_)
            && !changed(vt, vt_) && !changed(vb, vb_) && br == br_)
            return;
        pots_ = sp; mt_ = mt; mb_ = mb; vt_ = vt; vb_ = vb; br_ = br;
        net_.setValue(eVt_, potR(vt));
        net_.setValue(eVb_, potR(vb));
        if (eBr_ >= 0) net_.setValue(eBr_, br);
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eMt_, potR(mt));
        net_.setValue(eMb_, potR(mb));
        recompile();
    }
    double outputR() const noexcept
    {
        const double src = potR(mt_) + 40e3;
        const double b = potR(mb_);
        return src * b / (src + b);
    }

private:
    enum { In = 1, G, K, P, BP, O, V, BR, G2, K2, P2, KC, A, W, D, X, M, MW, N = MW };
    StageValues in_ {};
    Config cfg_ {};
    int eVt_ = 0, eVb_ = 0, eBr_ = -1, eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eMt_ = 0, eMb_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double vt_ = -1.0, vb_ = -1.0, br_ = 0.0, mt_ = -1.0, mb_ = -1.0;
};

// ---------------------------------------------------------------------------
// preamp of the Stack '70 in one circuit: the two channels of the British 100 W head of about
// 1970, each with a triode, a coupling cap and a volume pot of its own, always connected as with a
// patch cable between their inputs. Channel I (bright): a small cathode capacitor, a small
// coupling cap, a large bright cap at the pot, a treble bypass at its mixing resistor.
// Channel II (normal): full range. Then V2A, cathode follower, tone stack and master pot as in CfPreampBlock.
// Both halves of V1 have a filter of their own in the supply (rDec, cDec).
// Output: open-circuit voltage at the master wiper.
class StackPreampBlock : public TriodeBlock<14, 4> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rin1 = 34e3, rin2 = 34e3;
        double ra = 100e3, cgp = 1.7e-12;
        double rk1 = 2.7e3, ck1 = 0.68e-6, cc1 = 2.2e-9, brightC = 5e-9, mixC = 500e-12;   // channel I
        double rk2 = 820.0, ck2 = 250e-6, cc2 = 22e-9;                                     // channel II
        double volR = 1e6, mixR = 470e3;
        double rkA = 820.0, ckA = 0.68e-6, rkCf = 100e3;                                   // V2
        StackValues st { 500e-12, 22e-9, 22e-9, 33e3, 250e3, 1e6, 25e3 };
        double masterR = 1e6;
        double rDec = 10e3, cDec = 50e-6;
    };

    bool build(const Config& c, double T) noexcept
    {
        v1_ = v2_ = mt_ = -1.0;     // set() must re-apply the pots after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(BP, B1, c.rDec);
        net_.C(B1, 0, c.cDec);
        // channel I
        net_.R(In, G, c.rin1);
        net_.C(G, P, c.cgp);
        net_.R(K, 0, c.rk1);
        net_.C(K, 0, c.ck1);
        net_.R(B1, P, c.ra);
        net_.C(P, O, c.cc1);
        eTop1_ = net_.R(O, V, c.volR * 0.5);
        eBot1_ = net_.R(V, 0, c.volR * 0.5);
        net_.C(O, BR, c.brightC);
        eBr_ = net_.R(BR, V, 1e9);
        net_.R(V, GA, c.mixR);
        net_.C(V, GA, c.mixC);
        // channel II
        net_.R(In, G2, c.rin2);
        net_.C(G2, P2, c.cgp);
        net_.R(K2, 0, c.rk2);
        net_.C(K2, 0, c.ck2);
        net_.R(B1, P2, c.ra);
        net_.C(P2, O2, c.cc2);
        eTop2_ = net_.R(O2, V2, c.volR * 0.5);
        eBot2_ = net_.R(V2, 0, c.volR * 0.5);
        net_.R(V2, GA, c.mixR);
        // V2A and the follower
        net_.C(GA, PA, c.cgp);
        net_.R(KA, 0, c.rkA);
        net_.C(KA, 0, c.ckA);
        net_.R(BP, PA, c.ra);
        net_.R(KC, 0, c.rkCf);
        net_.C(KC, A, c.st.c1);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(KC, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, M, c.st.rb * 0.5);
        net_.C(X, M, c.st.c3);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eMt_ = net_.R(W, MW, c.masterR * 0.5);
        eMb_ = net_.R(MW, 0, c.masterR * 0.5);
        triodeAt(G, P, K, c.tube, 1.0);
        triodeAt(G2, P2, K2, c.tube, 1.0);
        triodeAt(GA, PA, KA, c.tube, 1.0);
        triodeAt(PA, BP, KC, c.tube, 1.0);   // follower: plate at B+, grid = V2A plate
        return finish(MW, T);
    }

    // t, m, b: pot rotations after taper (0..1); vol1, vol2: volume pot shares (0..1)
    void set(double t, double m, double b, double vol1, double vol2, double bright, double master) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double v1 = cfg_.volR * vol1, v2 = cfg_.volR * vol2, br = brightR(bright), mt = cfg_.masterR * (1.0 - master);
        const auto moved = [](double all, double now, double old) { return changed(now, old) || changed(all - now, all - old); };
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !moved(cfg_.masterR, mt, mt_) && !moved(cfg_.volR, v1, v1_) && !moved(cfg_.volR, v2, v2_) && br == br_)
            return;
        pots_ = sp; mt_ = mt; v1_ = v1; v2_ = v2; br_ = br;
        net_.setValue(eTop1_, potR(cfg_.volR - v1));
        net_.setValue(eBot1_, potR(v1));
        net_.setValue(eBr_, br);
        net_.setValue(eTop2_, potR(cfg_.volR - v2));
        net_.setValue(eBot2_, potR(v2));
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eMt_, potR(mt));
        net_.setValue(eMb_, potR(cfg_.masterR - mt));
        recompile();
    }
    double outputR() const noexcept
    {
        const double src = potR(mt_) + 30e3, b = potR(cfg_.masterR - mt_);
        return src * b / (src + b);
    }

private:
    enum { In = 1, G, K, P, BP, B1, O, V, BR, G2, K2, P2, O2, V2, GA, KA, PA, KC, A, W, D, X, M, MW, N = MW };
    Config cfg_ {};
    int eTop1_ = 0, eBot1_ = 0, eBr_ = 0, eTop2_ = 0, eBot2_ = 0, eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eMt_ = 0, eMb_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double v1_ = -1.0, v2_ = -1.0, br_ = 0.0, mt_ = -1.0;
};

// ---------------------------------------------------------------------------
// Steel String Singer style preamp in one circuit: V1A driving the tone stack
// from its plate, volume pot, V1B, the step filters, V2A and, coupled directly to
// its plate, the cathode follower V2B that feeds the mixer. Two feedback paths
// run back over several stages into 100 ohm at the bottom of the cathode
// resistors: from V1B's plate around stack and volume to V1A, and from the
// follower around the filters to V1B. The filters load V1B heavily, and the
// feedback spans everything behind them, so there is no weak point to cut at.
//
// Filters: the lows reach node M through cLow and rLow, where the Low switch
// sets how much of them goes to ground (its resistor string is bridged by a
// capacitor, so only the lows see it; rTail is what is left for the mids).
// The highs go past it, through cHigh and the capacitor picked by the High
// switch. The capacitor cPole at V2A's grid divides them down.
// Output: open-circuit voltage at the mixer node.
class SteelPreampBlock : public TriodeBlock<16, 4> {
public:
    static constexpr int kSteps = 6;   // positions of each filter switch
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rin = 34e3, ra = 100e3, rk = 1.5e3, ck = 5e-6, rkTail = 100.0;
        StackValues st {};
        double volR = 1e6, brightC = 250e-12;
        double rFbA = 1e6, rFbB = 570e3;          // feedback to V1A and V1B
        double cLow = 10e-9, rLow = 100e3, cStep = 10e-9, rTail = 22e3, rMix = 100e3;
        double cHigh = 1e-9, rHigh = 470e3, cPole = 3e-9;
        double lowR[kSteps] = { 39e3, 68e3, 120e3, 180e3, 270e3, 390e3 };
        double highC[kSteps] = { 1e-12, 150e-12, 390e-12, 1e-9, 2e-9, 10e-9 };
        double rkCf = 100e3, cc = 0.22e-6;
        double mixR = 220e3, mixLoad = 180e3;
        double cgp = 1.7e-12;
    };

    bool build(const Config& c, double T) noexcept
    {
        vt_ = vb_ = low_ = high_ = -1.0;     // set() must re-apply the controls after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, c.rin);
        net_.C(G, P, c.cgp);
        net_.R(K, KT, c.rk);
        net_.C(K, KT, c.ck);
        net_.R(KT, 0, c.rkTail);
        net_.R(BP, P, c.ra);
        net_.C(P, A, c.st.c1);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(P, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, M, c.st.rb * 0.5);
        net_.C(X, M, c.st.c3);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eVt_ = net_.R(W, V, c.volR * 0.5);
        eVb_ = net_.R(V, 0, c.volR * 0.5);
        net_.C(W, BR, c.brightC);
        eBr_ = net_.R(BR, V, 1e9);
        net_.C(V, P2, c.cgp);
        net_.R(K2, KT2, c.rk);
        net_.C(K2, KT2, c.ck);
        net_.R(KT2, 0, c.rkTail);
        net_.R(BP, P2, c.ra);
        net_.R(P2, KT, c.rFbA);   // (the real one has a capacitor in series: 1.6 Hz, left out)
        // step filters
        net_.C(P2, L1, c.cLow);
        net_.R(L1, FM, c.rLow);   // (a choke in series does nothing in the audio range)
        eLow_ = net_.R(FM, FT, c.lowR[0]);
        net_.C(FM, FT, c.cStep);
        net_.R(FT, 0, c.rTail);
        net_.C(P2, FH, c.cHigh);
        net_.R(FH, FM, c.rHigh);
        eHigh_ = net_.C(FH, G3, c.highC[0]);
        net_.R(FM, G3, c.rMix);
        net_.C(G3, 0, c.cPole);
        // recovery stage and cathode follower
        net_.C(G3, P3, c.cgp);
        net_.R(K3, 0, c.rk);
        net_.C(K3, 0, c.ck);
        net_.R(BP, P3, c.ra);
        net_.R(KC, 0, c.rkCf);
        net_.R(KC, KT2, c.rFbB);
        net_.C(KC, O, c.cc);
        net_.R(O, Out, c.mixR);
        net_.R(Out, 0, c.mixLoad);
        triodeAt(G, P, K, c.tube, 1.0);
        triodeAt(V, P2, K2, c.tube, 1.0);
        triodeAt(G3, P3, K3, c.tube, 1.0);
        triodeAt(P3, BP, KC, c.tube, 1.0);
        return finish(Out, T);
    }

    // t, m, b: pot rotations after taper (0..1); vol: volume pot share (0..1);
    // low, high: filter switches 0..5, in between while switching over
    void set(double t, double m, double b, double vol, double bright, double low, double high) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double vt = cfg_.volR * (1.0 - vol), vb = cfg_.volR * vol, br = brightR(bright);
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !changed(vt, vt_) && !changed(vb, vb_) && br == br_
            && low == low_ && high == high_)
            return;
        pots_ = sp; vt_ = vt; vb_ = vb; br_ = br; low_ = low; high_ = high;
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eVt_, potR(vt));
        net_.setValue(eVb_, potR(vb));
        net_.setValue(eBr_, br);
        net_.setValue(eLow_, step(cfg_.lowR, low));
        net_.setValue(eHigh_, step(cfg_.highC, high));
        recompile();
    }
    // source resistance of the mixer node (behind it: the master pot)
    double outputR() const noexcept { return cfg_.mixR * cfg_.mixLoad / (cfg_.mixR + cfg_.mixLoad); }

private:
    enum { In = 1, G, K, KT, P, BP, A, W, D, X, M, V, BR, K2, KT2, P2, L1, FM, FT, FH, G3, K3, P3, KC, O, Out, N = Out };
    static double step(const double (&v)[kSteps], double pos) noexcept
    {
        if (!(pos > 0.0)) return v[0];
        if (pos >= kSteps - 1) return v[kSteps - 1];
        const int i = static_cast<int>(pos);
        const double f = pos - i;
        return f > 0.0 ? v[i] * std::pow(v[i + 1] / v[i], f) : v[i];
    }
    Config cfg_ {};
    int eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eVt_ = 0, eVb_ = 0, eBr_ = 0, eLow_ = 0, eHigh_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double vt_ = -1.0, vb_ = -1.0, br_ = 0.0, low_ = -1.0, high_ = -1.0;
};

// ---------------------------------------------------------------------------
// preamp of the Carbon in one circuit: V1A driving a blackface style tone stack from
// its plate, volume pot with bright cap, V1B behind a 220k grid resistor with a treble
// bypass and with local feedback from its plate, then a divider that throws away most of
// the level (1M / 68k), in front of the mixer stage.
// Two switches change the stack: the treble cap is two in series, and Mid shorts one of them
// (a larger cap lets the mids pass on the treble side as well); Deep takes the short off a
// second capacitor in series with the mid cap (a smaller one: the notch gets shallower and
// moves up, lows and low mids come through).
// Output: open-circuit voltage at the divider.
class CarbonPreampBlock : public TriodeBlock<13, 2> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rin = 34e3, ra = 100e3, rk = 1.5e3, ck = 5e-6;
        StackValues st {};
        double cMid = 330e-12, cDeep = 12e-9, rBass = 1.5e3;   // second treble cap, second mid cap, foot of the bass pot
        double volR = 1e6, brightC = 100e-12;
        double rGrid = 220e3, cGrid = 500e-12, rFb = 44e6;
        double cc = 22e-9, rTop = 1e6, rBot = 68e3;
        double cgp = 1.7e-12;
    };

    bool build(const Config& c, double T) noexcept
    {
        vt_ = vb_ = mid_ = deep_ = -1.0;     // set() must re-apply the controls after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, c.rin);
        net_.C(G, P, c.cgp);
        net_.R(K, 0, c.rk);
        net_.C(K, 0, c.ck);
        net_.R(BP, P, c.ra);
        net_.C(P, A1, c.st.c1);
        net_.C(A1, A, c.cMid);
        eMid_ = net_.R(A1, A, 1e9);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(P, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, M, c.st.rb * 0.5);
        net_.C(X, M1, c.st.c3);
        net_.C(M1, M, c.cDeep);
        eDeep_ = net_.R(M1, M, 1.0);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eVt_ = net_.R(W, V, c.volR * 0.5);
        eVb_ = net_.R(V, 0, c.volR * 0.5);
        net_.C(W, BR, c.brightC);
        eBr_ = net_.R(BR, V, 1e9);
        net_.R(V, G2, c.rGrid);
        net_.C(V, G2, c.cGrid);
        net_.C(G2, P2, c.cgp);
        net_.R(K2, 0, c.rk);
        net_.C(K2, 0, c.ck);
        net_.R(BP, P2, c.ra);
        net_.C(P2, O2, c.cc);
        net_.R(O2, G2, c.rFb);   // (the real one has a capacitor of its own at the plate: far below the lowest note)
        net_.R(O2, W2, c.rTop);
        net_.R(W2, 0, c.rBot);
        triodeAt(G, P, K, c.tube, 1.0);
        triodeAt(G2, P2, K2, c.tube, 1.0);
        return finish(W2, T);
    }

    // t, m, b: pot rotations after taper (0..1); vol: volume pot share (0..1);
    // bright, mid, deep: switches 0..1, in between while switching over
    void set(double t, double m, double b, double vol, double bright, double mid, double deep) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double vt = cfg_.volR * (1.0 - vol), vb = cfg_.volR * vol, br = brightR(bright);
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !changed(vt, vt_) && !changed(vb, vb_) && br == br_
            && mid == mid_ && deep == deep_)
            return;
        pots_ = sp; vt_ = vt; vb_ = vb; br_ = br; mid_ = mid; deep_ = deep;
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass + cfg_.rBass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eVt_, potR(vt));
        net_.setValue(eVb_, potR(vb));
        net_.setValue(eBr_, br);
        net_.setValue(eMid_, brightR(mid));
        net_.setValue(eDeep_, deepR(deep));
        recompile();
    }

private:
    enum { In = 1, G, K, P, BP, A1, A, W, D, X, M1, M, V, BR, G2, K2, P2, O2, W2, N = W2 };
    // the Deep switch opens: next to 12 nF the range from 3k to 3M matters
    static double deepR(double on) noexcept
    {
        if (on <= 0.0) return 1.0;
        return on >= 1.0 ? 1e9 : std::pow(10.0, 3.0 + 4.0 * on);
    }
    Config cfg_ {};
    int eMid_ = 0, eDeep_ = 0, eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eVt_ = 0, eVb_ = 0, eBr_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double vt_ = -1.0, vb_ = -1.0, br_ = 0.0, mid_ = -1.0, deep_ = -1.0;
};

// ---------------------------------------------------------------------------
// preamp of the Gold ODS in one circuit: V1A driving the "skyline" tone stack from its plate,
// volume pot with bright cap, V1B behind a 220k grid resistor with a treble bypass and with
// local feedback from its plate. Unlike in the Fender stack the middle pot goes to
// ground by itself, and so does the bass pot (through rFoot, bridged by cBass).
// Output: V1B behind its coupling capacitor, loaded by the master pot.
class GoldPreampBlock : public TriodeBlock<11, 2> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rin = 33e3, ra = 100e3, rk = 1.5e3, ck = 10e-6;
        // treble cap: 2n and 300p in series (Mid Boost shorts the small one)
        StackValues st { 261e-12, 0.1e-6, 10e-9, 150e3, 250e3, 500e3, 250e3 };
        double cBass = 1e-9, rFoot = 10e3;
        double volR = 1e6, brightC = 300e-12;
        double rGrid = 220e3, cGrid = 500e-12, rFb = 40e6;
        double cc = 50e-9, rLoad = 1e6;
        double cgp = 1.7e-12;
    };

    bool build(const Config& c, double T) noexcept
    {
        vt_ = vb_ = -1.0;     // set() must re-apply the pots after a rebuild
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, G, c.rin);
        net_.C(G, P, c.cgp);
        net_.R(K, 0, c.rk);
        net_.C(K, 0, c.ck);
        net_.R(BP, P, c.ra);
        net_.C(P, A, c.st.c1);
        eTt_ = net_.R(A, W, c.st.rt * 0.5);
        eTb_ = net_.R(W, D, c.st.rt * 0.5);
        net_.R(P, X, c.st.r1);
        net_.C(X, D, c.st.c2);
        eB_ = net_.R(D, F, c.st.rb * 0.5);
        net_.C(D, F, c.cBass);
        net_.R(F, 0, c.rFoot);
        net_.C(X, M, c.st.c3);
        eM_ = net_.R(M, 0, c.st.rm * 0.5);
        eVt_ = net_.R(W, V, c.volR * 0.5);
        eVb_ = net_.R(V, 0, c.volR * 0.5);
        net_.C(W, BR, c.brightC);
        eBr_ = net_.R(BR, V, 1e9);
        net_.R(V, G2, c.rGrid);
        net_.C(V, G2, c.cGrid);
        net_.C(G2, P2, c.cgp);
        net_.R(K2, 0, c.rk);
        net_.C(K2, 0, c.ck);
        net_.R(BP, P2, c.ra);
        net_.C(P2, O2, c.cc);
        net_.R(O2, G2, c.rFb);   // (the real one has a capacitor of its own at the plate: far below the lowest note)
        net_.R(O2, 0, c.rLoad);
        triodeAt(G, P, K, c.tube, 1.0);
        triodeAt(G2, P2, K2, c.tube, 1.0);
        return finish(O2, T);
    }

    // t, m, b: pot rotations after taper (0..1); vol: volume pot share (0..1)
    void set(double t, double m, double b, double vol, double bright) noexcept
    {
        const StackPots sp = StackPots::make(cfg_.st, t, m, b);
        const double vt = cfg_.volR * (1.0 - vol), vb = cfg_.volR * vol, br = brightR(bright);
        if (!changed(sp.tTop, pots_.tTop) && !changed(sp.tBot, pots_.tBot) && !changed(sp.bass, pots_.bass)
            && !changed(sp.mid, pots_.mid) && !changed(vt, vt_) && !changed(vb, vb_) && br == br_)
            return;
        pots_ = sp; vt_ = vt; vb_ = vb; br_ = br;
        net_.setValue(eTt_, potR(sp.tTop));
        net_.setValue(eTb_, potR(sp.tBot));
        net_.setValue(eB_, potR(sp.bass));
        net_.setValue(eM_, potR(sp.mid));
        net_.setValue(eVt_, potR(vt));
        net_.setValue(eVb_, potR(vb));
        net_.setValue(eBr_, br);
        recompile();
    }

private:
    enum { In = 1, G, K, P, BP, A, W, D, X, F, M, V, BR, G2, K2, P2, O2, N = O2 };
    Config cfg_ {};
    int eTt_ = 0, eTb_ = 0, eB_ = 0, eM_ = 0, eVt_ = 0, eVb_ = 0, eBr_ = 0;
    StackPots pots_ { -1, -1, -1, -1 };
    double vt_ = -1.0, vb_ = -1.0, br_ = 0.0;
};

// ---------------------------------------------------------------------------
// overdrive channel of the Gold ODS in one circuit, as the grid of the second stage conducts for
// a good part of every cycle when driven hard. It then loads the first plate and charges the coupling
// capacitor in between, which shifts the bias of the second stage: cut in two, the overdrive
// comes out far too symmetrical. The trimmer
// at its entrance, two stages with large grid resistors and a small capacitor from
// plate to cathode, the Level pot between them (how hard the second one is driven) and the
// Ratio pot behind them (how loud the channel is).
// Input: V1B's plate behind its coupling capacitor (a cut, see CutSource), scaled by the caller
// with inputShare(). Output: open-circuit voltage at the wiper of Ratio.
class GoldDriveBlock : public TriodeBlock<9, 2> {
public:
    struct Config {
        TriodeModel tube = tubes::k12AX7;
        double rSource = 26e3, cIn = 50e-9;           // V1B: plate (38k without its local feedback), coupling capacitor
        double rIn = 220e3, rTrim = 345.5e3, trim = 100e3;   // trimmer, wiper 100k above ground
        double rGrid = 68e3, ra = 100e3, rk = 1.5e3, ck = 4.7e-6, cPlate = 270e-12;
        double cBetween = 10e-9, rBetween = 100e3, rLevel = 250e3, rGrid2 = 180e3;
        double cOut = 5e-9, rOut = 150e3, rRatio = 100e3, ratio = 0.5;
        double cgp = 1.7e-12;
    };

    bool build(const Config& c, double T) noexcept
    {
        level_ = -1.0;
        cfg_ = c;
        start(N, In, BP);
        net_.R(In, W1, c.trim);
        net_.C(In, S, c.cIn);
        net_.R(S, W1, c.rSource + c.rIn + c.rTrim - c.trim);
        net_.R(W1, G, c.rGrid);
        net_.C(G, P, c.cgp);
        net_.R(K, 0, c.rk);
        net_.C(K, 0, c.ck);
        net_.C(P, K, c.cPlate);
        net_.R(BP, P, c.ra);
        net_.C(P, O, c.cBetween);
        eTop_ = net_.R(O, W2, c.rBetween + 0.5 * c.rLevel);
        eBot_ = net_.R(W2, 0, 0.5 * c.rLevel);
        net_.R(W2, G2, c.rGrid2);
        net_.C(G2, P2, c.cgp);
        net_.R(K2, 0, c.rk);
        net_.C(K2, 0, c.ck);
        net_.C(P2, K2, c.cPlate);
        net_.R(BP, P2, c.ra);
        net_.C(P2, O2, c.cOut);
        net_.R(O2, W3, c.rOut + (1.0 - c.ratio) * c.rRatio);
        net_.R(W3, 0, c.ratio * c.rRatio);
        triodeAt(G, P, K, c.tube, 1.0);
        triodeAt(G2, P2, K2, c.tube, 1.0);
        return finish(W3, T);
    }
    // the Level pot, share below the wiper
    void set(double level) noexcept
    {
        if (!changed(level, level_)) return;
        level_ = level;
        net_.setValue(eTop_, cfg_.rBetween + potR(cfg_.rLevel * (1.0 - level)));
        net_.setValue(eBot_, potR(cfg_.rLevel * level));
        recompile();
    }
    // what arrives at the trimmer of the voltage at the open plate
    double inputShare() const noexcept { return cfg_.trim / (cfg_.rSource + cfg_.rIn + cfg_.rTrim); }
    double outputR() const noexcept
    {
        const double src = 0.4 * cfg_.ra + cfg_.rOut + (1.0 - cfg_.ratio) * cfg_.rRatio, b = cfg_.ratio * cfg_.rRatio;
        return src * b / (src + b);
    }

private:
    enum { In = 1, S, W1, G, K, P, BP, O, W2, G2, K2, P2, O2, W3, N = W3 };
    Config cfg_ {};
    int eTop_ = 0, eBot_ = 0;
    double level_ = -1.0;
};

// ---------------------------------------------------------------------------
// the current that the power tube grids draw through their grid stopper, as a
// function of the voltage in front of it (one table for the only type in use)
struct GridLoadLut {
    HermiteTable cur;

    static double solve(double k, double r, double shift, double soft, double v, double& d) noexcept
    {
        double x = v, g = 0.0;   // grid voltage: x + r i(x) = v; convex, so Newton comes from above
        for (int it = 0; it < 60; ++it) {
            const double f = x + r * k * gridLawExact(x, g, shift, soft) - v;
            const double dx = f / (1.0 + r * k * g);
            x -= dx;
            if (std::fabs(dx) < 1e-13) break;
        }
        const double i = k * gridLawExact(x, g, shift, soft);
        d = k * g / (1.0 + r * k * g);
        return i;
    }
    static const GridLoadLut& get(double tubes, const PentodeModel& power, double r)
    {
        struct Entry { double k, r, shift, soft; GridLoadLut lut; };
        static std::mutex mtx;
        static Entry cache[4];
        static int count = 0;
        const double k = tubes * power.gridK, shift = power.gridV, soft = power.gridS;
        std::lock_guard<std::mutex> lock(mtx);
        for (int n = 0; n < count; ++n)
            if (cache[n].k == k && cache[n].r == r && cache[n].shift == shift && cache[n].soft == soft) return cache[n].lut;
        if (count >= 4) return cache[3].lut;   // never reached: one entry per tube model
        cache[count] = { k, r, shift, soft, {} };
        const double low = kGridFade * soft - shift;
        cache[count].lut.cur.build(low, 60.0, 4097, [=](double v, double& d) { return solve(k, r, shift, soft, v, d); }, true);
        return cache[count++].lut;
    }
};

// ---------------------------------------------------------------------------
// one half of the driver tube between phase inverter and power tubes: a cathode
// follower whose cathode resistor goes to a negative supply and whose cathode is
// coupled directly to the grids of the power tubes. It can deliver current into
// these grids when they are driven positive, and there is no coupling
// capacitor behind it that this current could charge: no blocking.
//
// The only unknown is the grid-cathode voltage, and the sum of the currents at the
// cathode falls steadily with it: Newton's method kept between two bounds always
// finds it. (With the general solver the sharp knee where the grids start to
// conduct, behind a follower whose voltages move by 100 V, did not converge.)
// Input: the inverter plate behind its coupling capacitor with the bias of the
// follower, as an open-circuit voltage (see CutSource)
class DriverBlock {
public:
    struct Config {
        bool on = false;
        TriodeModel tube = tubes::k12AX7;
        double rk = 100e3, rStop = 750.0;   // rStop: 1.5k per power tube, two in parallel
        double vNeg = -175.0;
        double tubesPerSide = 2.0;
        PentodeModel power = tubes::k6L6;
    };
    static const GridLoadLut& load(const Config& c) { return GridLoadLut::get(c.tubesPerSide, c.power, c.rStop); }

    bool build(const Config& c, const CutSource& src, double T) noexcept
    {
        cfg_ = c;
        src_ = src;
        T_ = T;
        tri_ = &TriodeLut::get(c.tube);
        load_ = &load(c);
        gain_ = 1.0;
        s_ = Saved {};
        fine_ = false;
        setStep();
        return true;
    }
    void setKg1(double s) noexcept { gain_ = 1.0 / s; }
    // returns the change of the DC supply current
    double rebiasKg1(double s, double vin, double bplus, double neg) noexcept
    {
        double i0 = 0.0, i1 = 0.0, x = s_.x;
        solve(vin, src_.rDc, bplus, neg, x, i0, true);
        setKg1(s);
        solve(vin, src_.rDc, bplus, neg, x, i1, true);
        return i1 - i0;
    }
    void initDC(double vin, double bplus, double neg) noexcept
    {
        s_ = Saved {};
        s_.x = -3.0;
        s_.vk = solve(vin, src_.rDc, bplus, neg, s_.x, s_.cur, true);
        s_.xOld = s_.x;
        s_.uc = vin - (s_.x + s_.vk);   // the capacitor holds the drop of the grid leak
        s_.vkOld = s_.vk;
        s_.in = vin;
        output();
    }
    inline double process(double vin, double bplus, double neg) noexcept
    {
        // the coupling capacitor (trapezoidal rule), rs and the grid leak as one source
        const double h = s_.uc + k_ * s_.ic;
        const double veq = vin - h * req_ * gc_;
        double x = 2.0 * s_.x - s_.xOld;
        const double vk = solve(veq, req_, bplus, neg, x, s_.cur, exact_);
        const double ic = gc_ * (vin - (x + vk) - h);
        s_.uc += k_ * (ic + s_.ic);
        s_.ic = ic;
        // how sharply it bends: off the straight line, but not where the circuit
        // linearised at the last sample explains it (see DKBlock)
        const double off = std::fabs(vk - 2.0 * s_.vk + s_.vkOld);
        s_.bend = restored_ ? 0.0 : minOf(off, std::fabs(vk - s_.vk - s_.gain * (vin - s_.in)));
        restored_ = false;
        s_.gain = gainNow_;
        s_.in = vin;
        s_.vkOld = s_.vk;
        s_.vk = vk;
        s_.xOld = s_.x;
        s_.x = x;
        output();
        return s_.grid;
    }
    // the grid voltage of the power tubes after the next step, as far as it can be known before it: the
    // follower goes on along a straight line. slope: how much it changes with vin
    double gridAhead(double vin, double& slope) const noexcept
    {
        double d;
        const double vk = s_.vk + s_.gain * (vin - s_.in), g = vk - cfg_.rStop * load_->cur.eval(vk, d);
        slope = s_.gain * (1.0 - cfg_.rStop * d);
        return g;
    }
    double gridSlope() const noexcept
    {
        double d;
        load_->cur.eval(s_.vk, d);
        return s_.gain * (1.0 - cfg_.rStop * d);
    }
    double grid() const noexcept { return s_.grid; }
    double cathode() const noexcept { return s_.vk; }
    double current() const noexcept { return s_.cur; }
    // for the page "Inside the Amp": the tube, and what the grid of one power tube draws
    void measure(double bplus, AmpProbe::TubeSum& sum) const noexcept { sum.add(s_.vk + s_.x, bplus, s_.vk, s_.cur, 0.0); }
    double gridLoad() const noexcept { return (s_.vk - s_.grid) / (cfg_.rStop * cfg_.tubesPerSide); }
    bool ok() const noexcept { return std::isfinite(s_.vk) && std::isfinite(s_.uc) && std::isfinite(s_.ic); }
    long long iterations() const noexcept { return iterations_; }
    long long nonConverged() const noexcept { return nonConverged_; }
    // samples split into small steps, like DKBlock
    struct Saved { double uc = 0.0, ic = 0.0, vk = 0.0, vkOld = 0.0, x = 0.0, xOld = 0.0, in = 0.0, gain = 1.0, cur = 0.0, grid = 0.0, bend = 0.0; };
    void setSubSteps(int n) noexcept { sub_ = n; }
    void setFine(bool on) noexcept
    {
        if (on == fine_) return;
        // the extrapolation for the new step size
        const double d = s_.vk - s_.vkOld;
        s_.vkOld = s_.vk - (on ? d / sub_ : d * sub_);
        const double dx = s_.x - s_.xOld;
        s_.xOld = s_.x - (on ? dx / sub_ : dx * sub_);
        fine_ = on;
        setStep();
    }
    double bend() const noexcept { return s_.bend; }
    void save(Saved& o) const noexcept { o = s_; }
    void restore(const Saved& o) noexcept { s_ = o; restored_ = true; }
    void setExact(bool on) noexcept { exact_ = on; }   // tests: fully converged solution

private:
    void setStep() noexcept
    {
        k_ = 0.5 * (fine_ ? T_ / sub_ : T_) / src_.c;
        gc_ = 1.0 / (src_.rs + k_);
        req_ = 1.0 / (1.0 / src_.rDc + gc_);
    }
    void output() noexcept
    {
        double d;
        s_.grid = s_.vk - cfg_.rStop * load_->cur.eval(s_.vk, d);
    }
    // solves for the grid-cathode voltage x (start value in, solution out) with the
    // source voltage veq behind req at the grid. The voltage at the cathode follows
    // from it, vk = veq - req ig(x) - x, and the grid current takes no loop of its own.
    // x moves by a few volts only while the cathode swings by 100
    inline double solve(double veq, double req, double bplus, double neg, double& x, double& ip, bool exact) noexcept
    {
        const double grk = 1.0 / cfg_.rk;
        double lo = minOf(-20.0, veq - bplus - 1.0), hi = 20.0, last = 1e9;
        for (int it = 1;; ++it) {
            if (!(x > lo && x < hi)) x = 0.5 * (lo + hi);
            double vk = veq - x;
            TriodeOut o = triode(*tri_, gain_, bplus - vk, x);
            if (o.ig > 0.0) {   // rare: the cathode is held back, the source gives way
                vk -= req * o.ig;
                const double ig = o.ig, dig = o.dig_dvgk;
                o = triode(*tri_, gain_, bplus - vk, x);
                o.ig = ig;
                o.dig_dvgk = dig;
            }
            const double dvk = -(1.0 + req * o.dig_dvgk);
            double dl;
            const double il = load_->cur.eval(vk, dl);
            // falls steadily with x: less current through rk and load, more from the tube
            const double f = (vk - neg) * grk + il - o.ip - o.ig;
            const double df = (grk + dl + o.dip_dvpk) * dvk - o.dip_dvgk - o.dig_dvgk;
            if (f > 0.0) lo = x; else hi = x;
            double nx = x - f / df;
            // to and fro across a knee without getting closer: halve the bounds
            const bool newton = nx > lo && nx < hi && (it < 4 || std::fabs(nx - x) < 0.5 * last);
            if (!newton) nx = 0.5 * (lo + hi);
            const double step = nx - x;
            last = std::fabs(step);
            ++iterations_;
            if ((newton && last * minOf(10.0, -dvk) < (exact ? 1e-10 : kStep)) || hi - lo < 1e-10 || it >= 80) {
                if (it >= 80) ++nonConverged_;
                x = nx;
                ip = o.ip + (o.dip_dvgk - o.dip_dvpk * dvk) * step;
                // change of vk per volt at the source, with the tubes linearised here
                gainNow_ = (o.dip_dvgk + o.dig_dvgk) / -df;
                return vk + dvk * step;
            }
            x = nx;
        }
    }

    static constexpr double kStep = 0.05;   // volts: the error left is second order in it
    Config cfg_ {};
    CutSource src_ {};
    const TriodeLut* tri_ = nullptr;
    const GridLoadLut* load_ = nullptr;
    Saved s_ {};
    double T_ = 1.0, k_ = 0.0, gc_ = 0.0, req_ = 0.0, gain_ = 1.0, gainNow_ = 1.0;
    int sub_ = 1;
    bool fine_ = false, exact_ = false, restored_ = false;
    long long iterations_ = 0, nonConverged_ = 0;
};

// ---------------------------------------------------------------------------
// Long-tailed pair phase inverter with the speaker feedback / presence
// network (fed to the inverting grid, whose AC return goes to the feedback
// node, and to the bottom of the tail), coupling caps and bias feed of the power tubes, and
// the power tubes' control grid current (blocking distortion).
// Inputs: 0 drive (open-circuit), 1 PI B+, 2 bias voltage, 3 speaker voltage.
// Outputs: 0/1 power tube grid voltages, 2 B+ current.
class PhaseInverterBlock {
public:
    struct Config {
        TriodeModel tube = tubes::k12AT7;
        double ra1 = 100e3, ra2 = 82e3, rTail1 = 470.0, rTail2 = 22e3, rg = 1e6;
        double cin = 1e-9, cg2 = 0.1e-6, cc = 0.1e-6, rBias = 220e3, rStop = 1.5e3;
        double rFb = 820.0, rSh = 47.0, cPres = 0.0, rPres = 25e3;
        // the presence control of the 5F6-A: the pot itself is the shunt of the feedback (rSh is not
        // used then), its wiper goes to ground through the capacitor
        bool presPot = false;
        double kg1a = 1.0, kg1b = 1.0;
        // grid-plate (Miller) capacitance of each triode and the stray
        // capacitance at each plate (wiring, coupling cap to chassis, power
        // tube input): they limit how fast an overdriven inverter can swing,
        // like in the real amp, instead of edges of ~1 us at 1.5 MHz
        double cgp = 1.5e-12, cPlate = 20e-12;
        double cBetween = 0.0;      // small capacitor between the plates (takes off the highest treble)
        // instead of the presence control: a pot and a capacitor in series between the
        // plates (the "cut" of the Vox amps), less resistance takes off more treble
        double cCut = 0.0, rCut = 250e3;
        double gridScale = 1.0;     // power tubes per side; 0: a driver stage follows, no power tube grids here
        double rMaster = 0.0, cMaster = 0.0;   // master pot in front of the inverter, capacitor from its top to the wiper (0 = not here)
        PentodeModel power = tubes::k6V6;
    };

    bool build(const Config& c, double rth, double T) noexcept
    {
        rp_ = mb_ = -1.0;         // set() must re-apply the controls after a rebuild
        cfg_ = c;
        T_ = T;
        rth_ = rth;
        net_.clear(c.rMaster > 0.0 ? static_cast<int>(MT) : static_cast<int>(N));
        net_.V(In, 0, 0);
        vsB_ = net_.V(BP, 0, 1);
        net_.V(BIAS, 0, 2);
        net_.V(SPK, 0, 3);
        if (c.rMaster > 0.0) {
            eRth_ = net_.R(In, MT, potR(rth));
            eMt_ = net_.R(MT, M, 0.5 * c.rMaster);
            eMb_ = net_.R(M, 0, 0.5 * c.rMaster);
            net_.C(MT, M, c.cMaster);
        } else {
            eRth_ = net_.R(In, M, potR(rth));
        }
        net_.C(M, G1, c.cin);
        net_.R(G1, TL, c.rg);
        net_.R(G2, TL, c.rg);
        net_.C(G2, F, c.cg2);   // inverting grid: AC-referenced to the feedback node
        net_.R(K, TL, c.rTail1);
        net_.R(TL, F, c.rTail2);
        net_.R(SPK, F, c.rFb);
        if (c.presPot) {
            ePres_ = net_.R(F, NP, 0.5 * c.rPres);
            ePresLow_ = net_.R(NP, 0, 0.5 * c.rPres);
            net_.C(NP, 0, c.cPres);
            sPres_ = net_.lastState();
        } else {
            net_.R(F, 0, c.rSh);
            if (c.cPres > 0.0) {
                net_.C(F, NP, c.cPres);
                ePres_ = net_.R(NP, 0, c.rPres);
            } else if (c.cCut > 0.0) {
                net_.C(PA, NP, c.cCut);
                ePres_ = net_.R(NP, PB, c.rCut);
            } else {
                net_.R(NP, 0, 1e3);
                ePres_ = -1;
            }
        }
        net_.R(BP, PA, c.ra1);
        net_.R(BP, PB, c.ra2);
        // (only from ~150 kHz on: at lower rates these poles lie above
        // Nyquist, where the trapezoidal rule rings and the loop with the
        // power stage can become unstable; there the inverter stays as before)
        if (T < 1.0 / 150e3) {
            net_.C(PA, G1, c.cgp);
            net_.C(PB, G2, c.cgp);
            net_.C(PA, 0, c.cPlate);
            net_.C(PB, 0, c.cPlate);
        }
        if (c.cBetween > 0.0) net_.C(PA, PB, c.cBetween);
        net_.C(PA, GA, c.cc);
        sOut_[0] = net_.lastState();
        net_.C(PB, GB, c.cc);
        sOut_[1] = net_.lastState();
        net_.R(GA, BIAS, c.rBias);
        net_.R(GB, BIAS, c.rBias);
        net_.R(GA, GAS, c.rStop);
        net_.R(GB, GBS, c.rStop);
        net_.port(PA, K);
        net_.port(G1, K);
        net_.port(PB, K);
        net_.port(G2, K);
        net_.port(GAS, 0);
        net_.port(GBS, 0);
        net_.outVoltage(GAS);
        net_.outVoltage(GBS);
        net_.outCurrent(vsB_);
        dev_.tri[0] = dev_.tri[1] = &TriodeLut::get(c.tube);
        setKg1(1.0);
        dev_.pen = &PentodeLut::get(c.power);
        dev_.gridScale = c.gridScale;
        dk_.setPredictor(kPredictor);
        dk_.setTolerance(kNewtonTol);
        return dk_.compile(net_, T);
    }

    // presence: 0..1 (more = less feedback at high frequencies, or less cut), rth: drive source,
    // master: share of the master pot below its wiper, where there is one
    void set(double presence, double rth, double master = 0.0) noexcept
    {
        const double rp = (cfg_.cCut > 0.0 ? cfg_.rCut * presence : cfg_.rPres * (1.0 - presence)) + 10.0;
        const double mb = cfg_.rMaster * master;
        if (!changed(rp, rp_) && !changed(rth, rth_) && !changed(mb, mb_)) return;
        if (cfg_.presPot) {
            // the cathode current flows through this pot, some 10 V. In the originals the capacitor is charged
            // anew when it is turned, and one hears it scratch. That is left out: it gets its charge at once
            const double all = cfg_.rPres + 20.0;
            if (rp_ > 0.0) dk_.chargeCap(sPres_, (rp_ - rp) / all * tail_ * all * cfg_.rFb / (all + cfg_.rFb));
            net_.setValue(ePresLow_, cfg_.rPres * presence + 10.0);
        }
        rp_ = rp; rth_ = rth; mb_ = mb;
        if (cfg_.rMaster > 0.0) {
            net_.setValue(eMt_, potR(cfg_.rMaster - mb));
            net_.setValue(eMb_, potR(mb));
        }
        if (ePres_ >= 0) net_.setValue(ePres_, rp);
        net_.setValue(eRth_, potR(rth));
        dk_.compile(net_, T_);
    }
    void setKg1(double s) noexcept { dev_.gain[0] = 1.0 / (cfg_.kg1a * s); dev_.gain[1] = 1.0 / (cfg_.kg1b * s); }
    double rebiasKg1(double s, double bplus, double bias) noexcept
    {
        const double u[4] = { 0.0, bplus, bias, 0.0 };
        double d = 0.0;
        dk_.rebias(dev_, u, [&] { setKg1(s); }, 2, &d);
        return -d;
    }

    void initDC(double bplus, double bias) noexcept
    {
        const double u[4] = { 0.0, bplus, bias, 0.0 };
        dk_.initDC(dev_, u);
        cur_ = tail_ = -dk_.dcOutput(2);
        ga_ = dk_.dcOutput(0);
        gb_ = dk_.dcOutput(1);
    }
    inline void process(double vin, double bplus, double bias, double vspk) noexcept
    {
        const double u[4] = { vin, bplus, bias, vspk };
        double y[3];
        dk_.process(dev_, u, y);
        ga_ = y[0];
        gb_ = y[1];
        cur_ = -y[2];
    }
    // both grid voltages after the next step, as far as they can be known before it (see
    // DKBlock::lookAhead), and how much they change with the voltage of the feedback
    void gridsAhead(double vin, double bplus, double bias, double vspk, double (&grid)[2], double (&slope)[2]) noexcept
    {
        const double u[4] = { vin, bplus, bias, vspk };
        const double push[6] = {};
        dk_.lookAhead(dev_, u, 3, push, grid, slope);
    }
    void gridSlope(double (&slope)[2]) const noexcept
    {
        const double push[6] = {};
        dk_.template lookSlope<2, TubeDevice<2, 2>>(3, push, slope);
    }
    double gridA() const noexcept { return ga_; }
    double gridB() const noexcept { return gb_; }
    double current() const noexcept { return cur_; }
    // ---- for the page "Inside the Amp"
    // the current into the grids of the power tubes of a side
    double gridCurrent(int side) const noexcept { return cfg_.gridScale > 0.0 ? dk_.portCurrent(4 + side) : 0.0; }
    // half a tube; returns its plate
    double measure(int side, AmpProbe::TubeSum& sum) const noexcept
    {
        const double ip = dk_.portCurrent(2 * side), ig = dk_.portCurrent(2 * side + 1);
        const double plate = (side ? gb_ : ga_) + cfg_.rStop * dk_.portCurrent(4 + side) + dk_.capVoltage(sOut_[side]);
        const double cathode = plate - dk_.portVoltage(2 * side);
        sum.add(cathode + dk_.portVoltage(2 * side + 1), plate, cathode, ip, ig);
        return plate;
    }
    // what arrives of the speaker's voltage at the foot of the tail: the cathodes less the drop at the two resistors
    // of the tail, through which the currents of both tubes and of the two grid resistors flow
    double tailFoot() const noexcept
    {
        double tail = 0.0;
        for (int k = 0; k < 4; ++k) tail += dk_.portCurrent(k);
        const double plate = ga_ + cfg_.rStop * dk_.portCurrent(4) + dk_.capVoltage(sOut_[0]);
        const double cathode = plate - dk_.portVoltage(0), middle = cathode - cfg_.rTail1 * tail;
        const double leak = (2.0 * (cathode - middle) + dk_.portVoltage(1) + dk_.portVoltage(3)) / cfg_.rg;
        return middle - cfg_.rTail2 * (tail + leak);
    }
    void parts(int side, TubeReading& r) const noexcept
    {
        r.ra = static_cast<float>(side ? cfg_.ra2 : cfg_.ra1);
        r.rk = static_cast<float>(cfg_.rTail1 + cfg_.rTail2);
    }
    bool ok() const noexcept { return dk_.compiled() && dk_.finite(); }
    const DKBlock<10, 6, 4, 3>& dk() const noexcept { return dk_; }
    // samples split into small steps, see DKBlock (setSubSteps() before build())
    using Saved = DKBlock<10, 6, 4, 3>::Saved;
    void setSubSteps(int n) noexcept { dk_.setSubSteps(n); }
    void setFine(bool on) noexcept { dk_.setFine(on, net_); }
    double bend() const noexcept { return dk_.bend(); }
    void save(Saved& o) const noexcept { dk_.save(o); }
    void restore(const Saved& o) noexcept { dk_.restore(o); }
    void setExact(bool on) noexcept { dk_.setExact(on); }   // tests: fully converged solution

private:
    enum { In = 1, M, G1, G2, K, TL, F, NP, BP, PA, PB, GA, GB, GAS, GBS, BIAS, SPK, N = SPK, MT };
    Config cfg_ {};
    Netlist net_;
    DKBlock<10, 6, 4, 3> dk_;
    TubeDevice<2, 2> dev_;
    int vsB_ = 0, eRth_ = 0, ePres_ = -1, ePresLow_ = 0, sPres_ = 0, eMt_ = 0, eMb_ = 0, sOut_[2] = {};
    double T_ = 1.0, rth_ = 0.0, rp_ = -1.0, mb_ = -1.0, cur_ = 0.0, tail_ = 0.0, ga_ = 0.0, gb_ = 0.0;
};

// ---------------------------------------------------------------------------
// push-pull pentode power stage, output transformer and loudspeaker
// ports: 0 Vpk A, 1 Vg2k A, 2 Vpk B, 3 Vg2k B, 4 core voltage (saturation)
struct PowerDevice {
    static constexpr int P = 5;
    const PentodeLut* L = nullptr;
    double gain[2] = { 1.0, 1.0 };       // of the currents, less with age
    double vg1k[2] = { -30.0, -30.0 };   // set before every sample
    double halfT = 0.0, invLm = 0.0, invPhiS = 1.0;
    double phi = 0.0, ePrev = 0.0;
    CoreMemory core;   // hysteresis
    mutable double vgEval[2] = {}, gm[4] = {};   // grid voltages and transconductances of the last evaluation

    static constexpr bool nz(int k, int b) noexcept
    {
        if (k == 4 || b == 4) return k == b;
        return k / 2 == b / 2;
    }
    static constexpr std::array<unsigned, 2> kIdle = { 0x3u, 0xCu };   // plate and screen of a tube that is cut off

    void reset() noexcept { phi = ePrev = 0.0; core.reset(); }
    void commit(const double* v) noexcept
    {
        core.commit(halfT * (v[4] + ePrev));
        phi = (phi + halfT * (v[4] + ePrev)) * (1.0 - 1e-6);   // tiny leak: no drift of the flux memory
        ePrev = v[4];
    }
    void saveInputs(double (&vg)[2], double (&g)[4]) const noexcept
    {
        for (int t = 0; t < 2; ++t) vg[t] = vgEval[t];
        for (int k = 0; k < 4; ++k) g[k] = gm[k];
    }
    void restoreInputs(const double (&vg)[2], const double (&g)[4]) noexcept
    {
        for (int t = 0; t < 2; ++t) vgEval[t] = vg[t];
        for (int k = 0; k < 4; ++k) gm[k] = g[k];
    }
    // see HasPush
    inline double push(int k) const noexcept { return k < 4 ? gm[k] * (vg1k[k / 2] - vgEval[k / 2]) : 0.0; }
    // plates and screens move by hundreds of volts on flat curves (the grid
    // voltages are inputs here); the core voltage is taken as it is
    inline double stepSize(const double* d) const noexcept
    {
        double m = std::fabs(d[4]);
        for (int k = 0; k < 4; ++k) m = maxOf(m, 0.05 * std::fabs(d[k]));
        return m;
    }
    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        const PentodeOutOf<TwoTubes> o = pentodes(*L, gain, Vec2 { vg1k[0], vg1k[1] }, Vec2 { v[1], v[3] }, Vec2 { v[0], v[2] });
        for (int t = 0; t < 2; ++t) {
            const int a = 2 * t, b = a + 1;
            i[a] = o.ip[t];
            i[b] = o.ig2[t];
            vgEval[t] = vg1k[t];
            gm[a] = o.J[2][0][t];
            gm[b] = o.J[1][0][t];
            J[a * P + a] = o.J[2][2][t];
            J[a * P + b] = o.J[2][1][t];
            J[b * P + a] = o.J[1][2][t];
            J[b * P + b] = o.J[1][1][t];
        }
        // core saturation: extra magnetising current (phi/Lm) (phi/phiS)^6, the power that fits
        // the measured transformer of a 2x 6V6 amp (Macak 2011, table 3.5), plus the hysteresis
        const double d = halfT * (v[4] + ePrev), f = phi + d;
        const double r = f * invPhiS, r2 = r * r, r4 = r2 * r2, r6 = r4 * r2;
        double slope;
        i[4] = invLm * f * r6 + core.current(d, slope);
        J[4 * P + 4] = (invLm * 7.0 * r6 + slope) * halfT;
    }
};

class PowerBlock {
public:
    struct Config {
        PentodeModel tube = tubes::k6V6;
        double zpp = 6600.0, rLoad = 8.0;       // plate-to-plate impedance, nominal speaker
        double lmPri = 25.0, leakPri = 12e-3;   // magnetising and leakage inductance (primary, plate to plate)
        double rPri = 120.0, rSec = 0.35;       // copper per primary half, secondary
        double phiS = 0.11;                     // saturation flux (secondary volt-seconds)
        CoreValues core;                        // hysteresis of the iron
        // winding capacitance of each primary half: with the leakage
        // inductance and the reflected load it sets the top end of the transformer (~50 kHz)
        // and limits the flyback spikes when a tube cuts off (without it the
        // plates jumped by kilovolts within one sample)
        double cWind = 1.0e-9;
        double rScreen = 470.0, rScreenBoth = 0.0;   // one at each screen, one in front of both
        double kg1a = 1.0, kg1b = 1.0;
    };

    bool build(const Config& c, const SpeakerValues& sp, double T) noexcept
    {
        cfg_ = c;
        T_ = T;
        net_.clear(N);
        vsP_ = net_.V(CT, 0, 0);
        vsS_ = net_.V(SS, 0, 1);
        net_.R(PA, PAI, c.rPri);
        net_.R(PB, PBI, c.rPri);
        net_.C(PA, CT, c.cWind);
        net_.C(PB, CT, c.cWind);
        const double n2 = std::sqrt(c.zpp / c.rLoad);   // plate-to-plate : secondary
        net_.W(PAI, CT, E, 0.5 * n2);
        net_.W(CT, PBI, E, 0.5 * n2);
        net_.W(S1, 0, E, 1.0);
        net_.L(E, 0, c.lmPri / (n2 * n2));
        net_.R(E, 0, c.core.eddy * c.rLoad);   // core loss
        net_.R(S1, S2, c.rSec);
        net_.L(S2, SP, c.leakPri / (n2 * n2));
        net_.R(SP, 0, 1e4);
        // loudspeaker
        rle_ = sp.rle;
        net_.R(SP, V1, sp.re);
        const int coil = net_.L(V1, V2, sp.le);
        net_.R(V1, V2, sp.rle);
        net_.R(V2, 0, sp.rres);
        const int spring = net_.L(V2, 0, sp.lres);
        const int mass = net_.C(V2, 0, sp.cres);
        sCoil_ = net_.stateOf(coil); sSpring_ = net_.stateOf(spring); sMass_ = net_.stateOf(mass);
        net_.I(SP, V1, 2);   // see SpeakerMotion: 0 for a linear speaker
        net_.I(0, V2, 3);
        motion_.setup(sp);
        const int screens = c.rScreenBoth > 0.0 ? SC : SS;
        if (c.rScreenBoth > 0.0) net_.R(SC, SS, c.rScreenBoth);
        else net_.R(SC, 0, 1.0);   // not used
        net_.R(screens, SA, c.rScreen);
        net_.R(screens, SB, c.rScreen);
        net_.port(PA, 0);
        net_.port(SA, 0);
        net_.port(PB, 0);
        net_.port(SB, 0);
        net_.port(E, 0);
        net_.outVoltage(SP);
        net_.outCurrent(vsP_);
        net_.outCurrent(vsS_);
        dev_.L = &PentodeLut::get(c.tube);
        setKg1(1.0);
        dev_.halfT = 0.5 * T / (dk_.fine() ? dk_.subSteps() : 1);
        dev_.invLm = n2 * n2 / c.lmPri;
        dev_.invPhiS = 1.0 / c.phiS;
        dev_.core.setup(c.core, dev_.invLm, c.phiS);
        dk_.setPredictor(kPredictor);
        dk_.setDamping(true);
        dk_.setTolerance(kNewtonTol);
        return dk_.compile(net_, T);
    }

    void setKg1(double s) noexcept { dev_.gain[0] = 1.0 / (cfg_.kg1a * s); dev_.gain[1] = 1.0 / (cfg_.kg1b * s); }

    // DC: grids at the given voltages, the cathodes are grounded
    // warm: the last operating point is close (outer iterations, bias search)
    void initDC(double bPlate, double bScreen, double vgA, double vgB, bool warm = false) noexcept
    {
        const double u[4] = { bPlate, bScreen, 0.0, 0.0 };
        dev_.reset();   // no flux in the core at the operating point
        dev_.vg1k[0] = vgA;
        dev_.vg1k[1] = vgB;
        if (!dk_.initDC(dev_, u, warm) && warm) dk_.initDC(dev_, u);   // warm start failed: full source stepping
        iP_ = -dk_.dcOutput(1);
        iS_ = -dk_.dcOutput(2);
        spk_ = 0.0;
        motion_.reset();
    }
    inline double process(double vgA, double vgB, double bPlate, double bScreen) noexcept
    {
        dev_.vg1k[0] = vgA;
        dev_.vg1k[1] = vgB;
        const double u[4] = { bPlate, bScreen, motion_.coilSource(), motion_.coneSource() };
        double y[3];
        dk_.process(dev_, u, y);
        spk_ = y[0];
        iP_ = -y[1];
        iS_ = -y[2];
        if (motion_.on()) {
            const double vl = dk_.coilVoltage(sCoil_);
            motion_.step(spk_, dk_.capVoltage(sMass_), dk_.coilCurrent(sCoil_) + vl / rle_, vl,
                         dk_.coilCurrent(sSpring_), 2.0 * dev_.halfT);
        }
        return spk_;
    }
    double speaker() const noexcept { return spk_; }
    static constexpr double kKnee = 15.0;   // V between plate and cathode, about where the plates stop at full power
    // the voltage at the speaker after the next step with these grid voltages, as far as it can
    // be known before it (see DKBlock::lookAhead), and how much it changes when the feedback moves
    // and takes them along (dA, dB)
    double speakerAhead(double vgA, double vgB, double dA, double dB, double bPlate, double bScreen, double& slope) noexcept
    {
        dev_.vg1k[0] = vgA;
        dev_.vg1k[1] = vgB;
        const double u[4] = { bPlate, bScreen, motion_.coilSource(), motion_.coneSource() };
        const double push[5] = { dev_.gm[0] * dA, dev_.gm[1] * dA, dev_.gm[2] * dB, dev_.gm[3] * dB, 0.0 };
        double y[1], dy[1], v[2][5];
        dk_.lookAhead(dev_, u, -1, push, y, dy, v);
        look_[0] = { vgA, dA };
        look_[1] = { vgB, dB };
        // no tube pulls its plate below the knee of its curves, which a straight line knows nothing of
        double share = 1.0;
        for (int k = 0; k < 4; k += 2)
            if (v[1][k] < kKnee && v[0][k] > kKnee) share = minOf(share, (v[0][k] - kKnee) / (v[0][k] - v[1][k]));
        if (share < 1.0) {
            slope = 0.0;
            return spk_ + share * (y[0] - spk_);
        }
        slope = dy[0];
        return y[0];
    }
    // the feedback has moved by so much since then. With grids where they were expected, the next step starts from there
    void feedbackMoved(double by, double vgA, double vgB) noexcept
    {
        const double off = maxOf(std::fabs(vgA - look_[0].vg - by * look_[0].slope), std::fabs(vgB - look_[1].vg - by * look_[1].slope));
        dk_.lookAlong(by, off < 0.02);
    }
    double speakerSlope(double dA, double dB) const noexcept
    {
        const double push[5] = { dev_.gm[0] * dA, dev_.gm[1] * dA, dev_.gm[2] * dB, dev_.gm[3] * dB, 0.0 };
        double dy[1];
        dk_.template lookSlope<1, PowerDevice>(-1, push, dy);
        return dy[0];
    }
    // what the cabinet gets: at a linear speaker the voltage at its terminals
    double acoustic() const noexcept { return motion_.on() ? motion_.acoustic() : spk_; }
    void setSpeakerDrive(double d) noexcept { motion_.setDrive(d, spk_); }
    void restSpeaker(double seconds) noexcept { motion_.rest(seconds); }
    const SpeakerMotion& motion() const noexcept { return motion_; }
    double plateCurrent() const noexcept { return iP_; }
    double screenCurrent() const noexcept { return iS_; }
    // ---- for the page "Inside the Amp"
    double speakerCurrent() const noexcept { return dk_.coilCurrent(sCoil_) + dk_.coilVoltage(sCoil_) / rle_; }
    double flux() const noexcept { return dev_.phi * dev_.invPhiS; }   // 1: the core is saturated
    // one of the tubes of a side
    void measure(int side, double tubes, double grid, double gridCurrent, AmpProbe::PowerSum& sum) const noexcept
    {
        sum.add(grid, dk_.portVoltage(2 * side), dk_.portVoltage(2 * side + 1), dk_.portCurrent(2 * side) / tubes, dk_.portCurrent(2 * side + 1) / tubes, gridCurrent);
    }
    bool ok() const noexcept { return dk_.compiled() && dk_.finite(); }
    const DKBlock<7, 5, 4, 3>& dk() const noexcept { return dk_; }
    // samples split into small steps, see DKBlock (setSubSteps() before build())
    struct Saved { DKBlock<7, 5, 4, 3>::Saved dk; double phi, ePrev, spk, vgEval[2], gm[4]; CoreMemory::State core; SpeakerMotion::Memory motion; };
    void setSubSteps(int n) noexcept { dk_.setSubSteps(n); }
    void setFine(bool on) noexcept
    {
        dk_.setFine(on, net_);
        dev_.halfT = 0.5 * T_ / (dk_.fine() ? dk_.subSteps() : 1);
    }
    double bend() const noexcept { return dk_.bend(); }
    void save(Saved& o) const noexcept { dk_.save(o.dk); o.phi = dev_.phi; o.ePrev = dev_.ePrev; o.spk = spk_; dev_.saveInputs(o.vgEval, o.gm); o.core = dev_.core.state(); o.motion = motion_.memory(); }
    void restore(const Saved& o) noexcept { dk_.restore(o.dk); dev_.phi = o.phi; dev_.ePrev = o.ePrev; spk_ = o.spk; dev_.restoreInputs(o.vgEval, o.gm); dev_.core.setState(o.core); motion_.setMemory(o.motion); }
    void setExact(bool on) noexcept { dk_.setExact(on); }   // tests: fully converged solution

private:
    enum { CT = 1, SS, PA, PB, PAI, PBI, E, S1, S2, SP, V1, V2, SA, SB, SC, N = SC };
    Config cfg_ {};
    Netlist net_;
    DKBlock<7, 5, 4, 3> dk_;
    PowerDevice dev_;
    int vsP_ = 0, vsS_ = 0;
    int sCoil_ = 0, sSpring_ = 0, sMass_ = 0;   // states of the loudspeaker
    struct { double vg = 0.0, slope = 0.0; } look_[2];   // grids, see speakerAhead()
    double T_ = 1.0, iP_ = 0.0, iS_ = 0.0, spk_ = 0.0, rle_ = 1.0;
    SpeakerMotion motion_;
};

// ---------------------------------------------------------------------------
// power supply: full-wave rectifier (tube or silicon), reservoir cap, choke
// or resistor, and the filter chain feeding the screens, phase inverter and
// preamp. The loads are current sinks (from the audio blocks, averaged over
// one base-rate sample). Runs at the base rate.
struct RectifierDevice {
    int type = 0;           // 0: tube (Child law), 1: silicon
    double k = 0.0043;      // tube perveance (A / V^1.5)
    void reset() noexcept {}
    void commit(const double*) noexcept {}
    inline double stepSize(const double*) const noexcept { return 1e9; }   // sharp knee: tolerance only
    inline void eval(const double* v, double* i, double* J) const noexcept
    {
        if (type == 0) {
            constexpr double s = 1.0;
            const double z = v[0] / s;
            const double sp = z > 30.0 ? z : std::log1p(std::exp(z));
            const double sg = 1.0 / (1.0 + std::exp(-z));
            const double w = s * sp;
            const double sw = std::sqrt(w);
            i[0] = k * w * sw;
            J[0] = 1.5 * k * sw * sg + 1e-9;
        } else {
            constexpr double s = 0.03, vf = 0.75, rs = 2.0;
            const double z = (v[0] - vf) / s;
            const double sp = z > 30.0 ? z : std::log1p(std::exp(z));
            const double sg = 1.0 / (1.0 + std::exp(-z));
            i[0] = s * sp / rs;
            J[0] = sg / rs + 1e-9;
        }
    }
};

class PsuBlock {
public:
    struct Config {
        double vPeak = 460.0, rWind = 60.0;
        int rectifier = 0;          // 0 tube, 1 silicon
        double tubeK = 0.0043;
        double c1 = 20e-6, choke = 4.0, rChoke = 100.0, c2 = 20e-6;
        double r23 = 4.7e3, c3 = 20e-6, r34 = 10e3, c4 = 20e-6;
        double mains = 50.0;
    };

    bool build(const Config& c, double fs) noexcept
    {
        cfg_ = c;
        fs_ = fs;
        net_.clear(N);
        net_.V(SRC, 0, 0);
        eRw_ = net_.R(SRC, SR, c.rWind);
        net_.port(SR, N1);
        net_.C(N1, 0, c.c1);
        net_.R(N1, 0, 220e3);
        if (c.choke > 0.0) {
            net_.L(N1, LN, c.choke);
            net_.R(LN, N2, c.rChoke);
        } else {
            net_.R(N1, LN, c.rChoke);
            net_.R(LN, N2, 1.0);
        }
        net_.C(N2, 0, c.c2);
        net_.R(N2, N3, c.r23);
        net_.C(N3, 0, c.c3);
        net_.R(N3, N4, c.r34);
        net_.C(N4, 0, c.c4);
        net_.I(N1, 0, 1);
        net_.I(N2, 0, 2);
        net_.I(N3, 0, 3);
        net_.I(N4, 0, 4);
        net_.outVoltage(N1);
        net_.outVoltage(N2);
        net_.outVoltage(N3);
        net_.outVoltage(N4);
        dev_.type = c.rectifier;
        dev_.k = c.tubeK;
        dk_.setPredictor(0);
        dk_.setTolerance(1e-6);
        phaseInc_ = c.mains / fs;
        phase_ = 0.0;
        rw_ = c.rWind;
        return dk_.compile(net_, 1.0 / fs);
    }

    void setRectifier(int type) noexcept { dev_.type = type; }
    // sag: scales the source resistance (transformer + rectifier)
    void setSourceScale(double s) noexcept
    {
        const double r = cfg_.rWind * s;
        if (!changed(r, rw_)) return;
        rw_ = r;
        net_.setValue(eRw_, r);
        dk_.compile(net_, 1.0 / fs_);
    }
    void setMains(double scale) noexcept { mainsScale_ = scale; }

    // DC operating point with an equivalent DC source voltage (the rectified
    // mains replaced by the DC voltage that gives the same mean reservoir voltage)
    void initDC(double vEq, const double (&load)[4]) noexcept
    {
        const double u[5] = { vEq, load[0], load[1], load[2], load[3] };
        dk_.initDC(dev_, u);
        for (int k = 0; k < 4; ++k) v_[k] = dk_.dcOutput(k);
    }
    double peak() const noexcept { return cfg_.vPeak * mainsScale_; }
    inline void process(const double (&load)[4]) noexcept
    {
        phase_ += phaseInc_;
        if (phase_ >= 1.0) phase_ -= 1.0;
        processSource(cfg_.vPeak * mainsScale_ * std::fabs(std::sin(6.283185307179586 * phase_)), load);
    }
    inline void processSource(double src, const double (&load)[4]) noexcept
    {
        const double u[5] = { src, load[0], load[1], load[2], load[3] };
        double y[4];
        dk_.process(dev_, u, y);
        for (int k = 0; k < 4; ++k) v_[k] = y[k];
    }
    // 0: plates (reservoir), 1: screens, 2: phase inverter / recovery, 3: preamp
    double v(int node) const noexcept { return v_[node]; }
    bool ok() const noexcept { return dk_.compiled() && dk_.finite(); }

private:
    enum { SRC = 1, SR, N1, LN, N2, N3, N4, N = N4 };
    Config cfg_ {};
    Netlist net_;
    DKBlock<6, 1, 5, 4> dk_;
    RectifierDevice dev_;
    int eRw_ = 0;
    double fs_ = 48000.0, phase_ = 0.0, phaseInc_ = 0.001, mainsScale_ = 1.0, rw_ = 0.0;
    double v_[4] = {};
};

} // namespace ckt
} // namespace bf
