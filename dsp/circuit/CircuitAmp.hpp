// Bluesglow – circuit simulation of the amplifiers ("Circuit" engine)
//
// Fender topology (Blackface '65, Texas '64):
//   V1A -> tone stack -> volume/bright -> V1B -> mixer      [one circuit, oversampled]
//   -> spring reverb / tremolo (base rate, in the engine)
//   -> V4B -> master -> LTP phase inverter -> push-pull power tubes
//   -> output transformer -> loudspeaker, speaker feedback to the PI tail
// Marshall/Bassman topology (Brit '62, Tweed '57):
//   V1A -> volume/bright -> channel mixer -> V2A -> cathode follower
//   -> tone stack -> master                                 [one circuit, oversampled]
//   -> spring/tremolo -> PI -> power tubes -> OT -> loudspeaker
// Steel String Singer topology (Steel '79):
//   V1A -> tone stack -> volume/bright -> V1B -> step filters -> V2A
//   -> cathode follower -> mixer                            [one circuit, oversampled]
//   -> spring/tremolo -> master -> PI -> driver (cathode followers, coupled
//   directly to the grids) -> four power tubes -> OT -> loudspeaker
// Carbon '06, close to the Fender topology:
//   V1A -> tone stack with Mid / Deep -> volume/bright -> V1B with local feedback
//   -> divider                                              [one circuit, oversampled]
//   -> spring/tremolo -> mixer stage with local feedback -> master -> PI with a cut
//   control -> four power tubes -> OT -> loudspeaker
// Gold ODS after number 124:
//   V1A -> tone stack -> volume/bright -> V1B               [one circuit, oversampled]
//   (from the middle of the Gain knob on: -> trimmer -> OD1 -> Level -> OD2 -> Ratio, one circuit)
//   -> spring/tremolo -> master -> PI -> four power tubes -> OT -> loudspeaker
// Stack '70, the British 100 W head with two channels, always patched together:
//   V1 bright and V1 normal -> a volume pot each -> V2A -> cathode follower
//   -> tone stack -> master                                 [one circuit, oversampled]
//   -> spring/tremolo -> PI -> four power tubes -> OT -> loudspeaker
// The power supply (rectifier tube or silicon diodes, reservoir cap, choke,
// filter chain) runs at the base rate and feeds every stage, so sag, ripple
// and the interaction between the stages come out of the circuit itself.
//
// Component values follow the classic circuits (AB763, 5F6-A, JTM45, ODS
// style, SSS #002, 1959 and the amp behind the Carbon as far as they are documented), adapted where the plugin offers
// controls the original lacks (master on the non-master amps, presence on the Blackface).
#pragma once

#include "../Filters.hpp"
#include "Blocks.hpp"
#include "SmallSteps.hpp"

#include <cmath>
#include <initializer_list>

