# Bluesglow against the originals

Up to 8.0 many schematics, forum threads and data sheets could not be read while Bluesglow was written, so some values came from memory or were estimates.
On 25 December 2026, right after 8.1, everything that was marked as assumed, and every value of the six amps, was compared with the sources again. This page is the result and the
basis of version 9.0. The columns "Bluesglow 8.1" show the state before. [What 9.0 does](#what-90-does) lists what has been changed since: L, G, T, B and K.

The effects were measured with trial versions and a recorded guitar: the loudspeaker played normally, the preamps so softly that nothing distorts, all knobs of the tone stacks at 5.

## Summary

| | What | Original | Bluesglow 8.1 | Effect of the correction |
|---|---|---|---|---|
| [L](#the-loudspeaker-as-a-load) | Loudspeaker as a load, all amps | 21 ohms at 3 kHz, 50 to 85 ohms at the resonance | 12 ohms, 28 to 50 ohms | 1.5 to 3.5 dB more presence above 1 kHz (Tweed: 1), up to 2 dB less from 165 to 400 Hz |
| [G](#gold-ods) | Gold ODS: tone stack, both overdrive stages, power supply | Tone stack with large pots that takes away little, large cathode capacitors, damped overdrive stages | Tone stack close to that of the Blackface | First stage and tone stack alone: 11 dB more bass, 7 dB more mids, 6 dB more treble for the next stage, so fuller and earlier warm. The voicing of the overdrive changes too |
| [T](#tweed-57) | Tweed '57: power amp | Two 5881 with fixed bias, GZ34, choke, feedback | Two 6V6 with cathode bias, 5Y3 | Preamp and power amp belong to two different amps. The original is louder, tighter and cleaner |
| [B](#brit-62) | Brit '62: tone stack, second stage, feedback | 56k / 270 pF, no capacitor at the cathode, strong feedback | 33k / 500 pF, 0.68 µF, a sixth of the feedback: values of the later model | 3 dB less gain in the bass, 6 dB less from 600 Hz to 4 kHz: darker, deeper, cleaner. A tighter power amp |
| [K](#blackface-65) | Blackface '65: last preamp stage, feedback, power supply | Cathode with capacitor, 3.3M / 220k in front of it, 47 ohms | No capacitor, 220k / 220k, 68 ohms | 5 dB more gain in this stage, but some 18 dB less in front of it than with MASTER at 10: the preamp stays clean longer, the power tubes break up first |
| [M](#microphones) | Ribbon microphone | Slightly raised from 2 to 5 kHz, flat up to 10 kHz | 2 dB down at 5 kHz, 5 dB at 10 kHz | 3 to 6 dB more from 3 kHz up. Matter of taste: the soft version is liked |

Confirmed: Steel '79 and Carbon '06 as far as anything is known about them, the parts of all pedals, the rectifier tubes, the dynamic microphone (within about 2 dB of the
published curve). How the middle control of Tweed and Brit is wired makes no audible difference.

## What 9.0 does

Loudspeaker load, Blackface, Tweed, Gold and Brit follow the drawings in every value of the tables below, with these results:

| At rest | Plates | Screens | Phase inverter | Preamp | |
|---|---|---|---|---|---|
| Blackface '65 | 420 V | 417 V | 329 V | 275 V | Drawing: 420 / 415 / 325 / 262 to 268 V |
| Tweed '57 | 432 V | 431 V | 387 V | 322 V | Drawing: 432 / 430 / 385 / 325 V |
| Gold ODS | 439 V | 438 V | 420 V | 293 V | Measured in number 124: 440 V at the plates of the power tubes, 190 V at those of the input tube (here 186), 200 V in the overdrive (192), 280 and 290 V at the phase inverter (286 and 290) |
| Brit '62 | 437 V | 434 V | 367 V | 314 V | The drawing has no voltages; 420 to 450 V at the plates of original amps |

**Chosen, because no source gives it:** grid bias of the Blackface −39.4 V instead of −35 V and of Tweed and Brit −45.8 V (drawing of the Tweed: −48 V), so that our tubes idle at the usual 22 and 38 mA; the
voltage in front of the rectifiers, so that the supply arrives at the values above under load. The drawing of the Tweed does not say how large its choke is: 4 H, 100 ohms, like the parts sold as a replacement.
Idle current of the Gold ODS: 38 mA per tube (its owner speaks of 70 % of the maximum).

**Feedback.** From the loudspeaker winding back to the phase inverter there is no delay in an amp. A program normally takes the value of the sample before, which makes a strong loop
unstable; so up to 8.1 it was weakened in the treble. In Tweed, Gold and Brit (since 9.0), and in Blackface, Steel and Carbon (since 9.1), both blocks are linearised in every step and the loop is solved as an equation,
with the cathode followers of the Steel in between. Up to 5 kHz the result is within 0.25 dB of the complete circuit. The Brit needs two small lead networks that keep the loop stable
above the audible range, Tweed, Gold and Steel one, Blackface and Carbon none. Level and distortion are the same at 4x and 8x (within 0.2 dB and 0.3 percentage points).

What it changed in 9.1, as the largest deviation from the ideal loop at 4x:

| | up to 8 kHz, before | now | up to 12 kHz, before | now |
|---|---|---|---|---|
| Blackface '65 | 1.0 dB | 0.14 dB | 3.1 dB | 0.44 dB |
| Steel '79 | 3.0 dB | 0.01 dB | 7.0 dB | 0.04 dB |
| Carbon '06 | 0.8 dB | 0.10 dB | 2.4 dB | 0.32 dB |

A straight line knows nothing of the grid current that holds a grid at +0.5 V, or of a plate that cannot go below its knee; both limits are built in. Where the result still does
not fit the loudspeaker, the step is taken once more; Eco does that only while there is time for it, or when such a state has lasted for some milliseconds. What is
missing after that is added to the next step, so that the errors cancel out in the audible range: 1 to 7 dB less aliasing below 20 kHz, 3 dB on average.

**MASTER.** The Gold ODS has one, a logarithmic pot. The other three originals have none, so 10 is the amp as it was built. 5 takes 3 dB away in front of the power amp, 2 takes 10.

**GAIN.** The pots are the ones of the originals, and with less gain behind them (the numbers on the knobs in this section are those of 9.0 to 12.x; since 13.0 [the pots also open as those of the originals](amps.md#how-the-knobs-turn)). For the same distortion as with 5 in version 8.1 GAIN has to be at about 8; the presets are converted. The most driven
ones would need more than the originals can give at 10 (12 dB with Cranked Vintage). When played normally they distort as much as before, but they clean up earlier when the guitar gets softer, as the originals do. OUTPUT of each preset is matched again, with a synthetic guitar and with recordings of a real one.

**Gold ODS.** From the input to the Ratio pot it is computed as two circuits; compared with ngspice, which gets everything in one, the deviation is −49 dB for soft and −43 dB for hard playing.

- *One knob for three.* The original has Volume, Level and Ratio. Up to 5 GAIN is the Volume pot of the clean channel. There the relay switches the overdrive in, Volume goes to 30 %, about
  where it is played, and from 5 to 10 GAIN turns Level up to the end. Ratio stays in the middle. At 5 both channels are equally loud and equally close to distortion, so the knob has no jump
- *Where it distorts.* The additional tube stage of 8.1 drove the power amp up to 28 dB over its limit in the overdrive. In the original the overdrive stages distort, and the power amp is
  only 2 to 4 dB above its limit with MASTER at 6.5. The overdrive holds its level as evenly as before (20 dB more at the input change it by less than 1 dB), but the spring reverb is no longer pulled up by the power amp: in the overdrive it is some 14 dB softer with REVERB at 3 and 4 dB with 7
- *Less gain.* The clean channel of 8.1 at GAIN 4 is the original with everything turned up; the overdrive of 8.1 at 8.6 is the original at 10. The noise at the end of the knob is 1 dB (BRIGHT on) to 7 dB (off) further below the playing
- *Tone controls.* Treble is a linear pot, and the stack takes less away. At the same settings the original has 3 dB more above 1 kHz and 3 to 5 dB less around 300 Hz. The presets
  therefore have TREBLE 1.5 lower and BASS 1 higher than in 8.1. What remains is the voice of this amp: some 2 dB more from 1 to 3 kHz, tighter low mids, a softer top in the overdrive
- *Left out:* the switches Rock / Jazz (it is at Rock) and Mid Boost (off), PAB, the FET input (only its current is there) and the effects loop. Spring reverb and tremolo, which the original does not have, sit in front of the master

**The loudspeaker when it moves far.** With the new load the distortion had to be fitted again. D. T. Yeh, B. Bank and M. Karjalainen measured a 12" speaker in an open cabinet with a laser (DAFx 2008).
Under their conditions (resonance at 71 Hz with 117 ohms, 22 V) the model gives:

| Harmonics 2 / 3 of the motion | 70 Hz | 100 Hz | 140 Hz | 200 Hz |
|---|---|---|---|---|
| Measured (100 and 200 Hz estimated from the sound pressure) | −23 / −24.5 dB | −36 / −37 dB | −42 / −51 dB | −43 / −51 dB |
| Model | −24 / −22 dB | −33 / −38 dB | −42 / −47 dB | −44 / −57 dB |

In a closed cabinet the air is an additional, linear spring, so only a part of the stiffness changes with the travel. How far the other speakers move in a linear way is still an estimate.

## The loudspeaker as a load

A loudspeaker is not an 8 ohm resistor. Tube amps with little feedback get louder where its impedance is higher: at the resonance and in the treble. The manufacturers publish measured
curves (ohms, read from the drawings):

| | 100 Hz region (peak) | 400 Hz | 1 kHz | 3 kHz | 5 kHz | 8 kHz |
|---|---|---|---|---|---|---|
| Jensen C12N, 8 ohms | 71 | 7.4 | 13 | 21 | 29 | 42 |
| Jensen P12N, 8 ohms | 58 | 7.4 | 12 | 21 | 30 | 43 |
| Jensen P10R, 8 ohms | > 100 | 7.5 | 10 | 16 | 21 | 29 |
| Eminence Legend 1058, 8 ohms | 85 | 8 | 10 | 14 | 18 | 24 |
| **Bluesglow 8.1** | 28–50 | 6.7 | 7 | 12 | 17 | 21 |

They are measured in free air at a low level. In a cabinet, and played loud, the peak is lower and wider. The voice coil needs 1.4 mH parallel to 30 ohms (12") or 0.9 mH parallel to 20 ohms
(10") instead of 0.5 mH and 20 ohms; that follows the curves up to 8 kHz with a mean deviation of less than 1 dB. The response of the cones is fitted to curves at constant voltage and must stay as it is.

## Gold ODS

The amps of this kind differ from one to the next. The best documented one is number 124 (1984, changed in 1988): several people traced it, measured its voltages and drew a complete
schematic. The first version of this table was put together from single posts and got some of it wrong (middle and bass as one chain, 20M instead of 40M, the feedback, the supply); this is
what the drawing says.

| | Original (#124) | Bluesglow 8.1 |
|---|---|---|
| Input stage | 33k, 100k / 1.5k / 10 µF | 0.68 µF |
| Tone stack | 2 nF and 300 pF in series, treble 250k linear; slope 150k; 0.1 µF to bass 500k (1 nF across it) and 10k; 10 nF to middle 250k. Middle and bass go to ground separately | 330 pF, 100k, 47 nF, 10 nF, 250k / 250k / 25k in one chain |
| Second stage | Volume 1M with 300 pF, 220k with 500 pF at the grid, 1.5k / 10 µF, local feedback through four times 10M, 50 nF at the output | 120 pF, no resistor, no feedback, 22 nF |
| Way into the overdrive | 220k and a 350k trimmer, set to 100k above ground | none |
| Overdrive stages | Both 100k / 1.5k / 4.7 µF, 68k and 180k at the grids, 270 pF from plate to cathode | 1 µF and none, no resistors at the grids, no 270 pF |
| Between and behind them | 10 nF, 100k, **Level** 250k; then 5 nF, 150k, **Ratio** 100k | 10 nF; 22 nF |
| Master | 1M with 15 pF, 20 nF, straight into the phase inverter | One more tube stage in front of it |
| Phase inverter | 110k / 120k with a 5k trimmer, 820 / 24k, 0.1 µF to the power tubes | 82k / 100k, 22 nF |
| Feedback | 4.7k from the 4 ohm winding to 390 ohms, presence 2k with 1 µF | 820 to 40 ohms |
| Supply | 150 µF, choke, 20 µF, 2.2k, 20 µF, 22k, 20 µF, 2.2k, 20 µF | 70 µF, 4.7k, 10k |
| Power tubes | Four 6L6 at 440 V, 5.1k and 470 ohms each, Twin Reverb iron | Two 6L6 |

## Tweed '57

The preamp is that of the Bassman 5F6-A: 12AY7, cathode follower, tone stack. The power amp is that of a small tweed combo: two 6V6 with cathode bias behind a 5Y3. No such amp was
ever built.

| | Original (5F6-A) | Bluesglow 8.1 |
|---|---|---|
| Power tubes | Two 5881 at 432 V, fixed bias −48 V | Two 6V6, cathode bias |
| Rectifier, supply | GZ34, 40 µF, choke, 20 µF, 4.7k, 20 µF, 10k, 8 µF: 432 / 430 / 385 / 325 V | 5Y3, 16 µF each, 1k, 10k, 22k |
| Feedback | 27k from the 2 ohm winding to the presence control (5k, 0.1 µF) | 27k to 1.5k |
| First stage | Both halves share 820 ohms and 250 µF | 1.2k and 25 µF |
| Between the plates of the inverter | 47 pF | missing |
| Loudspeakers | 4x10 | 4x10 |

## Brit '62

Compared with the factory drawing of the JTM45 and four amps from 1964 to 1966 that were traced by a repair shop.

| | Original | Bluesglow 8.1 |
|---|---|---|
| Tone stack | 56k, 250 to 270 pF, 22 nF, 22 nF | 33k, 500 pF (from 1967 on) |
| Second stage | 820 ohms without a capacitor | 0.68 µF (from 1967 on) |
| To the power tubes | 0.1 µF | 22 nF |
| Mixing resistor | 270k, bridged by about 500 pF | 250k, no capacitor |
| BRIGHT | 500 pF in the drawing; 100 pF, 250 pF or none in the traced amps | 500 pF. Since 9.1 100 pF, as [measured](real-devices.md#brit-62) at a real one |
| Feedback | 27k from the 16 ohm winding to the presence control (5k, 0.1 µF) | 27k from 8 ohms to 800 ohms |
| Supply | 32 µF, choke 20 H, 32 µF, 8.2k, 16 µF, 10k, 16 µF | the same but 3 H and 10k |

## Blackface '65

Compared with the factory drawing of the Deluxe Reverb AB763.

| | Original | Bluesglow 8.1 |
|---|---|---|
| In front of the last preamp stage | 3.3M bridged by 10 pF, 220k to ground | 220k and 220k, the MASTER |
| Last preamp stage | 820 ohms, 25 µF, shared with the return of the reverb | 820 ohms, no capacitor |
| Tremolo | The 50k control loads this stage | no load |
| Feedback | 820 to 47 ohms | 820 to 68 ohms |
| Supply | 32 µF, choke, 16 µF, 10k, 16 µF, 10k, 16 µF: 420 / 415 / 325 V, bias −35 V | 20 µF each, 4.7k and 10k |
| Leakage inductance of the output transformer | 15 to 18 mH | 12 mH |

The original has no MASTER. It should then be the one place where Bluesglow adds something, with the original at 10.

## Microphones

In dB against 1 kHz, from afar:

| | 100 Hz | 200 Hz | 3.5 kHz | 6 kHz | 10 kHz | 15 kHz |
|---|---|---|---|---|---|---|
| Dynamic, published (SM57) | −4 | 0 | +3 | +6.5 | +2.5 | −5 |
| Bluesglow 8.1 | −4 | −1 | +2 | +5 | +1 | −6 |
| Ribbon, published (R-121) | 0 | 0 | +3 | +2 | +0.5 | −1.5 |
| Bluesglow 8.1, with its low cut | −3 | −1 | −1 | −3 | −5 | −12 |

## The knobs

What a knob does at 3 or at 7 depends on the pot. Up to 12.0 the pots of all amps opened along the same smooth curves. For 13.0 each was compared with the drawings and parts lists:

| | Original | Bluesglow 9.0 to 12.x | What 5 on the old knob is now |
|---|---|---|---|
| Tweed '57, Brit '62: TREBLE, MIDDLE | linear | both opened too late | 2.7, 3.2 |
| Tweed '57, Brit '62: GAIN | audio, 10 % in the middle | 20 %, 21 %: opened too early | 5.8, 5.9 |
| Blackface '65: GAIN, TREBLE | 30 % in the middle | 13 %, 27 % | 3.0, 4.6 |
| Blackface '65: MIDDLE | fixed 6.8 kΩ | a pot of 10 kΩ, 6.8 kΩ at about 8 | 2.8; the original is at 5 |
| Steel '79: TREBLE | audio | opened too early | 6.3 |
| Gold ODS: PRESENCE | 2 kΩ | 2.5 kΩ | |
| REVERB | linear, behind the springs | opened slowly, and went twice as far | 5; 3 is now 1.8, 7 is 9.8 |
| Tremolo: SPEED | 3M reverse audio: 3.1 to 10.8 per second | 1.5 to 9.5, evenly | 3.7 |
| Tremolo: INTENSITY | 50 kΩ reverse audio across the signal, the photo cell at its wiper | controlled the current of the lamp | 7.0 |

Everything else moved by a few tenths. What is louder or brighter at the same number has not become another amp: the circuit is the same, only the way to a setting is that of the original. Older projects and presets [are converted](manual.md#projects-from-12x-and-older).

**How loud the springs are** at a given REVERB was calculated once more from the drawing: 28 mA in the tank at full drive of the 12AT7, 0.133 to 0.178 V per ampere [measured at such tanks](https://sound-au.com/project203.htm), a gain of 45 in the
stage behind them, then 3 nF, the pot of 100 kΩ, and 470 kΩ into 220 kΩ. The level that 5 had in 12.0 comes out for the middle of the pot, so 5 stayed where it was.

## Still not published anywhere

- Steel '79: bass and middle capacitors, transformer data. Carbon '06: what MID and DEEP switch
- How the coil of a spring tank saturates when it is driven hard. The tanks themselves are measured by now ([the spring tank](amps.md#the-spring-tank-what-is-calculated-what-is-assumed))
- The hysteresis of the output transformers

## Sources

- Factory drawings: [Bassman 5F6-A](https://el34world.com/charts/Schematics/files/Fender/Fender_bassman_5f6a.pdf),
  [Deluxe Reverb AB763](https://el34world.com/charts/Schematics/files/Fender/Fender_deluxe_reverb_ab763.pdf),
  [JTM45](https://el34world.com/charts/Schematics/files/Marshall/Marshall_jtm45_readable.pdf)
- Traced JTM45 amps: [1015](https://marstran.com/64%201015.htm), [1479](https://marstran.com/66%201479.htm), [offset](https://marstran.com/Offset.htm),
  [6514 PA](https://www.marstran.com/6566%206514PA.htm)
- Overdrive Special: [EVATCO, values by year](https://www.evatco.com.au/blog/valve-amp-blog/dumble-overdrive-special-how-it-gets-that-smooth-gain/),
  [D-Tone Amps](https://www.d-toneamps.com/dumble-overdrive-special.html), The Amp Garage about [number 124](https://ampgarage.com/forum/viewtopic.php?t=5679), its
  [complete schematic](https://el34world.com/Forum/index.php?topic=26774.0) (attached to the thread) and [parts](https://ampgarage.com/forum/viewtopic.php?t=1504), the [phase inverter](https://ampgarage.com/forum/viewtopic.php?t=954) and the [feedback](https://ampgarage.com/forum/viewtopic.php?t=5719),
  [measurements of a complete amp](https://schematicheaven.net/dumbleamps/dumblenotes.pdf)
- Steel String Singer: The Amp Garage, [layouts of 001, 002 and 004](https://ampgarage.com/forum/viewtopic.php?p=397996), [002](https://ampgarage.com/forum/viewtopic.php?p=416801)
- [Leakage inductance of output transformers](https://ampgarage.com/forum/viewtopic.php?p=475789)
- Loudspeakers, impedance curves: Jensen [C12N](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_C12N___Jensen_Loudspeakers.pdf),
  [P12N](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_P12N___Jensen_Loudspeakers.pdf),
  [P10R](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_P10R___Jensen_Loudspeakers.pdf),
  [Eminence Legend 1058](https://www.fullcompass.com/common/files/22090-LEGEND1058SpecSheet.pdf)
- Microphones: [Shure SM57](https://collegeofsanmateo.edu/theatre/docs/sm57_specsheet.pdf), [Royer R-121](https://media.sweetwater.com/store/media/r121_R-121cutsheet.pdf)
- [Spring reverb tanks](https://www.amplifiedparts.com/tech_corner/spring_reverb_tanks_explained_and_compared)

The names of amps, loudspeakers, microphones and manufacturers only say what Bluesglow was compared with. It is not connected with these companies.
