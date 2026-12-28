# The pedals as circuits

From 8.0 on, the four drive pedals are circuits like the amps: every resistor, capacitor, diode and transistor of the signal path is in the
calculation, with the real voltages between 0 and 9 V. Up to 7.0 they were filters and distortion curves that imitated the result. In 8.1 the
compressor, the wah and the vibe followed, and 12.0 brought two boosters. In 13.0 the last two, *Pure Boost* and *Bucket Echo*, were rebuilt after real
devices, the *Velvet Breaker* became a pedal of its own, and the *Octave Fuzz* is new. So all twelve pedals are circuits now.

What this changes when you play:

- **The guitar is part of the fuzz.** Its input has almost no resistance, so pickup, volume pot and cable belong to the circuit. Turned down
  a little at the guitar, the fuzz cleans up and gets glassy, and behind another pedal it sounds different from right behind the guitar.
- **The clean signal stays in the overdrives.** In the Screamer it always passes below the distortion, in the Golden Blend it has two paths of
  its own. That is why both keep the attack of the pick.
- **The compressor follows light, not a formula.** A photocell cannot follow quickly: the pick gets through, and the note comes back slower the longer it
  was held down.
- **The wah gives way.** Its peak is made by an amplifier with 9 V. A loud note at the peak uses it up, and the peak gets lower and wider while the note is
  loud: it barks instead of whistling.
- **The vibe breathes.** Its lamp is dark most of the time and then flares up. At high speed lamp and photocells no longer keep up.
- **The echo hides its own noise**, as the real one: a compressor in front of the chip, an expander behind it, and filters all round. Each repeat goes through all of this again and comes back softer and rounder, and from about the middle of
  REPEATS on the echo feeds itself.
- **The boosters are not clean.** The *Pure Boost* adds a little of the octave, more of it the louder one plays. The transistor of the *London Treble* bends one side of the wave first and gives way softly. The *Radio Boost* holds the peaks with a photocell before its chip clips.
- **Pedals see the voltage of the guitar**, the same one in front of every amp. How sensitive an amp is comes after the pedals.