namespace bf {
namespace ckt {

struct CircuitControls {
    double treble = 0.5, middle = 0.5, bass = 0.5;   // pot rotation after taper (0..1)
    double volume = 0.5;      // volume pot share after taper
    double volume2 = 0.0;     // Stack: the volume pot of the normal channel, likewise
    double odMix = 0.0, odDrive = 0.0;   // Gold: the relay (0 clean, 1 overdrive) and the Level pot
    double lowFilter = 3.0, highFilter = 3.0;   // Steel: step filters, position 0..5 (in between while switching over)
    double bright = 1.0;      // bright switch: 0 off, 1 on (in between while switching over)
    double mid = 0.0, deep = 0.0;   // Carbon: the other two switches, likewise
    double master = 0.5;      // master pot share after taper
    double presence = 0.5;    // 0..1
    double sag = 0.5;         // 0..1, 0.5 = stock
    double bias = 0.5;        // 0..1, 0.5 = nominal, higher = hotter
    double variac = 0.5;      // 0..1, 0.5 = 100 % mains
    int rectifier = 0;        // 0 tube, 1 silicon
    double tubeAge = 0.0;     // 0 new .. 1 worn out
    double speakerDrive = 0.0;   // travel of the speaker: 0 linear, 1 as the real one, 3 three times as far
};

enum class Topology { Fender, Marshall, Steel, Carbon, Gold, Stack };

struct CircuitVoicing {
    Topology topo = Topology::Fender;
    FenderPreampBlock::Config fin;         // Fender: V1A + stack + volume
    StageValues v1b;                       // Fender: second stage into the mixer
    double mixR = 220e3, mixLoad = 220e3;
    StageValues v4b;                       // Fender: recovery stage into the master; Carbon: mixer stage. Fed from the supply of the preamp
    // Fender: channel mixer at the inverter input. The vibrato channel reaches
    // the PI grid through piMixR, the idle normal channel loads that node with
    // its own mixing resistor plus its plate
    double piMixR = 220e3, piMixLoad = 258e3;
    double masterR = 1e6;                  // Fender: master pot, the load of the recovery stage
    StageValues m1;                        // Marshall: V1A into the volume pot
    CfPreampBlock::Config cf;              // Marshall: mixer + V2A + cathode follower + stack + master
    SteelPreampBlock::Config sp;           // Steel: the whole preamp
    CarbonPreampBlock::Config cb;          // Carbon: the preamp up to the mixer stage
    CutSource cbMix;                       // Carbon: what the grid of the mixer stage sees
    // Carbon: the two halves of the mixer tube (guitar, reverb) meet behind a resistor each;
    // the second one with its plate loads the first
    double mixDry = 205e3, mixWet = 68e3 + 38e3;
    GoldPreampBlock::Config gp;            // Gold: preamp up to V1B
    GoldDriveBlock::Config gd;             // Gold: overdrive channel
    StackPreampBlock::Config st;           // Stack: the whole preamp
    // current of the tubes that are not simulated, in the preamp supply, behind rDecIn and at the screens
    double preLoad = 0.0, inLoad = 0.0, screenLoad = 0.0;
    PhaseInverterBlock::Config pi;
    DriverBlock::Config drv;               // cathode followers between inverter and power tubes
    double fbGain = 1.0;                   // speaker feedback: voltage at its winding, 1 at the 8 ohm one
    // networks that keep the feedback without delay stable, see DirectLoop. Pole in Hz (0: none), gain above it
    struct Lead { double pole = 0.0, high = 1.0; };
    Lead lead[2];
    PowerBlock::Config power;
    double idleMa = 22.0;                  // fixed bias: idle current the bias is set to, for each side of the output stage
    int tubes = 2;                         // power tubes, half of them on each side
    int nativeRect = 0;                    // 0 tube, 1 silicon
    PsuBlock::Config psu;
    // Fender: extra RC decoupling from the preamp node (0 = none) for both halves of
    // V1, whose ripple every later stage amplifies
    double rDecIn = 0.0, cDecIn = 0.0;
    double tubeRectK = 0.0043;
    double vMax = 19.0;                    // speaker peak voltage at full power
};

// the rectifier each amp came with: 0 tube, 1 silicon (Gold ODS, Steel '79, Carbon '06, Stack '70)
constexpr int nativeRectifier(int model) noexcept { return model == 2 || model == 4 || model == 5 || model == 7 ? 1 : 0; }

// The amps after the drawings of the originals: AB763 Deluxe Reverb and Vibroverb, 5F6-A, ODS number 124, JTM45, 1959.
// Two halves of a tube that share a cathode resistor, one of them without signal: twice
// the resistor and half the capacitor give each the same current and corner frequency
inline CircuitVoicing makeCircuitVoicing(int model) noexcept
{
    CircuitVoicing v {};
    v.nativeRect = nativeRectifier(model);
    switch (model) {
    case 1: { // Tweed '57: 5F6-A Bassman, bright channel. 5881 with fixed bias, GZ34
        v.topo = Topology::Marshall;
        v.m1.tube = tubes::k12AY7;
        v.m1.ra = 100e3; v.m1.rk = 2.0 * 820.0; v.m1.ck = 125e-6; v.m1.cc = 20e-9;
        v.m1.rTop = 0.5e6; v.m1.rBot = 0.5e6; v.m1.brightC = 100e-12;
        v.cf.ra = 100e3; v.cf.rk = 820.0; v.cf.ck = 0.0; v.cf.rkCf = 100e3;
        v.cf.st = { 250e-12, 20e-9, 20e-9, 56e3, 250e3, 1e6, 25e3 };
        v.cf.kg1b = 1.02;
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.ra1 = 82e3; v.pi.ra2 = 100e3; v.pi.rTail1 = 470.0; v.pi.rTail2 = 10e3;
        v.pi.cin = 20e-9; v.pi.cc = 0.1e-6; v.pi.rBias = 220e3; v.pi.rStop = 100.0;   // no grid stoppers
        v.pi.cBetween = 47e-12;
        v.pi.rFb = 27e3; v.pi.presPot = true; v.pi.cPres = 0.1e-6; v.pi.rPres = 5e3;
        v.fbGain = 0.5;                             // from the 2 ohm winding
        v.lead[0] = { 192.6e3, 1.847 };
        v.pi.power = tubes::k6L6;
        v.power.tube = tubes::k6L6;
        v.power.zpp = 4000.0; v.power.lmPri = 14.0; v.power.leakPri = 7e-3; v.power.rPri = 60.0;
        v.power.phiS = 0.13;
        v.idleMa = 38.0;
        v.preLoad = 1.65e-3;                        // the other channel's half of V1
        v.psu.vPeak = 482.0; v.psu.rWind = 50.0;
        v.psu.c1 = 40e-6; v.psu.choke = 4.0; v.psu.rChoke = 100.0; v.psu.c2 = 20e-6;
        v.psu.r23 = 4.7e3; v.psu.c3 = 20e-6; v.psu.r34 = 10e3; v.psu.c4 = 8e-6;
        v.vMax = 24.0;
        break;
    }
    case 3: { // Brit '62: JTM45, KT66, GZ34
        v.topo = Topology::Marshall;
        v.m1.ra = 100e3; v.m1.rk = 2.0 * 820.0; v.m1.ck = 125e-6; v.m1.cc = 20e-9;
        v.m1.rTop = 0.5e6; v.m1.rBot = 0.5e6; v.m1.brightC = 100e-12;   // (500 pF in later drawings; two real amps measured: 100 and 190 pF)
        v.cf.ra = 100e3; v.cf.rk = 820.0; v.cf.ck = 0.0; v.cf.rkCf = 100e3;
        v.cf.st = { 270e-12, 20e-9, 20e-9, 56e3, 250e3, 1e6, 25e3 };
        v.cf.mixC = 500e-12;
        v.cf.kg1b = 0.98;
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.ra1 = 82e3; v.pi.ra2 = 100e3; v.pi.rTail1 = 470.0; v.pi.rTail2 = 10e3;
        v.pi.cin = 20e-9; v.pi.cc = 0.1e-6; v.pi.rBias = 220e3; v.pi.rStop = 100.0;   // no grid stoppers
        v.pi.cBetween = 47e-12;
        v.pi.rFb = 27e3; v.pi.presPot = true; v.pi.cPres = 0.1e-6; v.pi.rPres = 5e3;
        v.fbGain = 1.414;                           // from the 16 ohm winding
        v.lead[0] = { 1148e3, 7.76 };
        v.lead[1] = { 1005.7e3, 7.724 };
        v.pi.power = tubes::kKT66;
        v.power.tube = tubes::kKT66;
        v.power.zpp = 7000.0; v.power.lmPri = 35.0; v.power.leakPri = 10e-3; v.power.rPri = 100.0;   // 6.6k at 15 ohm
        v.power.phiS = 0.15; v.power.rScreenBoth = 1e3;
        v.idleMa = 38.0;
        v.preLoad = 1.1e-3;                         // the other channel's half of V1
        v.psu.vPeak = 490.0; v.psu.rWind = 60.0;
        v.psu.c1 = 32e-6; v.psu.choke = 20.0; v.psu.rChoke = 250.0; v.psu.c2 = 32e-6;
        v.psu.r23 = 8.2e3; v.psu.c3 = 16e-6; v.psu.r34 = 10e3; v.psu.c4 = 16e-6;
        v.vMax = 22.0;
        break;
    }
    case 2: { // Gold ODS: number 124 (1984, rebuilt in 1988), 4x 6L6GC, silicon. Switch at Rock, no
              // Mid Boost, trimmer of the overdrive where it was found (100k above ground)
        v.topo = Topology::Gold;
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.rMaster = 1e6; v.pi.cMaster = 15e-12;
        v.pi.ra1 = 112.5e3; v.pi.ra2 = 122.5e3; v.pi.rTail1 = 820.0; v.pi.rTail2 = 24e3;   // 110k and 120k with a 5k trimmer
        v.pi.cin = 20e-9; v.pi.cc = 0.1e-6; v.pi.rBias = 220e3; v.pi.rStop = 2.55e3;       // 5.1k per tube
        v.pi.rFb = 4.7e3; v.pi.rSh = 390.0; v.pi.cPres = 1e-6; v.pi.rPres = 2e3;
        v.fbGain = 0.7071;                          // from the 4 ohm winding
        v.lead[0] = { 817.9e3, 7.7 };
        v.pi.gridScale = 2.0;
        v.pi.power = tubes::k6L6;
        v.power.tube = tubes::k6L6;
        v.power.kg1a = 0.5; v.power.kg1b = 0.5;     // two tubes per side
        v.power.zpp = 2000.0; v.power.lmPri = 14.0; v.power.leakPri = 4e-3; v.power.rPri = 32.0;   // Twin Reverb iron
        v.power.cWind = 1.8e-9; v.power.rSec = 0.25; v.power.rScreen = 235.0;                     // 470 ohms per tube
        v.power.phiS = 0.24;
        v.idleMa = 76.0;                            // 38 mA per tube
        v.tubes = 4;
        v.psu.vPeak = 462.0; v.psu.rWind = 14.0;
        v.psu.c1 = 150e-6; v.psu.choke = 4.0; v.psu.rChoke = 100.0; v.psu.c2 = 20e-6;
        v.psu.r23 = 2.2e3; v.psu.c3 = 20e-6; v.psu.r34 = 22e3; v.psu.c4 = 20e-6;
        v.rDecIn = 2.2e3; v.cDecIn = 20e-6;
        v.inLoad = 1.8e-3;                          // the FET input
        v.vMax = 36.0;
        break;
    }
    case 4: { // Steel '79: Steel String Singer #002 style, 100 W clean, 4x 6L6GC, driver stage
        // From the discussions of the amp by people who measured or rebuilt it: the order
        // of the stages, 100k plates, 100 ohm feedback tails, pots 250k/100k/250k, volume 1M, 360p
        // treble cap, filter caps 150p-10n and resistors 39k-390k, inverter 820R + 18k + 270R
        // with 2.7k feedback, follower driver with 100k to a negative supply, 12AX7 all
        // over, plates at 440 V, driver 379 V, V1 supply 298 V, fixed bias 30-35 mA.
        // Not documented and chosen here: bass and mid cap, the wiring of the filters in
        // detail, mixer level, transformer data (Twin Reverb iron), presence
        v.topo = Topology::Steel;
        v.sp.st = { 360e-12, 0.1e-6, 22e-9, 100e3, 250e3, 250e3, 100e3 };
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.ra1 = 100e3; v.pi.ra2 = 110e3; v.pi.rTail1 = 820.0; v.pi.rTail2 = 18e3;
        v.pi.cin = 20e-9; v.pi.cc = 0.1e-6; v.pi.rBias = 220e3; v.pi.cBetween = 68e-12;
        v.pi.rFb = 2.7e3; v.pi.rSh = 270.0; v.pi.cPres = 1e-6; v.pi.rPres = 2e3;
        v.lead[0] = { 526.1e3, 7.886 };
        v.pi.gridScale = 0.0;
        v.pi.power = tubes::k6L6;
        v.drv.on = true;
        v.power.tube = tubes::k6L6;
        v.power.kg1a = 0.5; v.power.kg1b = 0.5;     // two tubes per side
        v.power.zpp = 2000.0; v.power.lmPri = 14.0; v.power.leakPri = 4e-3; v.power.rPri = 32.0;
        v.power.cWind = 1.8e-9; v.power.rSec = 0.25; v.power.rScreen = 235.0;
        v.power.phiS = 0.24;
        v.idleMa = 70.0;                            // 35 mA per tube
        v.tubes = 4;
        v.psu.vPeak = 462.0; v.psu.rWind = 12.0;
        v.psu.c1 = 100e-6; v.psu.choke = 4.0; v.psu.rChoke = 60.0; v.psu.c2 = 50e-6;
        v.psu.r23 = 4.7e3; v.psu.c3 = 20e-6; v.psu.r34 = 10e3; v.psu.c4 = 20e-6;
        v.vMax = 35.0;
        break;
    }
    case 5: { // Carbon '06: after a boutique 100 W single channel amp of 2006, 4x 6L6GC, silicon
        // From photos of the original, the layouts drawn from it and people who built it: 100k
        // plates and 1.5k / 5u cathodes all over, blackface tone stack (slope 100k, treble 1n and
        // 330p in series, bass 0.1u, mid 47n, pots 250k/100k/250k with 1.5k at the bass),
        // volume 1M, 220k || 500p into V1B, divider 1M / 68k, mixer stage with 220k at the grid and
        // 10M local feedback, cut control 250k + 4.7n between the inverter outputs, feedback
        // 12k from 8 ohm to 390 ohm, inverter plates 100k and 110k, supply 110u, 2.2k, 22k,
        // 2.2k with 20u each, plates 440 V, V1 plates 180 V, idle 29 mA per tube.
        // Not documented and chosen here: what exactly Mid and Deep switch, the bright cap, the
        // value of V1B's local feedback, the tail of the inverter, transformer data
        v.topo = Topology::Carbon;
        v.cb.st = { 1e-9, 0.1e-6, 47e-9, 100e3, 250e3, 250e3, 100e3 };
        v.v4b.ra = 100e3; v.v4b.rk = 1.5e3; v.v4b.ck = 5e-6; v.v4b.cc = 22e-9; v.v4b.rFb = 10e6;
        v.cbMix = { 68e3 + 220e3, 20e6, 22e-9 };     // the divider is resistive: 288k with and without its capacitor
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.ra1 = 100e3; v.pi.ra2 = 110e3; v.pi.rTail1 = 470.0; v.pi.rTail2 = 22e3;
        v.pi.cin = 20e-9; v.pi.cc = 0.1e-6; v.pi.rBias = 220e3; v.pi.rStop = 750.0;
        v.pi.rFb = 12e3; v.pi.rSh = 390.0; v.pi.cCut = 4.7e-9; v.pi.rCut = 250e3;
        v.pi.gridScale = 2.0;                       // two tubes per side, their stoppers in parallel
        v.pi.power = tubes::k6L6;
        v.power.tube = tubes::k6L6;
        v.power.kg1a = 0.5; v.power.kg1b = 0.5;
        v.power.zpp = 2400.0; v.power.lmPri = 16.0; v.power.leakPri = 4e-3; v.power.rPri = 32.0;
        v.power.cWind = 1.8e-9; v.power.rSec = 0.25; v.power.rScreen = 235.0;
        v.power.phiS = 0.24;
        v.idleMa = 58.0;                            // 29 mA per tube
        v.tubes = 4;
        v.psu.vPeak = 460.0; v.psu.rWind = 14.0;
        v.psu.c1 = 110e-6; v.psu.choke = 4.0; v.psu.rChoke = 80.0; v.psu.c2 = 20e-6;
        v.psu.r23 = 2.2e3; v.psu.c3 = 20e-6; v.psu.r34 = 22e3; v.psu.c4 = 20e-6;
        v.rDecIn = 2.2e3; v.cDecIn = 20e-6;
        v.preLoad = 3.3e-3;                         // both halves of the send / return tube, the reverb half of the mixer
        v.vMax = 36.0;
        break;
    }
    case 6: { // Texas '64: AB763 Vibroverb, vibrato channel. 6L6GC with fixed bias, GZ34, one 15" speaker
        v.topo = Topology::Fender;
        v.fin.rk = 1.5e3; v.fin.ck = 25e-6;
        v.fin.brightC = 120e-12;
        v.fin.st = { 250e-12, 0.1e-6, 47e-9, 100e3, 250e3, 250e3, 21.2e3 };   // (middle: 6.8k fixed in the original, here at 5)
        v.v1b.ra = 100e3; v.v1b.rk = 2.0 * 820.0; v.v1b.ck = 12.5e-6; v.v1b.cc = 20e-9;
        v.mixR = 3.3e6; v.mixLoad = 150e3; v.fin.mixC = 10e-12; v.fin.rSend = 1e6;   // as in the Blackface
        v.v4b.ra = 100e3; v.v4b.rk = 2.0 * 820.0; v.v4b.ck = 12.5e-6; v.v4b.cc = 0.1e-6;
        v.masterR = 50e3;                           // in the place of the pot for the intensity of the tremolo
        v.piMixR = 220e3; v.piMixLoad = 220e3 + 38e3;
        v.pi.ra1 = 82e3; v.pi.ra2 = 100e3;
        v.pi.rFb = 820.0; v.pi.rSh = 47.0; v.pi.cPres = 4.7e-6; v.pi.rPres = 1e3;   // (no presence control in the original)
        v.pi.power = tubes::k6L6;
        v.power.tube = tubes::k6L6;
        v.power.zpp = 4000.0; v.power.lmPri = 14.0; v.power.leakPri = 7e-3; v.power.rPri = 60.0;
        v.power.phiS = 0.13;
        v.idleMa = 38.0;
        v.preLoad = 4.2e-3;                         // both halves of the normal channel, the reverb recovery
        v.screenLoad = 5.0e-3;                      // reverb driver, tremolo
        v.psu.vPeak = 517.0; v.psu.rWind = 60.0;
        v.psu.c1 = 40e-6; v.psu.choke = 4.0; v.psu.rChoke = 100.0; v.psu.c2 = 20e-6;
        v.psu.r23 = 1e3; v.psu.c3 = 20e-6; v.psu.r34 = 4.7e3; v.psu.c4 = 20e-6;
        v.vMax = 25.0;
        break;
    }
    case 7: { // Stack '70: 1959 "Super Lead", drawing of July 1970, both channels. 4x EL34, silicon
        v.topo = Topology::Stack;
        v.pi.tube = tubes::k12AX7;
        v.pi.cgp = 1.7e-12;
        v.pi.ra1 = 82e3; v.pi.ra2 = 100e3; v.pi.rTail1 = 470.0; v.pi.rTail2 = 10e3;
        v.pi.cin = 22e-9; v.pi.cc = 22e-9; v.pi.rBias = 220e3; v.pi.rStop = 2.8e3;   // 5.6k per tube
        v.pi.cBetween = 47e-12;
        v.pi.rFb = 47e3; v.pi.presPot = true; v.pi.cPres = 0.1e-6; v.pi.rPres = 5e3;
        v.fbGain = 1.0;
        v.pi.gridScale = 2.0;
        v.pi.power = tubes::kEL34;
        v.power.tube = tubes::kEL34;
        v.power.kg1a = 0.5; v.power.kg1b = 0.5;     // two tubes per side
        v.power.zpp = 1700.0; v.power.lmPri = 16.0; v.power.leakPri = 4e-3; v.power.rPri = 16.0;
        v.power.cWind = 1.8e-9; v.power.rSec = 0.25; v.power.rScreen = 500.0;                     // 1k per tube
        v.power.phiS = 0.19;
        v.idleMa = 72.0;                            // 36 mA per tube
        v.tubes = 4;
        v.psu.vPeak = 495.0; v.psu.rWind = 12.0;
        v.psu.c1 = 50e-6; v.psu.choke = 3.0; v.psu.rChoke = 110.0; v.psu.c2 = 50e-6;
        v.psu.r23 = 20e3; v.psu.c3 = 100e-6; v.psu.r34 = 10e3; v.psu.c4 = 50e-6;
        v.vMax = 40.0;
        break;
    }
    default: { // Blackface '65: AB763 Deluxe Reverb, vibrato channel. 6V6 with fixed bias, GZ34
        v.topo = Topology::Fender;
        v.fin.rk = 1.5e3; v.fin.ck = 25e-6;
        v.fin.brightC = 47e-12;
        v.fin.st = { 250e-12, 0.1e-6, 47e-9, 100e3, 250e3, 250e3, 21.2e3 };   // (middle: 6.8k fixed in the original, here at 5)
        v.v1b.ra = 100e3; v.v1b.rk = 2.0 * 820.0; v.v1b.ck = 12.5e-6; v.v1b.cc = 20e-9;
        // V1B feeds the reverb driver and, through 3.3M || 10p, the grid of the third stage, which has
        // 220k to ground and 470k to the reverb pot
        v.mixR = 3.3e6; v.mixLoad = 150e3; v.fin.mixC = 10e-12; v.fin.rSend = 1e6;
        v.v4b.ra = 100e3; v.v4b.rk = 2.0 * 820.0; v.v4b.ck = 12.5e-6; v.v4b.cc = 0.1e-6;
        v.masterR = 50e3;                           // in the place of the pot for the intensity of the tremolo
        v.piMixR = 220e3; v.piMixLoad = 220e3 + 38e3;   // 220k per channel, V2A plate ~38k
        v.pi.ra1 = 82e3; v.pi.ra2 = 100e3;
        v.pi.rFb = 820.0; v.pi.rSh = 47.0; v.pi.cPres = 4.7e-6; v.pi.rPres = 1e3;   // (no presence control in the original)
        v.pi.kg1b = 1.02;
        v.power.kg1b = 0.985;
        v.power.leakPri = 15e-3;
        v.idleMa = 22.0;
        v.preLoad = 2.7e-3;                         // both halves of the normal channel, the reverb recovery
        v.screenLoad = 4.7e-3;                      // reverb driver, tremolo
        v.psu.vPeak = 464.0; v.psu.rWind = 70.0;
        v.psu.c1 = 32e-6; v.psu.choke = 4.0; v.psu.rChoke = 165.0; v.psu.c2 = 16e-6;
        v.psu.r23 = 10e3; v.psu.c3 = 16e-6; v.psu.r34 = 10e3; v.psu.c4 = 16e-6;
        v.vMax = 19.0;
        break;
    }
    }
    return v;
}

// build every table the amps use up front (constructor / prepare), so a
// model switch on the audio thread never has to compute one
inline void prebuildTables()
{
    for (const TriodeModel* t : { &tubes::k12AX7, &tubes::k12AT7, &tubes::k12AY7 }) TriodeLut::get(*t);
    for (const PentodeModel* p : { &tubes::k6V6, &tubes::k6L6, &tubes::kKT66, &tubes::kEL34 }) PentodeLut::get(*p);
    DriverBlock::load(DriverBlock::Config {});
}

// Travel of the driver measured by Yeh, Bank and Karjalainen, "Nonlinear Modeling of a Guitar Amplifier
// Loudspeaker" (DAFx 2008), fitted under their conditions: open back, 8 ohm, resonance at 71.2 Hz with 117 ohm,
// Qts 0.64, 22 V. Second and third harmonic at 70, 100, 140 and 200 Hz within 4 dB. scale: a speaker with less
// linear travel (0.8 = the same distortion at 80 % of the travel). share: part of the stiffness that belongs to
// the suspension; the air in a closed cabinet adds a linear spring.
struct SpeakerTravel { double asym, stiff, limit, gap, rest; };
inline SpeakerTravel measuredTravel(double scale = 1.0, double share = 1.0) noexcept
{
    return { 0.117 / scale * share, 0.065 / (scale * scale) * share, 13.0 * scale / std::sqrt(std::sqrt(share)), 4.55 * scale, -0.41 * scale };
}

// Travel of a British 12" ceramic speaker with a 1.75" coil and paper surround, fitted to a laser measurement
// (V. Dickason, Test Bench, audioXpress: force factor and stiffness over +-5 mm, within 4 % and 11 %). share: as above
inline SpeakerTravel greenTravel(double share) noexcept
{
    return { 0.083 * share, 0.042 * share, 7.4 / std::sqrt(std::sqrt(share)), 6.25, -1.4 };
}

// Loudspeakers of the cabinet types, normalised to 8 ohm. Impedance after measured curves (docs/audit-originals.md),
// force factor and winding height from data sheets: open back an early 12" ceramic with paper surround and less
// linear travel, tweed a small 10" one. The free resonance of the drivers in the closed cabinets: 75 Hz.
// The heating is an assumption: typical thermal resistances of 1" to 1.5" voice coils
struct SpeakerType {
    double fs, zmax, q;        // resonance: Hz, ohms at the peak, quality
    double le, rle;            // the coil at high frequencies
    double count, bl, heat;    // see SpeakerValues, of one speaker; heat in K per watt
    SpeakerTravel travel;
};
inline SpeakerType speakerType(int cab) noexcept
{
    switch (cab) {
    case 2: return { 85.0, 55.0, 6.0, 1.45e-3, 30.0, 2.0, 10.4, 2.2, measuredTravel(0.9) };          // 2x12 open back
    case 3: return { 110.0, 70.0, 9.0, 0.88e-3, 20.0, 4.0, 7.5, 3.2, measuredTravel(0.75) };         // 4x10 tweed
    case 4: return { 120.0, 52.0, 5.0, 1.45e-3, 30.0, 1.0, 12.0, 1.8, measuredTravel(1.0, 0.39) };   // 1x12 closed back
    case 6: return { 88.0, 55.0, 5.0, 1.45e-3, 30.0, 2.0, 11.8, 2.0, measuredTravel(0.94, 0.73) };   // 2x12 oval back
    case 7: return { 115.0, 45.0, 5.0, 1.0e-3, 16.5, 4.0, 10.5, 2.2, greenTravel(0.425) };           // 4x12 closed back
    case 8: return { 45.0, 60.0, 2.0, 0.6e-3, 16.0, 1.0, 20.0, 1.0, measuredTravel(0.85) };          // 1x15 open back: coil and gap both 7.1 mm long
    default: return { 95.0, 55.0, 6.0, 1.45e-3, 30.0, 1.0, 10.4, 2.2, measuredTravel(0.9) };         // 1x12 open back (also off / user IR)
    }
}
inline SpeakerValues makeSpeaker(int cab) noexcept
{
    const SpeakerType t = speakerType(cab);
    SpeakerValues s {};
    s.re = 6.2;
    s.le = t.le;
    s.rle = t.rle;
    s.rres = t.zmax - s.re;
    const double w = 2.0 * 3.141592653589793 * t.fs;
    s.lres = s.rres / (w * t.q);
    s.cres = 1.0 / (w * w * s.lres);
    s.bl = t.bl * std::sqrt(t.count);
    s.asym = t.travel.asym;
    s.stiff = t.travel.stiff;
    s.limit = t.travel.limit;
    s.gap = t.travel.gap;
    s.rest = t.travel.rest;
    s.induct = 0.04;
    s.heat = t.heat / t.count;
    s.heatTime = 4.0;
    return s;
}

class CircuitAmp {
public:
    // builds all circuits for the model and settles them at their operating
    // point (supply included). Not real-time cheap (a few ms): for the audio
    // thread use begin() + settleStep() instead.
    void prepare(double fsBase, int factor, int model, int cab, const CircuitControls& c) noexcept
    {
        begin(fsBase, factor, model, cab, c);
        while (settling()) settleStep(1 << 30);
    }

