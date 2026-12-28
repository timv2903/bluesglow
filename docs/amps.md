# The amps

| Model | Character | Tips |
|--------|-----------|-------|
| **Blackface '65** | Glassy highs, scooped mids, lots of headroom, spring reverb and tremolo | Volume 3–5 clean, 6–8 edge of breakup, crunch at 10. With the screamer in front: Texas blues |
| **Tweed '57** | More mids, rougher; the controls interact. Reacts strongly to your touch, from clean to raw | Volume 7–8.5 for Chicago blues crunch, 5–6 or the guitar volume back for clean |
| **Gold ODS** | A very clean, round clean channel up to gain 5, from there on the overdrive channel: soft, creamy, much sustain, "talking" mids | Gain 4–5 = golden clean, 6–7 = crunch, 8–10 = lead with delay and reverb. With a pedal in front gain 6.5 is enough. If the noise of guitar and interface disturbs at high gain, set the **noise gate** to about −65 dB |
| **Brit '62** | Early British amp: tone stack with strong mids, a rougher, "woody" crunch that opens up and sings at full gain | Clean up to 6.5, crunch from 8. Volume 8.5–10 with the screamer in front = British blues rock, middle up for leads |
| **Texas '64** | The Blackface with twice the power and a single 15-inch speaker: round and bell-like, deep lows, and it growls instead of fizzing | In front of the cabinet *1x15 Open Back*. Volume 2–3 clean, breaks up above 3, dirty from 4.5 or 5.5 on. The louder, the less BASS. With the screamer in front: the big Texas lead |
| **Stack '70** | The British 100 W head of the hard rock years: tight, loud, open, with a crunch that hits you in the chest | In front of the cabinet *4x12 Closed*. VOLUME I is the bright channel, VOLUME II the full one ([both at once](#stack-70-two-channels-at-once)). 3–5 for chords that ring, 6–7.5 for leads. No pedal needed |
| **Steel '79** | Big, clean and full: lots of headroom, round bass, soft compression instead of early distortion. The filter switches take it from dark to glassy | Gain 3–5 clean, starts to break up from 6. Set **HIGH FILTER** first, then the tone stack. Takes pedals very well |
| **Carbon '06** | A modern boutique amp for clean: smooth instead of glassy, full low mids, touch without harshness, a deep spring reverb | With single coils clean up to gain 5–6, humbuckers start to break up from 4. MASTER 7–10, it has headroom to spare. **DEEP** on for thin guitars, **MID** for leads. Loves an overdrive pedal in front |

All eight amps get louder the further gain is turned up, like the real ones. A safety limiter prevents overs at the output; at high
gain simply turn **OUTPUT** down a little.

## How the knobs turn

From 13.0 on every pot opens as the one of the original does. An *audio* pot does very little up to about 1.5, then opens slowly up to the middle and fast behind it. A *linear* one opens evenly. This is how far they are open with the
knob in the middle:

| At 5 | Volume | Treble | Middle | Bass | |
|---|---|---|---|---|---|
| Blackface '65, Texas '64 | 30 % | 30 % | (addition) | 10 % | Factory lists: 1M 30A, 250K 30A, 250K 10A. The volume of the Texas agrees with [a real one](real-devices.md#texas-64) |
| Tweed '57, Brit '62 | 10 % | 50 % | 50 % | 10 % | Factory drawings: treble and middle linear, the others audio |
| Gold ODS | 10 % | 50 % | 10 % | 10 % | Drawing of number 124 |
| Stack '70 | 10 % | 30 % | 50 % | 30 % | As [measured on a real one](real-devices.md#stack-70) |
| Steel '79 | 10 % | 10 % | 50 % | 10 % | The tone stack of these amps: 250K audio, 100K linear, 250K audio |
| Carbon '06 | 10 % | 25 % | 50 % | 10 % | Only the treble pot is known, the others are those of the *Steel* |

- **MIDDLE of Blackface and Texas** is an addition: these amps have a fixed resistor of 6.8 kΩ in its place, and that is 5. 10 is what the usual modification with a larger pot gives
- **REVERB** lies behind the springs and is a linear pot, as in the original: 2 to 3 is plenty
- **SPEED and INTENSITY** follow the drawing of the Blackface, whose pots turn backwards: 3 to 11 per second, most of it in the upper half; below 1 it goes on down to 1.5, slower than the original can
- **MASTER** of Gold, Steel and Carbon is an audio pot. The other originals have none; there 10 is the amp as it was built, 5 takes 3 dB away in front of the power amp and 2 takes 10

The tapers are those of the CTS series 450G, with the bends of a printed track instead of a smooth curve ([data sheet](https://hamtv.com/pdffiles/CTSpotSeries-450G.pdf)). Sources of the values:
[parts list of a Deluxe Reverb reissue](https://schematicheaven.net/fenderamps/65_deluxe_reverb_manual.pdf), and the drawings named in [Bluesglow against the originals](audit-originals.md#sources). A real pot differs from its data sheet by up to 20 %.

## Inside the Amp

**INSIDE THE AMP** at the bottom of the page **AMP** opens a view of the running amp with all of its parts, from the input to the loudspeaker, and what the simulation calculates at this moment: voltages, currents, power, and where the sound
is distorted ([how to use it](manual.md#inside-the-amp)).

[![Inside the Amp](window-inside.jpg)](window-inside.jpg)

The values are read off the circuit that makes the sound, not calculated for the picture. Reading them does not change a single sample.

## Signal path

```
Guitar ─► Input ─► (Tuner) ─► Noise Gate ─► Guitar & Cable ─► Transpose ─► Blues Wah ─► Studio Comp
        ─► [Pure Boost ─► Round Fuzz ─► Octave Fuzz ─► Green Screamer ─► Velvet Breaker ─► Golden Blend
            ─► Liquid Vibe ─► Bucket Echo
            ─► V1A ─► tone stack ─► gain/bright ─► V1B ─► (overdrive stages)]
        ─► Noise Gate (2nd stage) ─► spring reverb + tremolo
        ─► [V4B ─► master ─► phase inverter ─► power amp + sag] ─► presence ─► output transformer
        ─► cabinet + mics or your own IR (stereo room) ─► EQ ─► Doubler ─► Delay ─► Studio Reverb ─► Output
           [ … ] = 4× oversampled, 8× with quality HIGH, 2× with ECO (zero-latency elliptic IIR filters)
```

The pedals, from *Blues Wah* to *Bucket Echo*, can stand [in any order](manual.md#the-order-of-the-pedals); this is the usual one. *London Treble* and *Radio Boost* wait on the [shelf](manual.md#the-shelf) and usually come first. Wah and compressor run at the normal rate as long as they come first, and in the oversampled part behind other pedals.

With **Dual Amp**, two complete amps (preamp, spring reverb, tremolo, power amp, power supply) run in parallel after the pedals;
they are then distributed to left and right by blend and spread, each side through its own cabinet.

All twelve pedals are circuits as well: [Pedals](pedals.md).

## The circuits

Preamp, phase inverter, power amp, presence/negative feedback, output transformer and speaker load are one connected circuit, fed by
a simulated power supply (rectifier and filter chain, with separate nodes for power amp, screens, phase inverter and preamp). It is
solved with the nodal DK method and Newton iteration; the tubes are fitted to the complete curves of the data sheets, the stages checked against ngspice, and the output transformer has
hysteresis ([Tubes and output transformer](tubes.md)).

| Model | Preamp | Power amp |
|---|---|---|
| Blackface '65 | American input stage, tone stack behind the first stage, reverb mixer and driver stage | 2× 6V6, fixed bias, GZ34 |
| Tweed '57 | Cathode follower in front of the tone stack | 2× 5881 (6L6), fixed bias, GZ34, choke |
| Gold ODS | Tone stack behind the first stage, second stage with local feedback, two overdrive stages with Level between and Ratio behind them | 4× 6L6, fixed bias, silicon rectifier |
| Brit '62 | Cathode follower in front of the tone stack | 2× KT66, GZ34 |
| Texas '64 | As Blackface '65 | 2× 6L6, fixed bias, GZ34, more feedback |
| Stack '70 | Two channels, each with a triode, a coupling capacitor and a volume pot of its own, mixed in front of the second stage; cathode follower in front of the tone stack | 4× EL34, fixed bias, silicon rectifier, choke |
| Steel '79 | Filter switches behind the second stage, third stage with cathode follower | 4× 6L6, fixed bias, silicon rectifier, cathode followers in front of the power tubes |
| Carbon '06 | Tone stack behind the first stage, second stage with local feedback, a stage that mixes in the reverb, treble cut (Contour) at the phase inverter | 4× 6L6, fixed bias, silicon rectifier |

## The loudspeaker

With **SPEAKER DRIVE** at 0 the speaker is a linear load: resistance, inductance and the resonance of the cone. Turned up, three things
follow from the movement of the cone, as part of the same circuit:

| | |
|---|---|
| **Travel** | The magnetic field gets weaker away from the rest position, the suspension stiffer. This gives overtones on low notes and a limit of a few millimetres |
| **Heat** | The resistance of the voice coil rises with its temperature (0.39 % per degree), so the speaker takes less power |
| **Reaction** | The voltage which the moving coil generates changes accordingly, and the power amp has to work against it |

The microphones pick up the resulting movement. How the cone, the cabinet and the microphone colour it is calculated separately and does not
depend on the level: [Loudspeakers and microphones](speaker.md).

The load follows the impedance curves the manufacturers publish, and the travel is fitted to the measurements of a 12" guitar speaker in D. T. Yeh, B. Bank and
M. Karjalainen, *Nonlinear Modeling of a Guitar Amplifier Loudspeaker* (DAFx 2008) at four frequencies ([both in numbers](audit-originals.md#what-90-does)).

The travel of the closed 4x12 is that of a [measured speaker](speaker.md#the-closed-4x12) of its family.

**Assumed:** how far the other speakers travel (estimated from there and from data sheets), the heating (typical
thermal resistances) and one speaker standing for all speakers of a cabinet. The break-up of the cone at high frequencies is part of
[speaker.md](speaker.md); that it also depends a little on the level in reality is not simulated.

## The originals

| Model | Built after | What the original does not have |
|---|---|---|
| Blackface '65 | Factory drawing of the Fender Deluxe Reverb (AB763), vibrato channel | MIDDLE (its fixed resistor is 5), MASTER, PRESENCE (0 is closest) |
| Tweed '57 | Factory drawing of the Fender Bassman (5F6-A) | MASTER, spring reverb, tremolo |
| Gold ODS | Schematic, drawn from the amp, of the Dumble Overdrive Special number 124 | Spring reverb, tremolo. One knob GAIN takes the place of Volume, Level and Ratio |
| Brit '62 | Factory drawing of the Marshall JTM45, compared with four amps from 1964 to 1966 | MASTER, spring reverb, tremolo |
| Texas '64 | Factory drawing of the Fender Vibroverb (AB763), vibrato channel | MIDDLE (its fixed resistor is 5), MASTER, PRESENCE (0 is closest) |
| Stack '70 | Factory drawing of the Marshall Super Lead 100 W (1959), July 1970 | MASTER, spring reverb, tremolo, a switch for BRIGHT |

- **GAIN** is [the pot of the original](#how-the-knobs-turn). In the Gold ODS it is the volume of the clean channel up to 5, and from there on the drive of the overdrive channel
- **MASTER** at 10 is the amp as it was built. 5 takes 3 dB away in front of the power amp, 2 takes 10 (Gold ODS: a logarithmic master pot, as in the original)
- Every value of the first four, the voltages and what had to be chosen is in [Bluesglow against the originals](audit-originals.md). The other two are below

## Texas '64: what is documented, what is assumed?

| | |
|---|---|
| **Documented** | All parts of preamp, phase inverter, feedback and power supply, and the voltages (drawing AB763). One 15-inch speaker, a JBL D130F or a Jensen C15N |
| **Voltages** | Power tubes 460 V, phase inverter 445 V, preamp 407 V, grids of the power tubes −50 V. The drawing says 460, 450, 410 and −55 V |
| **Power** | About 45 W where it begins to distort, up to 58 W fully driven (original: rated at 40 W) |
| **Assumed** | The idle current (38 mA per tube, usual for this circuit), data of the output transformer (4 kΩ, the usual load for two 6L6) |

Compared with [captures of a real one](real-devices.md#texas-64): the frequency response is within 0.3 dB (rms), and **VOLUME** opens like the pot of the real amp, so it breaks up at the same number.

It hums a little more than the other amps, at 100 Hz and 80 to 90 dB below full scale without a guitar. That is part of the drawing: its power supply filters the voltage of the preamp less than that of the Blackface '65.

## Stack '70: what is documented, what is assumed?

| | |
|---|---|
| **Documented** | All parts of preamp, phase inverter, feedback and power supply (drawing of July 1970): bright channel with 2.7 kΩ / 0.68 µF and a small coupling capacitor, normal channel with 820 Ω / 250 µF, 47 kΩ of feedback from the 8 Ω tap |
| **Voltages** | None in the drawing. The model settles at 469 V for the power tubes, 325 V for the phase inverter and 280 V for the preamp, which is usual for this amp |
| **Power** | About 90 W at 3 % distortion, 117 W at 12 %, 135 to 145 W fully driven (original: rated at 100 W) |
| **Assumed** | The idle current (36 mA per tube), data of the output transformer (1.7 kΩ), how the pots open (fitted to [captures of a real one](real-devices.md#stack-70)) |

### Stack '70: two channels at once

The original has two channels with two inputs each. A short cable from one channel to the other makes both play at once, and that is how most players use this amp. Bluesglow has this cable built in:

- **VOLUME I** is the bright channel. Its small capacitors let the lows through only in part: it cuts and stays tight
- **VOLUME II** is the normal channel with the full lows and fewer highs. It fills up what the first one leaves out. At 0 you hear the bright channel alone
- **BRIGHT** switches the capacitor of 5000 pF at VOLUME I on. In the drawing it is always there; many amps have had it taken out, because it gets shrill at low volumes. The fully turned up volume does not know it

For the sound of the famous riffs turn neither of them up far: VOLUME I at 3 to 5, VOLUME II a little lower. What is loud there is the power amp, not the distortion of the preamp.

## Steel '79: what is documented, what is assumed?

This amp is modelled on descriptions of the Dumble Steel String Singer #002. There is no official schematic. The model rests on what
people who drew, measured and rebuilt such amps have published (forum *The Amp Garage*).

| | |
|---|---|
| **Documented** | Order of the stages, feedback around V1, plate resistors, volume pot, most filter values, phase inverter, cathode followers with a negative supply in front of the power tubes, 4× 6L6 at 30–35 mA each |
| **Voltages** | The model settles at 441 V for the power amp (original 440 V) and 198 V at the first plate (original 198 V). The grids of the power tubes sit at −48 V (original −40 V), so that the idle current is right with our 6L6. Fully driven the power amp delivers about 83 W in the model (original: rated at 100 W) |
| **Assumed** | Bass and middle capacitors, the exact wiring of the filters (built so that they act as described), mixing level before the power amp, data of the output transformer, presence, the middle positions of the filter switches. Spring reverb and tremolo are the ones all amps of Bluesglow share |

- **HIGH FILTER**: 1 = very dark, 4 = neutral, 6 = very bright (about 19 dB of difference at 4 kHz).
- **LOW FILTER**: works more subtly, 1 = lean, 6 = full (about 5 dB at 80 Hz).

## Carbon '06: what is documented, what is assumed?

This amp is modelled on descriptions of a signature amp that Two-Rock built in 2006. There is no official schematic. The model rests on the
owner's manual, on photos and layouts drawn from them, and on what people who measured and rebuilt the amp have published (forum *The Amp
Garage*, *The Tone Geek*).

| | |
|---|---|
| **Documented** | 100 W with 4× 6L6 in a single channel, the tubes and what each does, the controls and what they are meant to do, order of the stages, plate resistors and cathode parts, tone stack, volume pot, mixing resistors, feedback around the mixer stage, contour circuit, feedback from the speaker, filter chain, idle current of 29 mA per tube |
| **Voltages** | The model settles at 440 V for the power amp (original 440 V) and 283 V for the preamp (original about 285 V). It delivers about 60 W before it breaks up and 66 W fully driven (original: rated at 100 W) |
| **Assumed** | What exactly **MID** and **DEEP** switch (built so that they act as the manual describes), the capacitor of **BRIGHT**, the local feedback of the second stage, the tail of the phase inverter, data of the output transformer. [Spring tank](#the-spring-tank-what-is-calculated-what-is-assumed) and tremolo are the ones all amps of Bluesglow share; the original has no tremolo |
| **Cabinet** | *2x12 Oval Back*: an estimate of an open cabinet with an oval opening and two robust speakers, not a measurement |

- **MID**: about +3 dB from 500 to 1200 Hz. **DEEP**: about +2 dB from 200 to 500 Hz, +1 dB at 100 Hz.
- **BRIGHT**: +5 dB at 3 kHz with GAIN in the middle, nothing with GAIN fully up, as in the original.
- **CONTOUR** (the *Presence* knob): −8 dB at 3 kHz fully left, neutral in the middle.

## The spring tank: what is calculated, what is assumed?

All amps share the same spring reverb: a simulated 12AT7 with its transformer drives the tank, whose sound is mixed in before the power amp.

A helical spring slows a wave down the more, the higher it is, up to a frequency above which nothing gets through. So every echo
is a chirp from low to high, the *drip*, and it stretches with every passage. This follows from the law for bending waves on curved beams. No spring is perfect, though: small
irregularities of the winding, and the joint in the middle where its two halves hang in each other, reflect a part of every wave. They turn the echoes into a dense wash, the highs first. From
both the response of each tank is calculated. No recording of a tank is used.

What makes a spring move is the current in the coil of the tank, and this coil is an inductance: from about 900 Hz on the current falls. That is why a spring reverb in an amp sounds dark, although the springs
themselves let everything up to 3 or 5 kHz through.

| | |
|---|---|
| **From measurements** | **2 LONG**: delays (29.9 and 37.2 ms for low notes), end of the spectrum (6.3 and 6.5 kHz), decay (2.3 s, 1.8 s at 3 kHz), strength of the wash and tone, all from recordings of a 4AB3C1B, the tank of the classic combos. **3 SHORT**: delays (23.0, 26.3 and 28.2 ms), end of the spectrum (4.25 kHz) and losses from published diagrams of a tank of type 8. **3 LONG**: the first spring (25.2 ms, 4.3 kHz, 2.3 to 2.5 s) from published diagrams of a type 9 |
| **From data sheets** | 3 LONG: the ratio of its three delays. Coil of the tank (8 Ω at 1 kHz, almost only inductance), resistances and ratio of the transformer. The coupling capacitor behind the tank of the Blackface (3 nF) |
| **Calculated** | The chirps: with 2 LONG 3 kHz arrive 4 ms after 600 Hz in the first echo, 12 ms in the second one. The wash: 16 random irregularities and the joint in each spring, which only reflect and lose nothing |
| **Assumed** | Where the irregularities sit (every tank is different here), the inductance of the transformer (20 H; it hardly matters) |
| **Left out** | The faint second kind of wave above 5 kHz, the magnetic saturation of the coil when the tank is driven hard (no measurement found), and the crash when an amp is kicked |

Two real tanks of the same kind beside Bluesglow, between 300 Hz and 5 kHz:

| | 4AB3C1B | 4EB2C1B | 2 LONG | up to 9.1 |
|---|---|---|---|---|
| Low notes arrive after (ms) | 29.9 / 37.2 | 28.7 / 35.9 | 29.9 / 37.2 | 33.2 / 41.0 |
| The spectrum ends at (kHz) | 6.3 / 6.5 | 6.5 / 6.7 | 6.3 / 6.5 | 4.3 / 4.05 |
| 3 kHz arrive after 600 Hz, first echo (ms) | 4 | 4 | 4 | 13 |
| Decay at 300 to 1000 Hz (s) | 2.3 | 2.6 | 2.3 | 2.8 |
| Decay at 2.2 to 3.4 kHz (s) | 1.8 | 2.3 | 1.8 | 2.25 |
| An echo loses per round trip, 300 to 1000 Hz (dB) | 3 | 3 | 2 | |
| An echo loses per round trip, 2.2 to 3.4 kHz (dB) | 6 | 4 | 5 | |
| 3 / 4 / 5 kHz against 1 kHz (dB) | −1.4 / −4.6 / −12 | | −2 / −4 / −11 | −2.6 / −7.8 / −36 |

The recordings only served as a measure, nothing of them is in Bluesglow: 4AB3C1B from [Freesound](https://freesound.org/people/komputerbrown/packs/1918/) (komputerbrown, CC BY-NC 4.0), 4EB2C1B from the
dataset [SpringSet](https://zenodo.org/records/3746119) (CC BY 4.0). Type 8: [US patent 8,391,504](https://patents.google.com/patent/US8391504B1/en). Type 9:
[van Walstijn, DAFx 2020](https://dafx2020.mdw.ac.at/proceedings/papers/DAFx2020_paper_18.pdf). Driver stage and coil:
[ampbooks.com](https://www.ampbooks.com/mobile/classic-circuits/reverb/), [sound-au.com](https://sound-au.com/articles/reverb.htm). Resistances of the transformer:
[measured on an original](https://music-electronics-forum.com/forum/amplification/guitar-amps/maintenance-troubleshooting-repair/45183-reverb-transformer-impedance-measuring).