From 11.0 on, the pedals can stand [in any order](manual.md#the-order-of-the-pedals). The two fuzzes, the wah, *London Treble* and *Radio Boost* are connected to the pickup and the cable when no other pedal that is on comes before them, and to the output of that pedal otherwise.

## Checks

Every pedal was written down a second time as a complete circuit for the simulator ngspice, with its own models for diodes and transistors, and
played with the same signal. The harmonics up to 8 kHz agree:

| Pedal | Signal | Deviation from ngspice |
|---|---|---|
| Green Screamer | 0.1 V, 1 kHz, DRIVE 5 | −58 dB |
| Velvet Breaker | 0.2 V, 1 kHz, DRIVE 5 | −56 dB |
| Golden Blend | 0.1 V, 500 Hz, GAIN 6 | −60 dB |
| Round Fuzz | 10 mV and 0.2 V, 500 Hz, FUZZ 8 | −62 and −66 dB |
| Octave Fuzz | 50 mV with FUZZ 5, 0.3 V with FUZZ 9.8, 500 Hz | −52 and −45 dB |
| Pure Boost | 0.1 V; 0.4 V with FAT; 500 Hz, BOOST 10 | −72 and −70 dB |
| Bucket Echo, only its filters | 100 Hz to 4 kHz | below 1 dB |
| Studio Comp | 0.1 V, 500 Hz, SUSTAIN 5, settled | −39 dB |
| Liquid Vibe, the light held still | 0.1 V and 1 V, 500 Hz | −37 and −32 dB |
| Blues Wah | 0.3 V and 1.5 V at the peak, 1 kHz | −21 and −23 dB |
| London Treble | 10 mV and 0.2 V, 1 kHz, BOOST 10 | −77 and −69 dB |
| Radio Boost | 0.2 V with LIMIT 5, 0.1 V with LIMIT 10, 1 kHz, settled | −56 and −69 dB |

The three pedals of 8.1 are calculated with simpler transistors than ngspice has, which costs far less computing time. What is left are differences in level of up to
1 dB, and in the wah a peak that lies up to 5 % beside that of ngspice.

`circuit_test` repeats this comparison ([Testing](testing.md)). It proves that the circuit is calculated correctly, not that the parts have exactly
these values: tolerances of old parts, above all of germanium transistors, are much larger than all deviations above.

## Pure Boost

Two amplifier stages with field-effect transistors, one behind the other, and a volume pot. Built after a boost pedal that many blues players use to push a tube amp; it was a filter with a fixed curve up to 12.0.

| Part of the circuit | Values |
|---|---|
| Supply | the 9 V are doubled inside: 17.2 V |
| Each stage | 0.22 µF, 1 MΩ to ground; 4.7 kΩ at the drain, 680 Ω at the source |
| Transistors | 2N5458: 6 mA, 4 mS, −3 V, the middle of the data sheet |
| FAT | bridges the 680 Ω of the first stage with 10 µF and puts 15 nF across the output |
| Output | 0.22 µF, 1 nF, pot 250 kΩ |

**The knob is a volume pot.** Both stages always work at full gain, 24.5 dB together, and BOOST decides how much of it goes on. So the pedal is as loud as the guitar at about 0.6 of 10, and what is above that pushes the amp.
Nothing in it has a hard limit: a field-effect transistor follows a square law, which adds a little of the octave, the more the louder one plays. A strong pickup bends in the second stage, whatever BOOST says.

**FAT** gives 32 dB instead of 24.5 in the mids and takes some of the highs away. On the original one pulls the knob for it.

What the pedal hangs on matters less than with a fuzz: its input has 1 MΩ, as an amp.

Sources: circuit traced by [Revolution Deux](https://revolutiondeux.blogspot.com/2012/02/keeley-katana-boost.html); data of the transistor from published SPICE models ([one](https://github.com/hanhha/SPICELIB/blob/master/jfet.lib), [another](https://github.com/sergev/vak-opensource/blob/master/hardware/ngspice/colpitts/2n5458.lib)). Single transistors of this type differ
a lot from each other; the values here are those in the middle.

## London Treble

The treble booster of the middle sixties: one germanium transistor and nine parts. British blues guitarists used it to push amps that were too dark and not loud enough by themselves.

| Part of the circuit | Values |
|---|---|
| Input | 4.7 nF, straight from the guitar: pickup, volume pot, cable. RANGE puts 6.8 nF (MID) or 22 nF (FULL) beside it |
| Base | 470 kΩ to the battery, 68 kΩ to ground |
| Transistor | OC44, germanium: 3.9 kΩ and 47 µF at the emitter |
| Boost | pot 10 kΩ, the load of the collector; the output is taken from its wiper |
| Output | 10 nF, 1 MΩ of the amp |
| Battery | 9 V |

**It is not a treble control.** The transistor amplifies everything, but the small capacitor works into some 10 kΩ and lets the lows starve: with BOOST at 10, 1.6 kHz come out 33 dB louder and 100 Hz 10 dB. MID gives the lows
7 dB more, FULL 14 dB. The original has only the first of the three; the other two are common in later versions of the circuit.

**It is not clean either.** The transistor rests at 6.6 V of 9, so the wave has 2.4 V of room on one side and more than twice of that on the other. It bends on one side first. That adds above all the second harmonic, the octave: 6 % at 0.1 V, 16 % at 0.2 V,
and always more of it than of the third. The transistor is calculated with the full equations of Gummel and Poon, with the values that were measured on a real OC44.

**The guitar belongs to it**, as with the fuzz. The pedal loads the pickup heavily, and that takes the edge off: with a single coil 5 kHz come out 16 dB softer than behind another pedal, compared with 400 Hz. Turned down to 7 or 5 at *Guitar & Cable*,
the distortion goes (from 29 % to 2 and 1 %, with 0.3 V and BOOST at 6.5), and the highest notes come forward again, because the volume pot now stands between pickup and pedal. Another pedal that is on in between takes this load away.

BOOST has the curve of a logarithmic pot, which stands at 15 dB (2 kHz) in the middle. Old pots differ a lot here.

Sources: B. Holmes, M. Holters, M. van Walstijn, "Comparison of germanium bipolar junction transistor models for real-time circuit simulation", DAFx 2017
([page of the authors](https://bholmesqub.github.io/DAFx17/)); circuit: [ElectroSmash](https://electrosmash.com/posts/dallas-rangemaster-analysis/) and Aion FX, "Radian".

## Radio Boost

The first good wireless system for guitars, of 1976, made the sound a little louder, denser and more direct. A well-known lead guitarist of a hard rock band liked that so much that he used it in the studio, where nobody needs a wireless. Today it is built as a
pedal without the radio. This is its way of the signal:

| Part of the circuit | Values |
|---|---|
| Input | 2 kΩ, INPUT 100 kΩ, 1 µF |
| First op-amp | 1 MΩ to ground; 2 kΩ + 10 µF to ground; 15 kΩ, 120 pF and the photocell in the feedback: gain 8.5 at most |
| Limiter | second op-amp with 10 kΩ and LIMIT (100 kΩ), behind it a bridge of Schottky diodes with 1 kΩ and the light-emitting diode, which shines on the photocell |
| Divider | 1 µF, 2 kΩ, 1 nF, 8.2 kΩ, 2 kΩ, 100 nF |
| Power amplifier chip | gain 20, input 50 kΩ, clips at ±3.75 V |
| Output | 10 µF, 10 Ω, OUTPUT 1 kΩ |

**INPUT** decides how hard the pedal works, **LIMIT** how early the light takes the gain back, **OUTPUT** how hard the amp behind it is pushed. All at 5 it is a boost of 16 dB, all the way up of 28 dB. With INPUT and LIMIT at 10 a normal stroke (0.1 V) loses
3 dB and a very hard one 7 dB; with INPUT at 5 it is 2 and 5 dB. The pick gets through first, because the photocell needs a moment. When the signal is still too strong for the chip, it clips hard and evenly on both sides. The bar in the pedal shows what the limiter takes away.

**Left out on purpose:** the radio link, and the circuit that compresses the signal before it is sent and expands it afterwards. The two were made to cancel each other out, and what they really left behind in an old unit is documented nowhere.

The photocell is the one of the [compressor](#studio-comp), with the light-emitting diode from the data sheets. Which optocoupler the original had is not known for certain, and the types that are used for it differ a lot.
With a cell of a third of the resistance the limiter takes away about one and a half times as many decibels, with three times the resistance about half. So LIMIT is a matter of taste here, more than of a number.

Sources: Aion FX, "Gale" (circuit and values); data sheets of the chip [LM386](https://www.ti.com/lit/ds/symlink/lm386.pdf) and of the optocouplers [NSL-32](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/5337/NSL-32_Rev.A_Aug.19,2021.pdf) and
[VTL5C3](https://akizukidenshi.com/goodsaffix/vtl5c3.pdf); history: [Wikipedia](https://en.wikipedia.org/wiki/Schaffer%E2%80%93Vega_diversity_system).

## Green Screamer

An op-amp with two silicon diodes in its feedback. The gain only applies above 720 Hz, and never to the clean signal.

| Part of the circuit | Values |
|---|---|
| Input | 1 kΩ, 20 nF, 510 kΩ, emitter follower, 1 µF, 10 kΩ |
| Gain | 4.7 kΩ + 47 nF to ground; 51 kΩ + 500 kΩ pot, 51 pF and the diodes in the feedback |
| Diodes | 1N914: 2.52 nA, ideality 1.752 |
| Tone | 1 kΩ, 0.22 µF, 10 kΩ; op-amp with 1 kΩ feedback; 20 kΩ pot between its inputs, wiper over 220 Ω and 0.22 µF to ground |
| Output | 1 µF, 100 kΩ pot |

Source: D. T. Yeh, J. S. Abel, J. O. Smith, "Simplified, physically-informed models of distortion and overdrive guitar effects pedals", DAFx 2007.

## Velvet Breaker

Up to 12.0 this was the BB voice of the *Green Screamer*. Now both can be on at the same time.

Two op-amps with the gain pot between them, so it works on both. The first lifts mids and highs, from about 200 Hz on. The diodes at the second, two in series in each direction with
6.8 kΩ, set in late and never limit completely.

| Part of the circuit | Values |
|---|---|
| Input | 10 nF, 1 MΩ |
| First op-amp | 27 kΩ, bridged by 33 kΩ + 10 nF, and 10 nF from there to ground; one side of the pot (100 kΩ) and 10 pF in the feedback |
| Second op-amp | The other side of the pot, 9.4 kΩ and 0.11 µF at the input; 220 kΩ and the diodes with 6.8 kΩ in the feedback |
| Tone, output | 1 kΩ, 25 kΩ pot, 10 nF at its end; 6.8 kΩ, 10 nF, 100 kΩ pot |

Up to 9.0 the network at the first op-amp was wired wrongly and some parts were missing, which made the voice too bright. The circuit above differs from two real pedals, an original and a
reissue, by [0.1 and 0.2 %](real-devices.md#pedals). Source: [General Guitar Gadgets, original Bluesbreaker](https://generalguitargadgets.com/effects-projects/distortion/bluesbreaker/),
with the values its drawing gives as the factory's alternative.

The three knobs turn as before, so an older project with this voice sounds the same in the new pedal.

## Golden Blend

Three ways lead to the summing op-amp: the lows (below about 100 Hz), the clean signal with lifted mids, and the overdrive with two germanium diodes to
ground. The gain pot is a double one. Its second half takes the clean signal back while the gain goes up.

| Part of the circuit | Values |
|---|---|
| Input | 10 kΩ, 0.1 µF, 1 MΩ, op-amp as a buffer |
| Overdrive | 0.1 µF; 10 kΩ and 68 nF; pot 100 kΩ; 2 kΩ, 15 kΩ and 82 nF; 422 kΩ and 390 pF; 1 µF, 1 kΩ, diodes, 1 µF, 47 kΩ |
| Diodes | 1N34A: 2.6 µA, ideality 1.6, 7 Ω |
| Lows | 1.5 kΩ, 1 µF, 15 kΩ |
| Clean signal | 5.1 kΩ and 68 nF; 1.5 kΩ; 390 nF + 1 kΩ; pot 100 kΩ; 27 kΩ, 27 nF + 12 kΩ, 22 kΩ + 2.2 nF |
| Sum | 392 kΩ, 820 pF |
| Treble | 100 kΩ twice; 1.8 kΩ, pot 10 kΩ, 4.7 kΩ; 3.9 nF; 4.7 µF, 560 Ω, output pot 10 kΩ |

Source: J. Chowdhury, "A comparison of virtual analog modelling techniques for desktop and embedded implementations", CCRMA, Stanford University, 2020.

## Round Fuzz

Two germanium transistors. The second one feeds back to the base of the first one, and the fuzz pot takes this feedback away for the signal.

| Part of the circuit | Values |
|---|---|
| Input | 2.2 µF, straight from the guitar: pickup, volume pot, 100 pF of cable per meter. Behind another pedal: 10 kΩ |
| First transistor | 33 kΩ to the battery, 100 kΩ feedback, current gain 80 |
| Second transistor | 330 Ω + BIAS to the battery, 1 kΩ fuzz pot with 20 µF, current gain 120 |
| Output | 10 nF, 500 kΩ pot, 300 pF of cable |

The parts are those commonly given for this circuit; the data of the transistors are typical values, chosen so that the operating points are right.
Real ones differ a lot from each other, no two of these pedals sound the same.

That the transistors were selected matters. Measured data of old AC128 are published (B. Holmes, M. Holters, M. van Walstijn, "Comparison of germanium
bipolar junction transistor models for real-time circuit simulation", DAFx 2017). Those pieces leak several times as much as the ones used here. With them
and the usual resistors, ngspice puts the second transistor at 6.8 V instead of 4.3 V: badly biased, with less gain, and tearing off. They would need about
27 kΩ in place of 12.5 kΩ. So the values here stand for a pair with little leakage, as it was picked for a pedal that works.

BIAS is a trimmer inside the real pedal. In the middle, the second transistor rests at about half the battery voltage, as it is usually set. To the
left it moves to the end: notes tear off and spit, as with a battery that is dying. To the right the fuzz gets smoother and more even.

Both pots of the fuzz carry direct current, so on the real pedal they thump and crackle when turned. That is left out: here the capacitors follow
the knob at once.

## Octave Fuzz

The fuzz of the late sixties with the octave above. Three silicon transistors make a fuzz, a small transformer turns the wave into two, one of them upside down, and two germanium diodes let through whichever is higher at the moment. Then both
halves of the wave point upwards: twice as many of them, one octave higher.

| Part of the circuit | Values |
|---|---|
| Input | 0.1 µF, straight from the guitar; 680 kΩ to ground, 820 kΩ and 180 kΩ to the battery |
| First transistor | 2N5087, a PNP: 220 kΩ at the collector, feedback over 47 kΩ and 1 kΩ |
| Second and third | 2N4401: 22 kΩ; 1.2 kΩ at the collector, 470 Ω and 220 µF at the emitter |
| Fuzz | pot 1 kΩ with 100 µF: takes the feedback away |
| Transformer | behind 33 µF: 600 Ω to 1500 Ω with a centre tap, 45 Ω of copper, 0.2 H |
| Diodes | germanium, one for each half of the wave, into the volume pot of 500 kΩ |
| Supply | 9.3 V |

**When the octave comes out.** Two halves of a wave are only alike when the wave is close to a sine. That is so with the pickup at the neck, the tone turned down, and single notes from about the twelfth fret on. Low notes and chords give a rough, tearing fuzz. Two notes at once
give their sum and difference, as a ring modulator does.

**OCTAVE** off disconnects one of the diodes. One half of the wave remains: a nasal fuzz without the octave. Many copies of the pedal have this switch.

The iron core of the little transformer is small. It lets go of the lows, which gives the pedal its nasal, thin tone. Here it is a coil that does not saturate.

Sources: madbean pedals, "Retrograde" (circuit and values); [Fuzz Central](https://fuzzcentral.ssguitar.com/octavia.php); data of a [transformer of this size](https://www.electrokit.com/en/product/xicon-42tm022-audiotransformer-1500-600-ohm/) and of the
[2N5087](https://farnell.com/datasheets/59723.pdf).

## Bucket Echo

A chip with 2048 capacitors passes the signal on like a chain of people passes buckets, one step with every pulse of a clock. TIME sets the clock. Built after the analogue echoes of the early eighties, the kind that sits on the boards of many blues players for short, soft echoes.

| Part of the circuit | Values |
|---|---|
| Treble up and down again | 47.5 kΩ, across it 6.8 nF + 10 kΩ, in front; the same network in the feedback of the last op-amp |
| Compressor, expander | NE570: the mean of its own output sets the gain, 2 ms |
| Filter in front of the chip | 10 kΩ three times; 6.8 nF, 100 nF, 330 pF; transistor as a follower |
| Filters behind it | 10 kΩ four times; 2.2 nF, 33 nF, 1 nF, 39 nF, 330 pF; two followers |
| Repeats | pot 50 kΩ, 0.22 µF and 22 kΩ back into the compressor |
| Mix | pot 50 kΩ, 47.5 kΩ into the last op-amp. The dry signal passes beside it |

What comes from this:

- **The echoes are dark and round, with a little hump.** The filters cut from 2.5 kHz on and lift the range round 1.5 kHz by up to 6 dB, because the followers have a resistance of their own (85 Ω, from their current). Compressor and expander double what the filters do.
- **Hard strokes come back softer.** The compressor needs a moment. Until then the chip gets too much and rounds the attack off.
- **REPEATS feeds itself from about 4.5 to 5 on**, as the pedals of this kind do: the lifted mids come back louder than they were. The echo then grows by itself until the compressor holds it. Mind the volume.
- **From 300 ms on there is grain.** The clock is down to 6.8 kHz there, and what the filters leave folds back. The original ends at 300 ms. Up to 600 ms the chain gets longer instead of the clock slower, as with a second chip.
- **Turning TIME bends the pitch** of what is on its way.

The noise of the chip is left out on purpose: a driven amp would turn it up.

Sources: Aion FX, ["Amethyst"](https://aionfx.com/app/files/docs/amethyst_documentation.pdf) (circuit, clock); madbean pedals, "Aquababy"; [data sheet of the chip](https://cricklewoodelectronics.com/Datasheets/v3205d.pdf);
C. Raffel, J. Smith, ["Practical modeling of bucket-brigade device circuits"](https://colinraffel.com/publications/dafx2010practical.pdf), DAFx 2010.

## Studio Comp

A light-emitting diode shines on a photocell, and the photocell takes the signal down in front of the amplifier. The detector listens behind the amplifier. So
SUSTAIN sets how much is amplified, and the photocell takes back what is too much.

| Part of the circuit | Values |
|---|---|
| Input | 100 nF, 475 kΩ, transistor as a buffer |
| Divider | 330 nF, 100 kΩ, the photocell to ground |
| Amplifier | 100 nF, 475 kΩ; 3.32 kΩ + 1 µF to ground; 6.81 kΩ + pot 100 kΩ and 100 pF in the feedback: gain 3 to 33 |
| Detector | one transistor for each half of the wave, behind 10 nF with 221 kΩ and a diode: only the peaks open it. It pulls 2.2 µF down |
| Light | the 2.2 µF feed the diode over 3.32 kΩ: this sets how fast the light fades |
| Output | 100 nF, 10 kΩ, pot 100 kΩ |

The photocell is a small optocoupler of the kind with 10 MΩ in the dark. Its data sheet gives the resistance against the current of the diode (42 kΩ at 1 mA,
16 kΩ at 2 mA) and how it rises after the light went out. In the dark the resistance grows evenly with time, which is what physics expects when charge carriers
vanish in pairs. So one equation is enough for both directions, and the well-known behaviour follows from it: the first half of the compression is gone after some 20 ms,
the rest takes tenths of a second.

BLEND does not exist in the original; at 10 only the compressed signal is heard.

Sources: data sheets of the optocouplers VTL5C3 and VTL5C4; published circuit of a compressor of this type
([Aion FX, "Quartz"](https://aionfx.com/app/files/docs/quartz_documentation.pdf)).

## Blues Wah

A coil and a capacitor of 10 nF are a resonator at the base of a transistor. The transistor drives the other end of the capacitor with its own amplified output, over
the pot under the pedal. The more it does so, the larger the capacitor seems, and the lower the peak.

| Part of the circuit | Values |
|---|---|
| Input | 10 nF, 68 kΩ |
| Resonator | coil 500 mH with 33 kΩ across it (RESO: 100 to 11 kΩ), 1.5 kΩ to the base, 10 nF |
| First transistor | 22 kΩ, 390 Ω, current gain 350; bias over 470 kΩ, 82 kΩ and 4.7 µF |
| Pedal | 0.22 µF, pot 100 kΩ, second transistor as a buffer, 10 kΩ |

The peak goes from 450 Hz to 1.8 kHz and is 14 dB high, and the lows below it are missing. Straight behind the guitar, the input takes some of the treble of the pickup:
*Guitar & Cable* belongs to the circuit, as with the fuzz.

"Auto" does not exist in the original: there an envelope of the signal moves the pedal.

Source: ElectroSmash, circuit analysis of the inductor wah.

## Liquid Vibe

Four stages, in each of which a photocell and a capacitor turn the phase. The capacitors are far apart (15 nF, 220 nF, 470 pF, 4.7 nF). A lamp in the middle moves
all four photocells.

| Part of the circuit | Values |
|---|---|
| Input | 22 kΩ, 47 kΩ, 1 µF; three transistors with feedback, gain 2.5 behind the divider |
| Stage | transistor with 4.7 kΩ at collector and emitter; capacitor from the collector; 1 µF, photocell and 4.7 kΩ from the emitter; bias over 100 kΩ, 1 µF |
| Mixer | chorus: 100 kΩ from the preamp and 100 kΩ from the last stage; vibrato: only the last stage |

The phase stages are not ideal. From the collector comes 1.14 times as much as from the emitter, so the effect also changes the level, most of all in the bass. And loud notes
run into the 15 V of the supply, first downwards.

**Lamp and photocells** are the heart of it, and no data sheet exists for them. The light is calculated from the temperature of the filament: the current heats it, it cools by radiation,
and its light at 600 nm follows Planck's law, which makes it grow about twelve times as fast as the temperature. The photocells follow the same equation as in the compressor. The seven constants
(idle current and swing of the lamp, inertia of the filament, brightness, steepness, speed and dark resistance of the photocells) were fitted to published measurements of an original: resistance over
time at ten settings of the intensity and 4 Hz, smallest and largest resistance. At the highest intensity the curve is met within about 10 to 20 %, the maxima at the other
settings within 5 % (at the lowest ones 25 %).

What comes out of it without having been put in: with SPEED at the right end the photocells no longer get dark, and the effect gets flatter, as it is known from the originals.

Sources: C. Darabundit, R. Wedelich, P. Bischoff, "Digital grey box model of the Uni-Vibe effects pedal", DAFx 2019
([PDF](https://ccrma.stanford.edu/~champ/files/DAFx2019_paper_31.pdf)); circuit: [Aion FX, "Straylight"](https://aionfx.com/app/files/docs/straylight_documentation.pdf).

## Where the knobs go further than the original

| Knob | The original ends at |
|---|---|
| Screamer LEVEL | 6.3 |
| Breaker VOLUME | 7.1 |
| Golden Blend OUTPUT | 7.8 |
| Round Fuzz VOLUME | 4.4 |
| Bucket Echo TIME | 300 ms; up to 600 ms, as with a second chip |

The other knobs cover the way of the original.