    // real-time friendly preparation: begin() builds the circuits (cheap) and
    // plans the settling, settleStep() then runs it in slices of about
    // `budget` supply steps (~0.1 us each). preamp()/power() must not be
    // called while settling() is true.
    void begin(double fsBase, int factor, int model, int cab, const CircuitControls& c) noexcept
    {
        fs_ = fsBase;
        factor_ = factor;
        model_ = model;
        cab_ = cab;
        v_ = makeCircuitVoicing(model);
        const double T = 1.0 / (fsBase * factor);
        shownK_ = 1.0 / (0.025 * fsBase);
        fb_ = 0.0;
        T_ = T;
        direct_.setup(v_.lead, T);
        ok_ = true;
        // small steps: 3 at the normal rate (4 up to 9.0: a third more work at the bends, no less aliasing),
        // 2 at the high one (with more work allowed), none in Eco, which is there for slow CPUs
        const double rate = fsBase * factor;
        sub_ = rate < 150e3 ? 1 : (rate < 300e3 ? 3 : 2);
        for (BendGate* g : { &finStep_.gate, &cfStep_.gate, &spStep_.gate, &cbStep_.gate, &gpStep_.gate, &gdStep_.gate, &stStep_.gate, &pwGate_ }) g->setup(T, rate < 300e3 ? 1.0 : 1.5);
        fin_.setSubSteps(sub_); cf_.setSubSteps(sub_);
        v4b_.setSubSteps(sub_); pi_.setSubSteps(sub_); power_.setSubSteps(sub_);
        sp_.setSubSteps(sub_); cb_.setSubSteps(sub_); gp_.setSubSteps(sub_); gd_.setSubSteps(sub_); st_.setSubSteps(sub_); drvA_.setSubSteps(sub_); drvB_.setSubSteps(sub_);
        pwFine_ = finStep_.fine = cfStep_.fine = spStep_.fine = cbStep_.fine = gpStep_.fine = gdStep_.fine = stStep_.fine = false;
        if (v_.topo == Topology::Fender) {
            ok_ &= fin_.build(v_.fin, v_.v1b, v_.mixR, v_.mixLoad, T);
            // behind the mixer node: V1B's plate (rp || ra), coupling cap, mixing resistors
            const CutSource mixer = { v_.mixLoad, 0.4 * v_.v1b.ra + v_.mixR, v_.v1b.cc };
            ok_ &= v4b_.build(v_.v4b, mixer, T);
        } else if (v_.topo == Topology::Marshall) {
            ok_ &= cf_.build(v_.m1, v_.cf, 34e3, T);
        } else if (v_.topo == Topology::Carbon) {
            ok_ &= cb_.build(v_.cb, T);
            ok_ &= v4b_.build(v_.v4b, v_.cbMix, T);
        } else if (v_.topo == Topology::Gold) {
            ok_ &= gp_.build(v_.gp, T);
            ok_ &= gd_.build(v_.gd, T);
        } else if (v_.topo == Topology::Stack) {
            ok_ &= st_.build(v_.st, T);
        } else {
            ok_ &= sp_.build(v_.sp, T);
        }
        if (v_.drv.on) {
            // behind the inverter: its plate resistor, the coupling cap, the grid leak
            const CutSource plate = { v_.pi.rBias, 0.6 * v_.pi.ra1, v_.pi.cc };
            ok_ &= drvA_.build(v_.drv, plate, T);
            ok_ &= drvB_.build(v_.drv, plate, T);
        }
        ok_ &= pi_.build(v_.pi, 100e3, T);
        ok_ &= power_.build(v_.power, makeSpeaker(cab), T);
        v_.psu.rectifier = v_.nativeRect;
        v_.psu.tubeK = v_.tubeRectK;
        ok_ &= psu_.build(v_.psu, fsBase);
        decIn_.setup(v_.rDecIn, v_.cDecIn, T);
        for (LoadHold* h : { &holdIn_, &holdOd_, &holdPre_, &holdPi_ }) { h->setup(0.4, T); h->clear(); }
        ageScale_ = -1.0;   // re-applied by setControls (the builds reset it)
        opPos_ = 0; opCount_ = 1;   // settling from here on: levels start at their values, nothing glides there from the last sound
        setControls(c);
        planSettle();
    }

    bool settling() const noexcept { return opPos_ < opCount_; }

    // runs the settling for about `budget` supply steps. Returns what is left of the
    // budget: negative after an expensive step, to be saved up before the next call
    int settleStep(int budget) noexcept
    {
        while (opPos_ < opCount_ && budget > 0) {
            Op& op = ops_[opPos_];
            switch (op.type) {
            case OpSetNominal: {
                CircuitControls nominal = actual_;
                nominal.variac = 0.5;
                nominal.tubeAge = 0.0;
                nominal.bias = 0.5;
                nominal.rectifier = v_.nativeRect;
                setControls(nominal);
                break;
            }
            case OpSetActual: setControls(actual_); break;
            case OpInitLoads:
                load_[0] = v_.idleMa * 2e-3;
                load_[1] = 0.1 * load_[0];
                load_[2] = 3e-3;
                load_[3] = 3e-3;
                break;
            case OpVEqFirst: vEq_ = psu_.peak() * 0.95; break;
            case OpPsuDC:
                psu_.initDC(vEq_, load_);
                dcRef_ = psu_.v(0);
                break;
            case OpSupply: {
                // sliced settleSupply(): constant loads, ripple-averaged result
                if (supK_ == 0) {
                    supN_ = static_cast<int>(op.arg * fs_);
                    supAvg_ = static_cast<int>(0.04 * fs_);   // two mains cycles
                    for (double& a : supAcc_) a = 0.0;
                }
                const int start = supK_;
                const int end = supN_ - supK_ < budget ? supN_ : supK_ + budget;
                for (; supK_ < end; ++supK_) {
                    psu_.process(load_);
                    if (supK_ >= supN_ - supAvg_)
                        for (int j = 0; j < 4; ++j) supAcc_[j] += psu_.v(j);
                }
                budget -= supK_ - start;
                if (supK_ < supN_) return budget;   // used up, continue next time
                bPlate_ = supAcc_[0] / supAvg_;
                bScreen_ = supAcc_[1] / supAvg_;
                bPi_ = supAcc_[2] / supAvg_;
                bPre_ = supAcc_[3] / supAvg_;
                supK_ = 0;
                break;
            }
            case OpVEqUpdate: vEq_ += bPlate_ - dcRef_; break;
            case OpInitBlocks: initBlocks(op.arg > 0.5); budget -= 3000; break;
            case OpFinish:
                rest_ = { true, { bPlate_, bScreen_, bPi_, bPre_ }, { load_[0], load_[1], load_[2], load_[3] } };
                if (probe_ != nullptr) startMeasuring();
                avg_[0] = bPlate_; avg_[1] = bScreen_; avg_[2] = bPi_; avg_[3] = bPre_;
                resetPreHistory();
                fadeIn_ = 0.0;
                fadeInc_ = 1.0 / (0.3 * fs_);
                avgK_ = 1.0 - std::exp(-1.0 / (0.05 * fs_));
                plateAcc_ = screenAcc_ = piAcc_ = mixAcc_ = preCurAcc_ = 0.0;
                osCount_ = preCount_ = 0;
                fb_ = 0.0;
                direct_.reset();
                loopError_ = 0.0;
                resetSteps();
                for (LoadHold* h : { &holdIn_, &holdOd_, &holdPre_, &holdPi_ }) h->clear();
                break;
            }
            budget -= 50;
            ++opPos_;
        }
        return budget;
    }

    // loudspeaker type changed: rebuilds the power stage only
    void setCabinet(int cab) noexcept
    {
        if (cab == cab_) return;
        const SpeakerValues a = makeSpeaker(cab_), b = makeSpeaker(cab);
        if (settling()) {   // not settled yet: rebuild and start the settling over
            cab_ = cab;
            ok_ &= power_.build(v_.power, b, 1.0 / (fs_ * factor_));
            planSettle();
            return;
        }
        cab_ = cab;
        if (a.rres == b.rres && a.lres == b.lres && a.cres == b.cres && a.bl == b.bl)
            return;   // same loudspeaker
        ok_ &= power_.build(v_.power, b, 1.0 / (fs_ * factor_));
        power_.setKg1(ageScale_);
        fb_ = 0.0;
        direct_.reset();
        loopError_ = 0.0;
        // the loudspeaker does not move the operating point: bias and supply stay
        const double vg = v_.drv.on ? drvA_.grid() : biasV_;
        power_.initDC(bPlate_, bScreen_, vg, vg);
        initPowerStage();
    }

    // once per control interval of the host engine
    static constexpr int kControlInterval = 32;   // base samples
    void setControls(const CircuitControls& c) noexcept
    {
        const CircuitControls was = c_;
        c_ = c;
        if (c.variac != was.variac || c.bias != was.bias || c.tubeAge != was.tubeAge || c.sag != was.sag || c.rectifier != was.rectifier) {
            rest_.known = false;   // the voltages at rest are others now
            if (probe_ != nullptr) probe_->now.restKnown = false;
        }
        // A volume pot goes to a new place in one step, and while it is turned quickly such steps are heard as a buzz at
        // the rate of the control intervals. So the preamp gets there in a few smaller ones
        const double jump = maxOf(maxOf(std::fabs(c.volume - was.volume), std::fabs(c.volume2 - was.volume2)), std::fabs(c.odDrive - was.odDrive));
        pots_ = c;
        potStep_ = {};
        potSteps_ = 0;
        if (!settling() && jump > kPotJump) {
            const int steps = jump > 5.0 * kPotJump ? 8 : 4;   // with 8 of them the buzz lies above the range of a guitar speaker
            const double k = 1.0 / steps;
            potStep_ = { k * (c.volume - was.volume), k * (c.volume2 - was.volume2), k * (c.odDrive - was.odDrive) };
            pots_.volume = was.volume + potStep_.volume;
            pots_.volume2 = was.volume2 + potStep_.volume2;
            pots_.odDrive = was.odDrive + potStep_.odDrive;
            potSteps_ = steps - 1;
            potEvery_ = kControlInterval * factor_ / steps;
            potWait_ = potEvery_;
        }
        turnPreamp();
        if (v_.topo == Topology::Fender) {
            const double top = v_.masterR * (1.0 - c.master), bot = v_.masterR * c.master;
            // master wiper -> mixing resistor -> node loaded by the other channel
            const double chain = v_.piMixR + v_.piMixLoad;
            v4b_.set(top, bot * chain / (bot + chain + 1e-9));
            const double src = 0.6 * v_.v4b.ra + top;
            const double rw = src * bot / (src + bot + 1e-9);   // unloaded wiper
            piMixAtt_ = v_.piMixLoad / chain;
            pi_.set(c.presence, (rw + v_.piMixR) * v_.piMixLoad / (rw + chain));
        } else if (v_.topo == Topology::Marshall) {
            pi_.set(c.presence, cf_.outputR());
        } else if (v_.topo == Topology::Carbon) {
            // plate -> mixDry -> node loaded by the reverb half -> master pot -> inverter, as one
            // divider with the same load for the plate and the same voltage at the wiper
            const double node = v_.mixWet * 1e6 / (v_.mixWet + 1e6);
            v4b_.set(v_.mixDry + node * (1.0 - c.master), node * c.master);
            const double src = 0.6 * v_.v4b.ra + v_.mixDry;
            const double top = src * v_.mixWet / (src + v_.mixWet) + 1e6 * (1.0 - c.master), bot = 1e6 * c.master;
            piMixAtt_ = 1.0;
            pi_.set(c.presence, top * bot / (top + bot + 1e-9));
        } else if (v_.topo == Topology::Gold) {
            piMixAtt_ = 1.0;
            pi_.set(c.presence, v_.gd.rSource + c.odMix * (gd_.outputR() - v_.gd.rSource), c.master);
        } else if (v_.topo == Topology::Stack) {
            pi_.set(c.presence, st_.outputR());
        } else {
            // master pot (1M) behind the mixer node, whose load already contains it
            const double top = 1e6 * (1.0 - c.master) + sp_.outputR(), bot = 1e6 * c.master;
            piMixAtt_ = c.master;
            pi_.set(c.presence, top * bot / (top + bot + 1e-9));
        }
        psu_.setSourceScale(0.4 + 1.2 * c.sag);
        psu_.setRectifier(c.rectifier);
        mains_ = c.variac < 0.5 ? 0.8 + 0.4 * c.variac : 1.0 + 0.2 * (c.variac - 0.5);
        psu_.setMains(mains_);
        const double age = 1.0 + 0.8 * c.tubeAge;
        // worn tubes change every operating point: done plainly this thumps
        // through all coupling and bypass capacitors, so the blocks are
        // re-biased with their capacitor states shifted (after a build: plain)
        if (age != ageScale_) {
            const bool rebias = ageScale_ > 0.0 && !settling();
            ageScale_ = age;
            applyAge(rebias);
        }
        biasV_ = biasNom_ * mains_ * (1.0 - 0.2 * (c.bias - 0.5));
        // levels in the signal path: the way there takes one control interval
        const int glide = settling() ? 0 : kControlInterval * factor_;
        odMix_.setTarget(c.odMix, glide);
        spkDrive_.setTarget(c.speakerDrive, glide);
        if (glide == 0) power_.setSpeakerDrive(c.speakerDrive);
    }

    // ---- oversampled, section 1: preamp. Input in volts (guitar level).
    inline double preamp(double x) noexcept
    {
        if (potSteps_ > 0 && --potWait_ < 0) {
            pots_.volume += potStep_.volume;
            pots_.volume2 += potStep_.volume2;
            pots_.odDrive += potStep_.odDrive;
            if (--potSteps_ == 0) pots_ = c_;
            potWait_ = potEvery_ - 1;
            turnPreamp();
        }
        // The host engine runs the preamp up to a block (32 base samples)
        // ahead of the power amp, which steps the supply. Reading bPre_
        // directly, the preamp would see the supply jump once per block: with
        // the ripple on it, a staircase at the block rate that a high gain
        // preamp turns into a whistle (and whose pattern changes with the
        // host's buffer size). Instead the preamp reads the supply history
        // with a fixed delay, which is the same for every buffer size.
        const double t = static_cast<double>(preCalls_++) * invFactor_ - kPreDelay;
        long long i0 = static_cast<long long>(std::floor(t));
        double fr = t - static_cast<double>(i0);
        if (i0 + 1 > supIdx_) { i0 = supIdx_ - 1; fr = 1.0; }   // never read ahead
        const double h0 = preHist_[i0 & kPreMask];
        const double bp = h0 + fr * (preHist_[(i0 + 1) & kPreMask] - h0);
        double y;
        if (v_.topo == Topology::Fender) {
            // both halves of V1 share the input node
            const double hIn = holdIn_.step(), hPre = holdPre_.step();
            y = finStep_.process(fin_, x, decIn_.step(bp, fin_.current() - hIn, frozen_));
            preCurAcc_ += finStep_.cur - hIn - hPre + v_.preLoad;
        } else if (v_.topo == Topology::Marshall) {
            const double hPre = holdPre_.step();
            y = cfStep_.process(cf_, x, bp);
            preCurAcc_ += cfStep_.cur - hPre + v_.preLoad;
        } else if (v_.topo == Topology::Carbon) {
            const double hIn = holdIn_.step(), hPre = holdPre_.step();
            const double bIn = decIn_.step(bp, cb_.current() - hIn, frozen_);
            y = cbStep_.process(cb_, x, bIn);
            preCurAcc_ += cbStep_.cur - hIn - hPre + v_.preLoad;
        } else if (v_.topo == Topology::Gold) {
            const double hIn = holdIn_.step(), hOd = holdOd_.step();
            y = gpStep_.process(gp_, x, decIn_.step(bp, gp_.current() + v_.inLoad - hIn, frozen_));
            y *= 1.0 + v_.gd.rSource / v_.gp.rLoad;   // what comes next loads the plate itself
            double cur = gpStep_.cur + v_.inLoad;
            const double mix = odMix_.next();
            if (mix > 1e-6) {
                if (!odRunning_) { gdStep_.reset(gd_); gd_.initDC(bp); odRunning_ = true; }
                y += mix * (gdStep_.process(gd_, y * gd_.inputShare(), bp) - y);
                cur += gdStep_.cur;
            } else {
                odRunning_ = false;
                cur += odIdle_;   // the tubes are there and draw current anyway
            }
            preCurAcc_ += cur - hIn - hOd;
        } else if (v_.topo == Topology::Stack) {
            const double hPre = holdPre_.step();
            y = stStep_.process(st_, x, bp);
            preCurAcc_ += stStep_.cur - hPre;
        } else {
            const double hPre = holdPre_.step();
            y = spStep_.process(sp_, x, bp);
            preCurAcc_ += spStep_.cur - hPre;
        }
        if (++preCount_ >= factor_) {   // one base sample of preamp current
            curHist_[preBase_++ & kPreMask] = preCurAcc_ / preCount_;
            preCurAcc_ = 0.0;
            preCount_ = 0;
            if (probe_ != nullptr) measurePreamp(bp);
        }
        return y;
    }

    // ---- oversampled, section 2: power amp. Returns the speaker voltage
    // scaled to the digital level (1.0 = full power); with SPEAKER DRIVE the voltage a
    // linear speaker would need to move like this one.
    //
    // Where a tube cuts off or a grid starts to conduct, the waveforms bend
    // within a fraction of a sample: that is where the harmonics above the
    // Nyquist frequency come from, which fold back as aliasing. Such samples (a
    // few percent of them) are computed in small steps. The output is the mean
    // over the sample, which weakens these harmonics before they fold back.
    inline double power(double x) noexcept
    {
        PowerSums a;
        if (spkDrive_.remaining > 0) power_.setSpeakerDrive(spkDrive_.next());
        const long long it0 = powerWork();
        if (!pwFine_) {
            savePower();
            double bend = 0.0;
            powerStep(x, a, bend);
            if (pwGate_.sharp(bend) && sub_ > 1) {   // once more in small steps
                restorePower();
                a = PowerSums {};
                setPowerFine(true);
            } else {
                // the solution lies between a feedback that is too low and one that is too high
                double low = 0.0, high = 0.0, lowError = 0.0, highError = 0.0;
                for (int tries = loopTries(static_cast<double>(powerWork() - it0)); tries > 0; --tries) {
                    (loopError_ > 0.0 ? low : high) = fb_;
                    (loopError_ > 0.0 ? lowError : highError) = loopError_;
                    double better = betterFeedback();
                    if (lowError > 0.0 && highError < 0.0) better = low + (high - low) * lowError / (lowError - highError);
                    restorePower();
                    a = PowerSums {};
                    powerStep(x, a, bend, &better);
                    if (std::fabs(loopError_) <= kLoopError) break;
                }
            }
        }
        if (pwFine_) {
            const double inv = 1.0 / sub_;
            double bend = 0.0;
            for (int k = 1; k <= sub_; ++k) {
                const double t = k * inv;
                powerStep(pwIn_ + t * (x - pwIn_), a, bend);
            }
            a.spk *= inv; a.plate *= inv; a.screen *= inv; a.pi *= inv; a.mix *= inv;
            if (pwGate_.smooth(bend, sub_)) setPowerFine(false);
        }
        pwGate_.add(static_cast<double>(powerWork() - it0) * powerWorkScale());
        pwIn_ = x;
        plateAcc_ += a.plate;
        screenAcc_ += a.screen;
        piAcc_ += a.pi - holdPi_.step();
        mixAcc_ += a.mix;
        if (++osCount_ >= factor_) stepSupply();
        return a.spk * outScale();
    }

    double outScale() const noexcept { return 1.0 / v_.vMax; }
    bool ok() const noexcept
    {
        bool k = ok_ && pi_.ok() && power_.ok() && psu_.ok();
        if (v_.topo == Topology::Fender) k = k && fin_.ok() && v4b_.ok();
        else if (v_.topo == Topology::Marshall) k = k && cf_.ok();
        else if (v_.topo == Topology::Carbon) k = k && cb_.ok() && v4b_.ok();
        else if (v_.topo == Topology::Gold) k = k && gp_.ok() && gd_.ok();
        else if (v_.topo == Topology::Stack) k = k && st_.ok();
        else k = k && sp_.ok();
        if (v_.drv.on) k = k && drvA_.ok() && drvB_.ok();
        return k;
    }
    // the signal starts again after a pause, faded in: no small steps for the jump
    void resume() noexcept
    {
        for (BendGate* g : { &finStep_.gate, &cfStep_.gate, &spStep_.gate, &cbStep_.gate, &gpStep_.gate, &gdStep_.gate, &stStep_.gate, &pwGate_ }) g->start();
    }
    // the amp was frozen (no signal) for this long: the speaker has cooled down
    void rest(double seconds) noexcept { power_.restSpeaker(seconds); }
    // re-settles everything after a numerical failure (never expected), in slices: settleStep()
    void restartSettling() noexcept { planSettle(); }

    // the page "Inside the Amp": from here on (nullptr: until here) the probe gets the values of this amp
    void watch(AmpProbe* probe) noexcept
    {
        if (probe == probe_) return;
        probe_ = probe;
        if (probe_ != nullptr) startMeasuring();
    }

    // diagnostics
    double bPlus(int node) const noexcept { return psu_.v(node); }
    double vMax() const noexcept { return v_.vMax; }
    double idleCurrent() const noexcept { return idleA_; }
    // for the display: plate current of one power tube in A, mean of the last 25 ms
    double tubeCurrent() const noexcept { return shownPlate_ / v_.tubes; }
    // tests: fully converged solution of all audio-rate blocks (slow)
    void setExact(bool on) noexcept
    {
        fin_.setExact(on); v4b_.setExact(on);
        cf_.setExact(on); pi_.setExact(on); power_.setExact(on);
        sp_.setExact(on); cb_.setExact(on); gp_.setExact(on); gd_.setExact(on); st_.setExact(on); drvA_.setExact(on); drvB_.setExact(on);
    }
    // tests: the feedback without a delay, and how far it is off what the speaker says
    double feedback() const noexcept { return fb_; }
    // tests: what the tubes of the Gold ODS draw, 0 preamp, 1 overdrive channel
    double preampCurrent(int block) const noexcept { return block == 0 ? gp_.current() : odIdle_; }
    double loopError() const noexcept { return loopError_; }
    // Newton iterations so far, all audio-rate blocks: what the circuit costs, for
    // tests of the load that do not depend on the computer
    long long iterations() const noexcept
    {
        long long n = pi_.dk().iterations() + power_.dk().iterations();
        if (v_.drv.on) n += drvA_.iterations() + drvB_.iterations();
        switch (v_.topo) {
        case Topology::Fender: return n + v4b_.dk().iterations() + fin_.dk().iterations();
        case Topology::Marshall: return n + cf_.dk().iterations();
        case Topology::Carbon: return n + v4b_.dk().iterations() + cb_.dk().iterations();
        case Topology::Gold: return n + gp_.dk().iterations() + gd_.dk().iterations();
        case Topology::Stack: return n + st_.dk().iterations();
        default: return n + sp_.dk().iterations();
        }
    }
    // tests: take small steps exactly where the other amp has just taken them,
    // which must have processed the same sample already (nullptr: decide alone)
    void followSteps(const CircuitAmp* o) noexcept
    {
        finStep_.gate.lead = o ? &o->finStep_.gate : nullptr;
        cfStep_.gate.lead = o ? &o->cfStep_.gate : nullptr;
        spStep_.gate.lead = o ? &o->spStep_.gate : nullptr;
        cbStep_.gate.lead = o ? &o->cbStep_.gate : nullptr;
        gpStep_.gate.lead = o ? &o->gpStep_.gate : nullptr;
        gdStep_.gate.lead = o ? &o->gdStep_.gate : nullptr;
        stStep_.gate.lead = o ? &o->stStep_.gate : nullptr;
        pwGate_.lead = o ? &o->pwGate_ : nullptr;
    }
    // samples whose Newton iteration did not converge, all audio-rate blocks
    long long newtonFailures() const noexcept
    {
        long long n = pi_.dk().nonConverged() + power_.dk().nonConverged();
        if (v_.drv.on) n += drvA_.nonConverged() + drvB_.nonConverged();
        if (v_.topo == Topology::Fender) n += fin_.dk().nonConverged() + v4b_.dk().nonConverged();
        else if (v_.topo == Topology::Marshall) n += cf_.dk().nonConverged();
        else if (v_.topo == Topology::Carbon) n += cb_.dk().nonConverged() + v4b_.dk().nonConverged();
        else if (v_.topo == Topology::Gold) n += gp_.dk().nonConverged() + gd_.dk().nonConverged();
        else if (v_.topo == Topology::Stack) n += st_.dk().nonConverged();
        else n += sp_.dk().nonConverged();
        return n;
    }

    const PowerBlock& powerBlock() const noexcept { return power_; }
    const DriverBlock& driver(int side) const noexcept { return side ? drvB_ : drvA_; }
    const PhaseInverterBlock& phaseInverter() const noexcept { return pi_; }
    int model() const noexcept { return model_; }
    void freezeSupply(bool f) noexcept { frozen_ = f; }   // tests: ideal, constant supply

private:
    void turnPreamp() noexcept
    {
        const CircuitControls& c = pots_;
        if (v_.topo == Topology::Fender) fin_.set(c.treble, c.middle, c.bass, c.volume, c.bright);
        else if (v_.topo == Topology::Marshall) cf_.set(c.treble, c.middle, c.bass, c.volume, c.bright, c.master);
        else if (v_.topo == Topology::Carbon) cb_.set(c.treble, c.middle, c.bass, c.volume, c.bright, c.mid, c.deep);
        else if (v_.topo == Topology::Stack) st_.set(c.treble, c.middle, c.bass, c.volume, c.volume2, c.bright, c.master);
        else if (v_.topo == Topology::Steel) sp_.set(c.treble, c.middle, c.bass, c.volume, c.bright, c.lowFilter, c.highFilter);
        else {
            gp_.set(c.treble, c.middle, c.bass, c.volume, c.bright);
            gd_.set(c.odDrive);
        }
    }

    void applyAge(bool rebias = false) noexcept
    {
        const double s = ageScale_;
        if (!rebias) {
            if (v_.topo == Topology::Fender) {
                fin_.setKg1(s); v4b_.setKg1(s);
            } else if (v_.topo == Topology::Marshall) {
                cf_.setKg1(s);
            } else if (v_.topo == Topology::Carbon) {
                cb_.setKg1(s); v4b_.setKg1(s);
            } else if (v_.topo == Topology::Gold) {
                gp_.setKg1(s); gd_.setKg1(s);
            } else if (v_.topo == Topology::Stack) {
                st_.setKg1(s);
            } else {
                sp_.setKg1(s);
            }
            drvA_.setKg1(s); drvB_.setKg1(s);
            pi_.setKg1(s);
            power_.setKg1(s);
            for (LoadHold* h : { &holdIn_, &holdOd_, &holdPre_, &holdPi_ }) h->clear();
            return;
        }
        // the new currents would step the supply nodes, which then ramp to
        // their new voltages with their RC time constants: a ramp at the
        // first stages that a high gain preamp turns into a thump. The
        // supply keeps seeing the old currents, handed over smoothly
        if (v_.topo == Topology::Fender) {
            holdIn_.add(fin_.rebiasKg1(s, decIn_.v));
            holdPre_.add(v4b_.rebiasKg1(s, bPre_));
        } else if (v_.topo == Topology::Marshall) {
            holdPre_.add(cf_.rebiasKg1(s, bPre_));
        } else if (v_.topo == Topology::Carbon) {
            holdIn_.add(cb_.rebiasKg1(s, decIn_.v));
            holdPre_.add(v4b_.rebiasKg1(s, bPre_));
        } else if (v_.topo == Topology::Gold) {
            holdIn_.add(gp_.rebiasKg1(s, decIn_.v));
            if (odRunning_) {
                holdOd_.add(gd_.rebiasKg1(s, bPre_));
            } else {   // idle: set up again when it starts, only the current counts
                gd_.setKg1(s);
                gd_.initDC(bPre_);
                holdOd_.add(gd_.current() - odIdle_);
                odIdle_ = gd_.current();
            }
        } else if (v_.topo == Topology::Stack) {
            holdPre_.add(st_.rebiasKg1(s, bPre_));
        } else {
            holdPre_.add(sp_.rebiasKg1(s, bPre_));
        }
        holdPi_.add(pi_.rebiasKg1(s, bPi_, biasV_));
        if (v_.drv.on)
            for (DriverBlock* d : { &drvA_, &drvB_ }) holdPi_.add(d->rebiasKg1(s, biasV_, bPi_, negSupply()));
        power_.setKg1(s);
    }

    // ---- the page "Inside the Amp"
    template <class Block>
    void measureTubes(const Block& b, int first, double bplus) noexcept
    {
        for (int t = 0; t < Block::kTubes; ++t) {
            double grid, out;
            b.measure(t, bplus, probe_->sums.tube[first + t], &grid, &out);
            if (probe_->part() == kPartPreamp + first + t) probe_->trace(grid, out);
            if (first + t == 0) {
                waving_ = probe_->preampWave(grid);
                if (waving_) probe_->preampPoint(AmpReading::kWaveGrid, grid);
            }
            if (waving_) probe_->preampPoint(AmpReading::kWaveTube + first + t, out);
        }
    }
    template <class Block>
    void listTubes(const Block& b) noexcept
    {
        AmpReading& r = probe_->now;
        for (int t = 0; t < Block::kTubes; ++t) b.parts(t, r.tube[r.preamp + t]);
        r.preamp += Block::kTubes;
    }
    void startMeasuring() noexcept
    {
        probe_->start(fs_);
        AmpReading& r = probe_->now;
        r.model = model_;
        if (v_.topo == Topology::Fender) listTubes(fin_);
        else if (v_.topo == Topology::Marshall) listTubes(cf_);
        else if (v_.topo == Topology::Carbon) listTubes(cb_);
        else if (v_.topo == Topology::Gold) { listTubes(gp_); listTubes(gd_); }
        else if (v_.topo == Topology::Stack) listTubes(st_);
        else listTubes(sp_);
        r.hasStage = hasStage();
        if (r.hasStage) v4b_.parts(0, r.stage);
        r.hasDriver = v_.drv.on;
        for (int k = 0; k < 2; ++k) {
            pi_.parts(k, r.inverter[k]);
            r.driver[k].rk = v_.drv.on ? static_cast<float>(v_.drv.rk) : 0.0f;
        }
        r.tubes = v_.tubes;
        const float filter[5] = { static_cast<float>(v_.psu.c1), static_cast<float>(v_.psu.c2), static_cast<float>(v_.psu.c3), static_cast<float>(v_.psu.c4), static_cast<float>(v_.cDecIn) };
        const float feed[5] = { static_cast<float>(v_.psu.rWind), static_cast<float>(v_.psu.rChoke), static_cast<float>(v_.psu.r23), static_cast<float>(v_.psu.r34), static_cast<float>(v_.rDecIn) };
        std::copy(filter, filter + 5, r.filter);
        std::copy(feed, feed + 5, r.feed);
        r.choke = static_cast<float>(v_.psu.choke);
        r.zpp = static_cast<float>(v_.power.zpp);
        r.feedbackOhms = static_cast<float>(v_.pi.rFb);
        r.restKnown = rest_.known;
        for (int k = 0; k < 4; ++k) {
            r.restSupply[k] = static_cast<float>(rest_.supply[k]);
            r.restLoad[k] = static_cast<float>(1e3 * rest_.load[k]);
        }
        r.restSupply[4] = v_.rDecIn > 0.0 ? static_cast<float>(decIn_.v) : 0.0f;
        r.restCurrent = r.restLoad[0] / static_cast<float>(v_.tubes);
        r.restHeat = 1e-3f * r.restCurrent * r.restSupply[0];
    }
    // once per sample of the host, behind the last step of its preamp
    void measurePreamp(double bplus) noexcept
    {
        switch (v_.topo) {
        case Topology::Fender: measureTubes(fin_, 0, decIn_.v); break;
        case Topology::Marshall: measureTubes(cf_, 0, bplus); break;
        case Topology::Carbon: measureTubes(cb_, 0, decIn_.v); break;
        case Topology::Gold:
            measureTubes(gp_, 0, decIn_.v);
            measureTubes(gd_, 2, bplus);
            break;
        case Topology::Stack: measureTubes(st_, 0, bplus); break;
        case Topology::Steel: measureTubes(sp_, 0, bplus); break;
        }
        if (waving_) probe_->preampDone();
        if (v_.rDecIn > 0.0) probe_->sums.supply[4].add(decIn_.v);
        ++probe_->sums.preampCount;
    }
    // the same behind the power amp, with the currents that it and the others have drawn (A)
    void measurePowerAmp(const double (&load)[4]) noexcept
    {
        AmpProbe& p = *probe_;
        AmpProbe::Sums& s = p.sums;
        const int part = p.part();
        const bool wave = p.powerWave();
        if (hasStage()) {
            double grid, plate;
            v4b_.measure(0, bPre_, s.stage, &grid, &plate);
            if (part == kPartStage) p.trace(grid, plate);
            if (wave) p.powerPoint(AmpReading::kWaveStage, plate);
        }
        const double plateA = pi_.measure(0, s.inverter[0]), plateB = pi_.measure(1, s.inverter[1]);
        const double side = 0.5 * v_.tubes;
        double grid[2] = { pi_.gridA(), pi_.gridB() }, gridCurrent[2] = { pi_.gridCurrent(0) / side, pi_.gridCurrent(1) / side };
        if (v_.drv.on) {
            const DriverBlock* const d[2] = { &drvA_, &drvB_ };
            for (int k = 0; k < 2; ++k) {
                d[k]->measure(bPi_, s.driver[k]);
                grid[k] = d[k]->grid();
                gridCurrent[k] = d[k]->gridLoad();
            }
        }
        for (int k = 0; k < 2; ++k) power_.measure(k, side, grid[k], gridCurrent[k], s.power[k]);
        const double plate[2] = { power_.dk().portVoltage(0), power_.dk().portVoltage(2) };
        const double node[4] = { bPlate_, bScreen_, bPi_, bPre_ };
        for (int k = 0; k < 4; ++k) {
            s.supply[k].add(node[k]);
            s.load[k].add(1e3 * load[k]);
        }
        const double u = power_.speaker(), travel = std::fabs(power_.motion().travel()), flux = std::fabs(power_.flux());
        s.speaker.add(u);
        const double back = pi_.tailFoot();
        s.feedback.add(back);
        s.square += u * u;
        s.watts += u * power_.speakerCurrent();
        s.travel = maxOf(s.travel, travel);
        s.flux = maxOf(s.flux, flux);
        switch (part) {
        case kPartInverter: p.trace(plateA, plateB); break;
        case kPartDriver: p.trace(drvA_.cathode(), drvB_.cathode()); break;
        case kPartPower: p.trace(1e3 * power_.dk().portCurrent(0) / side, 1e3 * power_.dk().portCurrent(2) / side); break;
        case kPartTransformer: p.trace(plate[0], plate[1]); break;
        case kPartSpeaker: p.trace(u, power_.motion().travel()); break;
        case kPartFeedback: p.trace(u, back); break;
        case kPartPlates: case kPartRectifier: p.trace(bPlate_, 1e3 * load[0]); break;
        case kPartScreens: p.trace(bScreen_, 1e3 * load[1]); break;
        case kPartInverterSupply: p.trace(bPi_, 1e3 * load[2]); break;
        case kPartPreampSupply: p.trace(bPre_, 1e3 * load[3]); break;
        case kPartInputSupply: p.trace(decIn_.v, bPre_); break;
        case kPartBias: p.trace(grid[0], grid[1]); break;
        default: break;
        }
        if (wave) {
            p.powerPoint(AmpReading::kWaveInverter, plateA);
            p.powerPoint(AmpReading::kWaveDriver, v_.drv.on ? drvA_.cathode() : 0.0);
            p.powerPoint(AmpReading::kWavePower, 1e3 * power_.dk().portCurrent(0) / side);
            p.powerPoint(AmpReading::kWaveOther, 1e3 * power_.dk().portCurrent(2) / side);
            p.powerPoint(AmpReading::kWaveSpeaker, u);
            p.powerDone();
        }
        ++s.count;
        if (!p.complete()) return;
        AmpReading& r = p.now;
        r.bias = static_cast<float>(biasV_);
        r.mains = static_cast<float>(mains_);
        r.followers = v_.drv.on ? static_cast<float>(negSupply()) : 0.0f;
        r.rectifier = c_.rectifier;
        r.overdrive = static_cast<float>(c_.odMix);
        r.coilHeat = static_cast<float>(power_.motion().temperature());
        p.hand();
    }

    inline void stepSupply() noexcept
    {
        const double inv = 1.0 / osCount_;
        // the preamp current of this very base sample (the preamp runs ahead,
        // so it is there; independent of how the host splits its buffers)
        if (supIdx_ < preBase_) preCur_ = curHist_[supIdx_ & kPreMask];
        double load[4] = { plateAcc_ * inv, screenAcc_ * inv + v_.screenLoad, piAcc_ * inv, preCur_ + mixAcc_ * inv };
        plateAcc_ = screenAcc_ = piAcc_ = mixAcc_ = 0.0;
        osCount_ = 0;
        shownPlate_ += shownK_ * (load[0] - shownPlate_);
        if (probe_ != nullptr) measurePowerAmp(load);
        if (frozen_) { pushPreHistory(); return; }
        psu_.process(load);
        // after (re)starting, the ripple is faded in: the circuits were set to
        // the mean supply voltages, the instantaneous value would click
        if (fadeIn_ < 1.0) {
            fadeIn_ = minOf(1.0, fadeIn_ + fadeInc_);
            double* b[4] = { &bPlate_, &bScreen_, &bPi_, &bPre_ };
            const double f = fadeIn_ * fadeIn_ * (3.0 - 2.0 * fadeIn_);
            for (int k = 0; k < 4; ++k) {
                avg_[k] += avgK_ * (psu_.v(k) - avg_[k]);   // slow mean: follows the drift
                *b[k] = avg_[k] + f * (psu_.v(k) - avg_[k]);
            }
        } else {
            bPlate_ = psu_.v(0);
            bScreen_ = psu_.v(1);
            bPi_ = psu_.v(2);
            bPre_ = psu_.v(3);
        }
        pushPreHistory();
    }

    inline void pushPreHistory() noexcept { preHist_[++supIdx_ & kPreMask] = bPre_; }
    void resetPreHistory() noexcept
    {
        for (double& h : preHist_) h = bPre_;
        supIdx_ = 0;
        preCalls_ = 0;
        preBase_ = 0;
        preCurAcc_ = 0.0;
        preCount_ = 0;
        invFactor_ = 1.0 / factor_;
    }

    // sums over the steps of one sample
    struct PowerSums { double spk = 0.0, plate = 0.0, screen = 0.0, pi = 0.0, mix = 0.0; };
    // recovery stage, phase inverter and power tubes: one step
    // known: the feedback, for a step that is taken once more
    inline void powerStep(double x, PowerSums& a, double& bend, const double* known = nullptr) noexcept
    {
        double drive = x, cur = 0.0, moved = 0.0;
        if (hasStage()) {   // fed from the supply of the preamp
            drive = v4b_.process(x, bPre_) * piMixAtt_;
            a.mix += v4b_.current();
            bend = maxOf(bend, v4b_.bend());
        } else if (v_.topo == Topology::Steel) {
            drive = x * piMixAtt_;
        }
        if (known) {
            fb_ = *known;
        } else {
            direct_.line(loopA_, loopB_);   // fb = a + b * speaker
            const double most = kOwed[sub_ > 1 ? 1 : 0];
            loopA_ += minOf(maxOf(loopError_, -most), most);
            const double before = fb_;
            fb_ = solveLoop(drive);
            moved = fb_ - before;
        }
        pi_.process(drive, bPi_, biasV_, fb_);
        cur += pi_.current();
        double gA = pi_.gridA(), gB = pi_.gridB();
        if (v_.drv.on) {
            const double neg = negSupply();
            gA = drvA_.process(gA, bPi_, neg);
            gB = drvB_.process(gB, bPi_, neg);
            cur += drvA_.current() + drvB_.current();
            bend = maxOf(bend, maxOf(drvA_.bend(), drvB_.bend()));
        }
        const double s0 = power_.acoustic();
        if (!known) power_.feedbackMoved(moved, gA, gB);
        power_.process(gA, gB, bPlate_, bScreen_);
        loopError_ = loopA_ + loopB_ * v_.fbGain * power_.speaker() - fb_;
        direct_.next(v_.fbGain * power_.speaker());
        a.spk += 0.5 * (s0 + power_.acoustic());
        a.plate += power_.plateCurrent();
        a.screen += power_.screenCurrent();
        a.pi += cur;
        bend = maxOf(bend, maxOf(pi_.bend(), power_.bend()));
    }
    // The feedback voltage that belongs to the speaker voltage of the same step: inverter and
    // power stage are linearised where they are, which gives the speaker voltage as a straight
    // line over the feedback, and the loop as a linear equation. With the delay of a sample
    // instead, an amp with as much feedback as the JTM45 oscillates
    static constexpr double kGridTop = 0.6;   // V, where the grid current of the power tubes holds their grids
    double solveLoop(double drive) noexcept
    {
        double g[2], dg[2], slope;
        pi_.gridsAhead(drive, bPi_, biasV_, fb_, g, dg);
        // A grid that was cut off knows nothing yet of the current that will hold it: without this limit
        // it would rise to +40 V in whole steps, and the speaker to three times what the amp can deliver
        if (v_.drv.on) {   // (the followers behind it know the current of the grids)
            g[0] = drvA_.gridAhead(g[0], slope); dg[0] *= slope;
            g[1] = drvB_.gridAhead(g[1], slope); dg[1] *= slope;
        } else {
            for (int k = 0; k < 2; ++k)
                if (g[k] > kGridTop) { g[k] = kGridTop; dg[k] = 0.0; }
        }
        const double spk = v_.fbGain * power_.speakerAhead(g[0], g[1], dg[0], dg[1], bPlate_, bScreen_, slope);
        const double den = 1.0 - loopB_ * v_.fbGain * slope;
        return fb_ + (loopA_ + loopB_ * spk - fb_) / maxOf(den, 0.25);
    }
    // Where a tube starts or stops conducting within the step, the straight line misses. Then
    // the step is taken once more, with the feedback from where it has led to (Newton's method)
    static constexpr double kLoopError = 5.0;   // V, of about 55 V at full power
    // The next step makes up for what is still missing (V, at most). So the errors at the bends of the waveform
    // cancel out at low frequencies: 1 to 7 dB less aliasing below 20 kHz from the whole amp, for nothing.
    // In Eco there is less to gain, and more than this would cost time
    static constexpr double kOwed[2] = { 5.0, 20.0 };   // Eco, others
    // An amp left alone with the error can end in a state where the feedback jumps to and fro in every step and does
    // not come to rest. In Eco it has to be worth the time as well, until it goes on for one or
    // two milliseconds: then all steps are put right for a while. Only errors that change sides count, which those at
    // the bends of the music rarely do, and they count more than the other steps: every second
    // one can be right by chance in such a state
    static constexpr int kWrongSteps = 480, kSettle = 32;
    int loopTries(double iterations) noexcept
    {
        const double error = std::fabs(loopError_);
        const bool wrong = error > kLoopError;
        if (settling_ > 0) {
            --settling_;
            return wrong ? 4 : 0;
        }
        const bool jumps = wrong && (loopError_ > 0.0) != wrongUp_;
        if (jumps) wrongUp_ = !wrongUp_;
        wrongSteps_ = jumps ? wrongSteps_ + 3 : wrongSteps_ > 2 ? wrongSteps_ - 2 : 0;
        if (!wrong) return 0;
        if (wrongSteps_ > kWrongSteps) {
            settling_ = kSettle;
            wrongSteps_ = 0;
        }
        return sub_ > 1 || pwGate_.worth(error, kLoopError, iterations * powerWorkScale()) ? 1 : 0;
    }
    double betterFeedback() const noexcept
    {
        double dg[2];
        pi_.gridSlope(dg);
        if (v_.drv.on) { dg[0] *= drvA_.gridSlope(); dg[1] *= drvB_.gridSlope(); }
        const double den = 1.0 - loopB_ * v_.fbGain * power_.speakerSlope(dg[0], dg[1]);
        return fb_ + loopError_ / maxOf(den, 1.0);
    }
    // a triode stage between the spring reverb and the inverter
    bool hasStage() const noexcept { return v_.topo == Topology::Fender || v_.topo == Topology::Carbon; }
    long long powerWork() const noexcept
    {
        // (the driver has a single unknown: its share does not count)
        return pi_.dk().work() + power_.dk().work() + (hasStage() ? v4b_.dk().work() : 0);
    }
    // one over the number of blocks powerWork() counts
    double powerWorkScale() const noexcept { return hasStage() ? 1.0 / 3.0 : 0.5; }
    void savePower() noexcept
    {
        if (hasStage()) v4b_.save(v4bSaved_);
        if (v_.drv.on) { drvA_.save(drvSaved_[0]); drvB_.save(drvSaved_[1]); }
        pi_.save(piSaved_);
        power_.save(pwSaved_);
        directSaved_ = direct_;
        fbSaved_ = fb_;
        owedSaved_ = loopError_;
    }
    void restorePower() noexcept
    {
        if (hasStage()) v4b_.restore(v4bSaved_);
        if (v_.drv.on) { drvA_.restore(drvSaved_[0]); drvB_.restore(drvSaved_[1]); }
        pi_.restore(piSaved_);
        power_.restore(pwSaved_);
        direct_ = directSaved_;
        fb_ = fbSaved_;
        loopError_ = owedSaved_;
    }
    // negative supply of the driver, from the bias winding: follows the mains
    double negSupply() const noexcept { return v_.drv.vNeg * mains_; }
    void setPowerFine(bool on) noexcept
    {
        pwFine_ = on;
        if (hasStage()) v4b_.setFine(on);
        if (v_.drv.on) { drvA_.setFine(on); drvB_.setFine(on); }
        pi_.setFine(on); power_.setFine(on);
        direct_.setStep(on ? T_ / sub_ : T_);
    }
    void resetSteps() noexcept
    {
        setPowerFine(false);
        finStep_.reset(fin_); cfStep_.reset(cf_); spStep_.reset(sp_); cbStep_.reset(cb_); gpStep_.reset(gp_); gdStep_.reset(gd_); stStep_.reset(st_);
        pwIn_ = 0.0;
        wrongSteps_ = settling_ = 0;
        wrongUp_ = false;
        pwGate_.start();
    }

    // DC operating points of all audio blocks at the current supply voltages
    // autoBias: fixed bias is set like a technician does, for the idle
    // current (only under nominal conditions, see planSettle())
    void initBlocks(bool autoBias = false) noexcept
    {
        double pre = 0.0, pi = 0.0;
        // a decoupled stage: its node sits below bPre_ by its own current's drop
        // (solved exactly: a high gain preamp turns millivolts of mismatch
        // between node and stages into a thump); the stages end set up at n.v
        auto decoupled = [this](RcNode& n, auto&& init) {
            double x0 = bPre_, f0 = x0 - (bPre_ - n.r * init(x0));
            if (n.r <= 0.0) { n.v = x0; return; }
            double x1 = x0 - f0, f1 = x1 - (bPre_ - n.r * init(x1));
            for (int it = 0; it < 30 && std::fabs(f1) > 1e-9; ++it) {
                const double d = f1 - f0;
                const double x2 = std::fabs(d) > 1e-15 ? x1 - f1 * (x1 - x0) / d : x1 - f1;
                x0 = x1; f0 = f1;
                x1 = x2; f1 = x1 - (bPre_ - n.r * init(x1));
            }
            n.v = x1;
        };
        if (v_.topo == Topology::Fender) {
            decoupled(decIn_, [this](double b) {
                fin_.initDC(b); return fin_.current();
            });
            pre = fin_.current();
            v4b_.initDC(bPre_);
            pre += v4b_.current();
            pre += v_.preLoad;
        } else if (v_.topo == Topology::Marshall) {
            cf_.initDC(bPre_);
            pre = cf_.current() + v_.preLoad;
        } else if (v_.topo == Topology::Carbon) {
            decoupled(decIn_, [this](double b) {
                cb_.initDC(b); return cb_.current();
            });
            v4b_.initDC(bPre_);
            pre = cb_.current() + v4b_.current() + v_.preLoad;
        } else if (v_.topo == Topology::Gold) {
            decoupled(decIn_, [this](double b) {
                gp_.initDC(b); return gp_.current() + v_.inLoad;
            });
            gd_.initDC(bPre_);
            odIdle_ = gd_.current();
            odRunning_ = odMix_.value > 1e-6;
            pre = gp_.current() + v_.inLoad + odIdle_;
        } else if (v_.topo == Topology::Stack) {
            st_.initDC(bPre_);
            pre = st_.current();
        } else {
            sp_.initDC(bPre_);
            pre = sp_.current();
        }
        if (autoBias) {
            const double target = v_.idleMa * 1e-3 * 2.0;
            bool warm = false;
            auto idle = [&](double vb) {
                power_.initDC(bPlate_, bScreen_, vb, vb, warm);
                warm = true;
                return power_.plateCurrent();
            };
            double x0 = -0.08 * bPlate_, x1 = -0.11 * bPlate_;
            double f0 = idle(x0) - target, f1 = idle(x1) - target;
            for (int it = 0; it < 20 && std::fabs(f1) > 1e-5; ++it) {
                const double d = f1 - f0;
                double x2 = std::fabs(d) > 1e-12 ? x1 - f1 * (x1 - x0) / d : x1 - 1.0;
                if (x2 > -1.0) x2 = -1.0;
                if (x2 < -0.5 * bPlate_) x2 = -0.5 * bPlate_;
                x0 = x1; f0 = f1;
                x1 = x2; f1 = idle(x1) - target;
            }
            // a driver in between: the bias at its grid that puts this voltage on its cathode
            if (v_.drv.on) {
                const double want = x1;
                for (int it = 0; it < 40; ++it) {
                    drvA_.initDC(x1, bPi_, negSupply());
                    const double e = drvA_.grid() - want;
                    if (std::fabs(e) < 1e-6) break;
                    x1 -= e;
                }
            }
            biasNom_ = x1 / mains_;
        }
        biasV_ = biasNom_ * mains_ * (1.0 - 0.2 * (c_.bias - 0.5));
        initPowerStage();
        pi += pi_.current();
        if (v_.drv.on) pi += drvA_.current() + drvB_.current();
        idleA_ = 0.5 * power_.plateCurrent();
        preCur_ = hasStage() ? pre - v4b_.current() : pre;   // (its current comes with the power amp)
        load_[0] = shownPlate_ = power_.plateCurrent();
        load_[1] = power_.screenCurrent() + v_.screenLoad;
        load_[2] = pi;
        load_[3] = pre;
    }

    void initPowerStage() noexcept
    {
        pi_.initDC(bPi_, biasV_);
        double gA = pi_.gridA(), gB = pi_.gridB();
        if (v_.drv.on) {
            drvA_.initDC(gA, bPi_, negSupply()); gA = drvA_.grid();
            drvB_.initDC(gB, bPi_, negSupply()); gB = drvB_.grid();
        }
        power_.initDC(bPlate_, bScreen_, gA, gB);
    }

    // ---- settling plan: supply in steady state for the present loads. The long
    // RC time constants of the filter chain are skipped by a DC solution whose
    // equivalent source voltage is matched to the settled (ripple-averaged)
    // reservoir voltage; the block operating points and the supply loads are
    // iterated. Fixed bias: the bias voltage is found once under nominal
    // conditions (100 % mains, new tubes, stock rectifier, bias knob centred);
    // variac, tube age and the bias knob then act on it like on the real amp.
    enum OpType { OpSetNominal, OpSetActual, OpInitLoads, OpVEqFirst, OpPsuDC, OpSupply, OpVEqUpdate,
                  OpInitBlocks, OpFinish };
    struct Op { OpType type; double arg; };

    void addOp(OpType t, double arg = 0.0) noexcept
    {
        if (opCount_ < kMaxOps) ops_[opCount_++] = { t, arg };
    }

    void planSupplyDC(bool first) noexcept
    {
        if (first) addOp(OpVEqFirst);
        for (int it = 0; it < (first ? 3 : 2); ++it) {
            addOp(OpPsuDC);
            addOp(OpSupply, it == 0 && first ? 0.15 : 0.1);
            addOp(OpVEqUpdate);
        }
        addOp(OpPsuDC);
        addOp(OpSupply, 0.04);
    }

    void planPass(bool autoBias) noexcept
    {
        addOp(OpInitLoads);
        planSupplyDC(true);
        // block currents and supply voltages depend on each other (the preamp
        // node moves ~17 V per mA): the fixed point iteration shrinks the error
        // by ~4x per pass. Two passes left volts of error, heard as a thump
        // through a high gain preamp after every amp change
        for (int pass = 0; pass < kLoadPasses; ++pass) {
            addOp(OpInitBlocks, autoBias ? 1.0 : 0.0);
            planSupplyDC(false);
        }
        addOp(OpInitBlocks, autoBias ? 1.0 : 0.0);
    }

    void planSettle() noexcept
    {
        opCount_ = opPos_ = 0;
        supK_ = 0;
        actual_ = c_;
        addOp(OpSetNominal);
        planPass(true);
        addOp(OpSetActual);
        if (actual_.variac != 0.5 || actual_.tubeAge != 0.0 || actual_.bias != 0.5 || actual_.rectifier != v_.nativeRect)
            planPass(false);
        addOp(OpFinish);
    }

    static constexpr int kLoadPasses = 6;
    static constexpr int kMaxOps = 2 * (14 + 9 * kLoadPasses) + 8;
    Op ops_[kMaxOps] {};
    int opCount_ = 0, opPos_ = 0, supK_ = 0, supN_ = 0, supAvg_ = 1;
    double supAcc_[4] = {}, dcRef_ = 0.0;
    CircuitControls actual_ {};

    double fs_ = 48000.0;
    int factor_ = 4, model_ = 0, cab_ = 1;
    bool ok_ = false, odRunning_ = false, frozen_ = false;
    CircuitVoicing v_ {};
    CircuitControls c_ {};
    // see setControls()
    static constexpr double kPotJump = 0.002;   // share of a pot
    struct PotStep { double volume = 0.0, volume2 = 0.0, odDrive = 0.0; } potStep_;
    CircuitControls pots_ {};   // where the pots of the preamp are now
    int potSteps_ = 0, potEvery_ = 1, potWait_ = 0;

    FenderPreampBlock fin_;
    StageBlock v4b_;
    double piMixAtt_ = 1.0;
    double odIdle_ = 0.0;   // idle current of the overdrive stages
    CfPreampBlock cf_;
    SteelPreampBlock sp_;
    CarbonPreampBlock cb_;
    GoldPreampBlock gp_;
    GoldDriveBlock gd_;
    StackPreampBlock st_;
    DriverBlock drvA_, drvB_;
    PhaseInverterBlock pi_;
    PowerBlock power_;
    PsuBlock psu_;

    double bPlate_ = 420.0, bScreen_ = 410.0, bPi_ = 380.0, bPre_ = 300.0;
    // RC decoupling node of a stage, fed from the preamp node (r = 0: none)
    struct RcNode {
        double v = 300.0, r = 0.0, k = 0.0, den = 1.0;   // k = dt / C
        void setup(double rr, double c, double dt) noexcept
        {
            r = rr;
            k = (rr > 0.0 && c > 0.0) ? dt / c : 0.0;
            den = 1.0 + (r > 0.0 ? k / r : 0.0);
        }
        // backward Euler: C dv/dt = (vin - v) / r - i
        inline double step(double vin, double i, bool hold) noexcept
        {
            if (r <= 0.0) return v = vin;
            if (!hold) v = (v + k * (vin / r - i)) / den;
            return v;
        }
    };
    RcNode decIn_;
    // a step of a supply current, handed over smoothly: starts at the step
    // with zero slope and fades out, (1 + t/tau) exp(-t/tau)
    struct LoadHold {
        double a = 0.0, b = 0.0, k = 1.0;
        void setup(double tau, double dt) noexcept { k = std::exp(-dt / tau); }
        void add(double d) noexcept { a += d; b += d; }
        void clear() noexcept { a = b = 0.0; }
        inline double step() noexcept
        {
            a *= k;
            b += (1.0 - k) * (a - b);
            return b;
        }
    };
    LoadHold holdIn_, holdOd_, holdPre_, holdPi_;
    // preamp supply history (one entry per supply step), read with a fixed delay
    static constexpr int kPreHist = 256, kPreMask = kPreHist - 1;
    static constexpr double kPreDelay = 64.0;   // base samples, > the host's block
    double preHist_[kPreHist] {};
    double curHist_[kPreHist] {};   // preamp current per base sample
    long long supIdx_ = 0, preCalls_ = 0, preBase_ = 0;
    double invFactor_ = 0.25;
    double biasV_ = -35.0, biasNom_ = -35.0, mains_ = 1.0, ageScale_ = 1.0, idleA_ = 0.0;
    Ramp odMix_, spkDrive_;
    double fb_ = 0.0;   // speaker feedback
    // The feedback loop without a delay (solveLoop()). Up to two lead networks in it, trapezoidal
    // rule, for the amps with much feedback: they take back about as much lag as the model of the
    // transformer, with all of its leakage and capacitance in one place, has too much of above
    // 50 kHz. Below 10 kHz the feedback changes by less than half a decibel
    struct DirectLoop {
        CircuitVoicing::Lead lead[2];
        double g[2] = {}, x[2] = {}, y[2] = {};
        void setup(const CircuitVoicing::Lead (&l)[2], double T) noexcept
        {
            for (int k = 0; k < 2; ++k) lead[k] = l[k];
            reset();
            setStep(T);
        }
        void setStep(double T) noexcept { for (int k = 0; k < 2; ++k) g[k] = 3.141592653589793 * lead[k].pole * T; }
        void reset() noexcept { for (int k = 0; k < 2; ++k) x[k] = y[k] = 0.0; }
        double state(int k) const noexcept { return y[k] + g[k] * (x[k] - y[k]); }
        // the output of the next step as a straight line over its input
        void line(double& a, double& b) const noexcept
        {
            a = 0.0; b = 1.0;
            for (int k = 0; k < 2; ++k) {
                if (lead[k].pole <= 0.0) continue;
                const double inv = 1.0 / (1.0 + g[k]), low = 1.0 - lead[k].high;
                const double bk = lead[k].high + low * g[k] * inv;
                a = low * state(k) * inv + bk * a;
                b *= bk;
            }
        }
        double next(double in) noexcept
        {
            for (int k = 0; k < 2; ++k) {
                if (lead[k].pole <= 0.0) continue;
                y[k] = (state(k) + g[k] * in) / (1.0 + g[k]);
                x[k] = in;
                in = lead[k].high * in + (1.0 - lead[k].high) * y[k];
            }
            return in;
        }
    };
    DirectLoop direct_, directSaved_;
    int wrongSteps_ = 0, settling_ = 0;
    bool wrongUp_ = false;   // the side of the last wrong step
    double loopA_ = 0.0, loopB_ = 1.0, loopError_ = 0.0;   // feedback = a + b * speaker; what is missing from that
    double fbSaved_ = 0.0, owedSaved_ = 0.0, T_ = 1.0;
    double load_[4] = {}, vEq_ = 400.0, avg_[4] = {}, fadeIn_ = 1.0, fadeInc_ = 1e-4, avgK_ = 1e-3;
    // samples computed in small steps, see SmallSteps.hpp
    int sub_ = 1;
    bool pwFine_ = false;
    double pwIn_ = 0.0;
    BendGate pwGate_;
    Stepper<FenderPreampBlock> finStep_;
    Stepper<CfPreampBlock> cfStep_;
    Stepper<SteelPreampBlock> spStep_;
    Stepper<CarbonPreampBlock> cbStep_;
    Stepper<GoldPreampBlock> gpStep_;
    Stepper<GoldDriveBlock> gdStep_;
    Stepper<StackPreampBlock> stStep_;
    StageBlock::Saved v4bSaved_;
    PhaseInverterBlock::Saved piSaved_;
    DriverBlock::Saved drvSaved_[2];
    PowerBlock::Saved pwSaved_;
    double shownPlate_ = 0.0, shownK_ = 0.0;
    AmpProbe* probe_ = nullptr;   // the page "Inside the Amp" is open
    bool waving_ = false;         // this sample belongs to its small waveforms
    struct Rest { bool known = false; double supply[4] = {}, load[4] = {}; } rest_;
    double plateAcc_ = 0.0, screenAcc_ = 0.0, piAcc_ = 0.0, mixAcc_ = 0.0, preCurAcc_ = 0.0, preCur_ = 0.0;
    int osCount_ = 0, preCount_ = 0;
};

} // namespace ckt
} // namespace bf
