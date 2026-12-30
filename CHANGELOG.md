# Changelog

Parameter IDs never change, so projects and your own presets of all versions can be opened. Where they sound different, it says so
below. 13.1.0 is the first version that was published.

## 13.2.0 (in progress)

- **Three cabinets after real speakers**: *1x12 Closed Back*, *2x12 Oval Back* and *2x12 Open Back* had only been fitted to data sheets. Compared with impulse responses of the same speakers close up, they had 3 to 6 dB too much
  around 2.5 to 3 kHz, and the first two about 3 dB too little at 5 kHz. Now they are 1.1 to 1.8 dB away instead of 1.6 to 2.7 dB ([comparison](docs/speaker.md#the-same-speakers-in-other-cabinets)).
  Projects and presets with these cabinets sound fuller and less nasal, and as loud as before
- **DISTANCE** close to its end (microphones 40 to 60 cm away) is more exact at 3 to 5 kHz, with all cabinets
- Only in the test build: the switch *CABINET 13.1 / NEW* on the page **CABINET** to compare them

## 13.1.0

**The first public release.** The sound is the same as in 13.0.0, and so are all parameters.

- **New lettering** in the window and on the amps
- **New names** for a pedal, the [*Golden Blend*](docs/pedals.md#golden-blend), and for five presets. Projects and favourites find them under their old names, too
- The licence list of the packages is complete, the notices of three authors were missing before

## 13.0.0

The knobs turn as those of the originals, all pedals are circuits, and one can look inside the running amp. **Projects and presets of older versions are converted when they are opened** and sound very close to before, not exactly the same
([what to know](docs/manual.md#projects-from-12x-and-older)).

**New**

- **[Inside the Amp](docs/manual.md#inside-the-amp)**: the button at the bottom of the page **AMP** opens the running amp with all of its tubes, its transformer, the loudspeaker and the power supply, and the voltages, currents and powers that the simulation calculates at this
  moment. Red is where it overdrives. A click on a part shows its wave, its limits, what acts on it and what it acts on, and the knobs can be turned where they sit in the circuit.
  How often the numbers change can be chosen
- **[Velvet Breaker](docs/pedals.md#velvet-breaker)**: the BB voice of the Green Screamer as a pedal of its own, so that both can be on at the same time
- **[Octave Fuzz](docs/pedals.md#octave-fuzz)**: the fuzz of the late sixties with the octave above, with three transistors, a transformer and two germanium diodes. The octave can be switched off
- **[The shelf](docs/manual.md#the-shelf) is sorted by type** and has room for more pedals later. One click puts a pedal at its usual place on the board and switches it on, the **×** puts it away
- **Presets bring only the pedals they use.** A **pin** keeps a pedal on the board with every preset
- **Three presets**: *Psychedelic - Octave Lead*, *Psychedelic - Octave & Vibe*, *Two Drives Lead*

**Changed**

- **[The knobs of all amps](docs/amps.md#how-the-knobs-turn)** open as the pots of the originals do, after their drawings and parts lists: GAIN, TREBLE, MIDDLE, BASS and the MASTER of the amps that have one. TREBLE and MIDDLE of *Tweed* and *Brit* are linear, VOLUME of the *Blackface*
  opens earlier, all audio pots do little up to 1.5
- **MIDDLE of the Blackface**: 5 is the original, as with the *Texas*, and 10 goes as far as the usual modification
- **REVERB** is a linear pot: it comes in earlier and evenly. **SPEED** and **INTENSITY** of the tremolo follow the drawing, up to 11 per second
- **PRESENCE** of the *Gold ODS* has the pot of the original (2 kΩ)
- **[Pure Boost](docs/pedals.md#pure-boost)** is a circuit with two transistor stages. BOOST is a volume pot, as on the original: fully down is silence, 0.6 as loud as the guitar, 10 gives 24 dB. FAT gives 7 dB more below the highs
- **[Bucket Echo](docs/pedals.md#bucket-echo)** is a circuit: filters, compressor and expander, chip. Rounder echoes with more mids, and from 4.5 to 5 on REPEATS feeds itself, as in the original. MIX is the pot of the original
- New parameters: those of the two pedals, and *Pedal Order Velvet Breaker* / *Octave Fuzz*. The switch of the two voices of the Green Screamer is gone
- LV2: plugin and window are one file now
- **Lead presets that whistled**: 17 presets, most of them with the *Gold ODS* or the *Blackface* and a drive pedal, had so much gain that [open strings began to howl](docs/manual.md#when-open-strings-begin-to-whistle) in front of the loudspeakers. They have 1 to 18 dB less for soft signals
  now and sound nearly the same when played
- **AUTO** for INPUT is exact also when the window is slow, for example in a large project: the meters hold a peak for a moment before they fall. INPUT could come out 1 to 2 dB too high there
- GAIN moves in smaller steps when it is turned or automated quickly: less buzz while it moves

## 12.0.0

Two new amps and two new pedals. **Projects and presets of all older versions sound exactly as before**, and all parameters stay where they are in the DAW.

**New**

- **[Texas '64](docs/amps.md#texas-64-what-is-documented-what-is-assumed)**: the American combo with 40 watts and one 15-inch speaker, with spring reverb and tremolo. Built after the factory drawing, and its frequency response is within 0.3 dB (rms) of a real one
  ([comparison](docs/real-devices.md#texas-64)). Round and bell-like when clean, and it growls when turned up:
  **VOLUME** follows the pot of the real amp and breaks up at the same number
- **[Stack '70](docs/amps.md#stack-70-what-is-documented-what-is-assumed)**: the British 100-watt head of the hard rock years, after the factory drawing of July 1970, with four EL34 and a silicon rectifier. Both channels play at once, as with the
  short cable most players use: **VOLUME I** is the bright one, **VOLUME II** the full one
- **EL34 power tubes**, fitted to [published curves](docs/tubes.md)
- **Cabinet [1x15 Open Back](docs/speaker.md#the-15-inch-speaker)**: one big speaker with an aluminium dome, calculated like the others and compared with a real one. The *4x12 Closed* fits the Stack '70
- **WITH ITS CABINET** in **ALL AMPS**: on request, an amp brings the cabinet of its original. One step for undo, and Bluesglow remembers the switch
- **[London Treble](docs/pedals.md#london-treble)**: the treble booster of the middle sixties, one germanium transistor and nine parts as a circuit. It lifts the highs by up to 33 dB and the lows much less, and cleans up with the volume of the guitar. **RANGE** lets more
  of the lows through
- **[Radio Boost](docs/pedals.md#radio-boost)**: the audio part of an early wireless system, which a well-known lead guitarist also used in the studio. An op-amp with an optical limiter and a small power amplifier chip: louder, denser, more direct
- **[A shelf for the pedals](docs/manual.md#the-shelf)**: ten pedals, and the board holds eight. Drag them from the shelf to the board and back, onto another pedal to swap them, or click a pedal on the shelf. What is not on the board is not in the way of the signal
- **23 presets**: eight for each new amp, among them a new style *Hard Rock*, and seven with the new pedals

**Changed**

- New parameters: *Gain Normal Channel* (VOLUME II of the Stack '70), those of the two pedals, and *Pedal Order London Treble* / *Radio Boost*
- The last place of a *Pedal Order …*, 16, now means the shelf ([only for automation written by hand](docs/manual.md#projects-from-110-and-older))
- **VST3 only:** if you have automated one of the lists *Amp Model*, *Amp B Model* or *Cabinet*, [set the automation again](docs/manual.md#projects-from-110-and-older)

**Fixed**

- **Double-click while the window is busy**: what counts is now how fast you clicked, not when the window got round to it. Before, a double-click could be lost, and two slow clicks could set a knob back to its default
- **Undo right after the first turn of the mouse wheel**: the button took 0.6 s to work

## 11.0.0

A free pedalboard. **Projects and presets of all older versions sound exactly as before**, and all parameters stay where they are in the DAW.

**New**

- **[The pedals in any order](docs/manual.md#the-order-of-the-pedals)**: drag a pedal to another place, on the page **PEDALS** or in the way of the signal at the top. The others make room, the cables follow, and the sound changes
  without a click when you let go. Projects and your own presets keep the order, and it can be undone like everything else. **USUAL ORDER** brings back the one from before
- What the order does is calculated, not only shown: the fuzz and the wah hang on the pickup of the guitar when they come first, and get along with a strong signal from a pedal when they do not. The repeats of
  the echo go on when the noise gate closes, wherever the echo stands
- **The way of the signal at the top is larger** and shows the pedals themselves, with their knobs as they are set. A click on one switches it on or off, dragging moves it, on every page
- **The mouse wheel over the amp or the cabinet** in the way of the signal goes through the amps and cabinets, on every page
- **[AUTO](docs/manual.md#auto-let-the-plugin-set-input)** next to INPUT: click it and play as hard as you ever do for five seconds. INPUT is then set so that your hardest strokes lie in the zone **GOOD**, and stays there. AUTO also says when
  the interface itself clips, or when the signal is too weak
- **A short guide next to INTERFACE** says which value it needs and where to find it
- **Windows: the installer asks for the folders** of the CLAP and the VST3 plugin and suggests the standard ones, or those of the last time. A plugin that goes to a new folder is removed from the old one, so your DAW does not find two

**Changed**

- Pure Boost no longer has a switch **PRE / POST**: move the pedal instead. In older projects and presets it stands where the switch had it
- In new projects Pure Boost stands in front of the drive pedals and pushes them, as is usual on a pedalboard. Before it was behind them (POST). The two presets that need it there, *Boosted Lead* and *Carbon Singing Lead*, keep it there
- Eight new parameters, *Pedal Order …*: the place of each pedal, for the automation of the DAW

## 10.0.0

A new window. **The sound is the one of 9.2**: old projects and presets sound exactly as before, and all parameters stay where they are in the DAW.

**New**

- **Five pages** instead of one full one: guitar, pedals, amp, cabinet and microphones, studio. The [way of the signal](docs/manual.md#the-window) is at the top of all of them: a click on a part opens its page, a click on a lamp switches
  a device on or off. The cabinet always says whether its back is open or closed
- **Each amp has a front of its own**, and so have all pedals, cabinets and studio devices. What the original does not have is written in blue letters. Pictures of all amps and all cabinets open with **ALL AMPS** and **ALL CABINETS**
- The knobs really turn: light and shadow stay where they are, only the knob moves. Pedals are connected with cables, **SPRINGS** shows the three tanks, and the speakers can be seen behind the cloth with **GRILLE**
- **The tubes glow** with the current that the simulation calculates, behind the cloth of the amp and in the drawer **POWER & TUBES**: off, subtle or strong
- **[Undo and redo](docs/manual.md#undo-and-redo)**, 200 steps, also for presets and impulse responses
- **[Browser for presets](docs/manual.md#presets)** with search and a filter by amp and style. The arrows next to the name step through what it shows
- **The first start** points at INTERFACE: with the input level of your audio interface, the amps get the [real voltage of your guitar](docs/manual.md#set-the-input-level-first). The card goes when the value is set, or for good with **NO, THANKS**. Projects you already have do not show it
- **Settings** in one place: glow, quality, size of the window (kept for all projects), INTERFACE
- The name and value of a control appear next to the mouse, and the microphones can be moved with the mouse as before
- A new logo

**Changed**

- The window has another shape: 1200 x 792 instead of 1200 x 908 points. It can be scaled from half to more than double its size
- The first knob is called VOLUME where the original calls it that, and GAIN otherwise. SEND and REVERB are SEND and RETURN on *Steel '79* and *Carbon '06*
- **COPY** replaces "A > B": it copies the sound you hear into the other slot
- Building the plugin embeds the pictures and the font: the files are about 9 MB larger

**Fixed**

- Clicking twice into the field for the name of a preset kept the keyboard from the DAW until the window was closed
- A knob that was pressed again right after it had been turned jumped to its default
- **Windows:** on a screen with another scale than 100 % (125 % or 150 % on many laptops) the mouse did not hit what one saw, until the size of the window was changed. 9.2 and older versions have this fault

## 9.2.0

Spring reverb and cabinets after measurements of real ones. The sound of most presets changes a little; with recordings of a guitar none of them is
more than 0.7 dB louder or quieter than in 9.1.
[What to look at in projects from 9.1.0 and older](docs/manual.md#projects-from-91-and-older).

**Cabinets** ([what was measured](docs/speaker.md#against-real-cabinets))

- **1x12 Open Back** and **4x10 Tweed** have American speakers now, as the combos they stand for: a 12" and a 10" type of Jensen instead of British ones. At the same loudness the *1x12* has 2 to 3 dB more mids
  between 400 Hz and 1.6 kHz, 5 dB less at 2.5 to 3 kHz, open highs from 6 kHz on and 1 dB less bass; the *4x10* has 1 to 3 dB more mids and much more bite from 4 kHz on, with nearly the same bass
- **4x12 Closed** has 2 to 3 dB less between 2 and 3 kHz, where it was hard, and 1 to 2 dB more at 500 Hz and at 5 kHz
- With every microphone they are now 1.2 to 1.6 dB away from three real cabinets, before 2.3 to 3.3 dB. The speakers of *2x12 Open Back*, *1x12 Closed Back* and *2x12 Oval Back* and all microphones are unchanged
- **POSITION** and **DISTANCE** follow the calculation more closely in all cabinets, also in the three unchanged ones: 17 positions and 9 distances instead of 9 and 5, and a finer way to blend between them.
  Halfway between two of them, up to 4 dB of the treble from 6 kHz on were missing, further away from the speaker also below that

**Spring reverb** ([what was measured](docs/amps.md#the-spring-tank-what-is-calculated-what-is-assumed))

- **The drip is about a third as long**: the chirp of each echo now takes as long as in two real tanks of the classic combos. The "water drops" with muted strings get shorter
- **A dense wash behind the echoes** instead of clear single ones that go on for half a second: small irregularities and the joint in the middle of each spring scatter the wave, as in the real ones
- **The coil of the tank** is part of the driver stage: the reverb gets warmer above 1 kHz, as in the amp
- It rings a little shorter (2.3 instead of 2.8 s), the first echo of **2 LONG** comes 3 ms earlier. **SHORT** and **3 LONG** end at 4.3 kHz and are clearly darker than **2 LONG**, which lets more through than before (up to 6.4 kHz)
- As loud as in 9.1

**Changed**

- The output of 15 of the 109 factory presets is matched again, most of all *Wah Blues* (1.8 dB down) and *Tremolo Ballad* (1 dB up)
- A control that is thrown from one end to the other starts more softly: GAIN from 10 to 0 while a note sounds makes less of a click in all amps
- Opening the plugin takes 0.2 s longer and 17 MB more memory, once for all instances. Computing time about as before (up to 4 % more)

**Fixed**

- **Pure Boost**: changing between PRE and POST while playing was too loud for a few milliseconds, because both places were half on at the same time. The more boost, the louder: a small knock

## 9.1.0

Pedals and amps compared with recordings of real devices ([all results](docs/real-devices.md)), a closed 4x12, and the feedback of all six power amps without delay.
[What to look at in projects from 9.0.0 and older](docs/manual.md#projects-from-90-and-older).

**New**

- **4x12 Closed**, a cabinet with four 25 W speakers, for the *Brit '62* above all. Cone, load and travel of its speakers follow published measurements
  ([in numbers](docs/speaker.md#the-closed-4x12)). Three new presets use it: *Brit Half Stack*, *Half Stack Lead* and *Warm Half Stack*, and *Brit BB Stack* got it instead of the 1x12
- **Feedback without delay in all six amps**: *Blackface*, *Steel* and *Carbon* now solve the loop from the loudspeaker back to the phase inverter as an equation, as the other three have done
  since 9.0. Above 5 kHz the feedback in these amps did not follow the real circuit (at 8 kHz up to 3 dB off in the Steel); now it does up to 12 kHz ([in numbers](docs/audit-originals.md#what-90-does)).
  Single bands of their treble change by up to 2 dB, the loudness stays the same

**Changed**

- Less aliasing with overdriven high notes: below 20 kHz 3 dB less on average than in 9.0
- Computing time: about a tenth less with *Tweed*, *Gold ODS* and *Brit*, also at hard attacks, where it matters most; *Blackface*, *Steel* and *Carbon* about as before (up to 5 % more), with their
  feedback solved now
- Checked against real devices and left as they are: Green Screamer (TS), Golden Blend, Round Fuzz, Blackface '65 and the rest of the Brit '62
- VST3 only: hosts store automation of a list as a fraction of its length, and the list of cabinets has one more entry now. If you automate *Cabinet* in a VST3 project, set it again

**Fixed**

- **Green Screamer, BB voice**: its circuit is now that of the original, and two real pedals differ from it by 0.1 and 0.2 % (before: 2.3 and 2.8 %). It is warmer: at the same TONE there
  is 4 to 7 dB less above 1.5 kHz. TONE at 10 is about what 5 was, so turn it up in your own presets with this voice. DRIVE stays about the same. The six factory presets with this voice are matched
- **Brit '62**: BRIGHT works with 100 pF instead of 500 pF, as measured at a real amp. With BRIGHT on and GAIN below 10 it is warmer, otherwise nothing changes

## 9.0.0

The amps after the schematics of the originals. *Blackface*, *Tweed*, *Gold ODS* and *Brit* are built again, value by value, and all six amps drive a loudspeaker that behaves like a measured one.
All amps sound a little different, also in projects from 8.1.0 and older ([what to look at](docs/manual.md#projects-from-81-and-older), [every value](docs/audit-originals.md#what-90-does)).

**New**

- **Blackface '65** after the drawing of the AB763, **Brit '62** after that of the JTM45, **Tweed '57** as a complete Bassman 5F6-A: two 5881, GZ34, choke and feedback instead
  of the power amp of a small combo
- **Gold ODS** after the schematic of number 124, the best documented amp of its kind: its tone stack, local feedback in the second stage, damped overdrive stages with Level between
  and Ratio behind them, no additional stage in front of the phase inverter, four 6L6 instead of two. The overdrive now comes from the preamp and no longer from a power amp far over its limit.
  It has a little more mids from 1 to 3 kHz, tighter lows and a softer top
- **The loudspeaker as a load** after measured impedance curves, in all six amps: more presence above 1 kHz, a little less between 160 and 400 Hz. Its distortion is fitted again, now to
  the measurement of a 12" speaker at four frequencies instead of one
- The feedback from the loudspeaker to the phase inverter works without any delay in Tweed, Gold and Brit, as in the real amp

**Changed**

- **GAIN** of these four amps and **MASTER** of Blackface, Tweed and Brit are the knobs of the originals. These have less gain than the amps of 8.1: 5 there is about 8 now. MASTER at 10 is the original,
  which has no such knob. Factory presets and your own presets are converted. **In a project from 8.1.0 or older the knobs keep their positions, and their old scale, until you load a preset there**
- Turned up fully these amps are more open than before, and they clean up earlier when you play softer
- All factory presets are matched to the new amps, with recordings of a real guitar. The springs are no longer pulled up by an overdriven power amp, so 30 presets have REVERB a
  little higher (by 0.5 to 2). *Tweed Wail* got *Pure Boost* in front, for the sustain
- Doubler: 15 ms is the new default (was 20). Projects, your own presets and the two factory presets with the doubler keep their value
- Computing time: about as before with Blackface, Steel and Carbon, about a quarter more with Tweed, Gold ODS and Brit, whose power amps are solved together with their feedback

**Fixed**

- PRESENCE of Tweed and Brit can be turned while playing without a click
- The lists of the cabinets and of the delay's SYNC show their entries in full

## 8.1.0

A room around the amp, and compressor, wah and vibe as real circuits.

**New**

- **The room around the amp**: with ROOM in the cabinet panel you hear a stereo pair of microphones a few metres away, in one of three rooms (S, M, L). The room is calculated: every
  reflection of the first 60 ms leaves the cabinet in its own direction, darker to the sides and, with an open back, also to the rear. At 0, where all projects from
  before start, everything sounds as in 8.0 ([how it works](docs/room.md), [how to use it](docs/manual.md#the-room))
- **Studio Comp, Blues Wah and Liquid Vibe as circuits** ([parts and checks](docs/pedals.md)). The compressor is an optical one now: a diode shines on a photocell, the pick gets through and the
  note comes back the slower, the longer it was held down. The wah loads the pickup, loses the bass below its peak and barks on loud notes. In the vibe a lamp flares up between four
  photocells, as measured at an original

**Changed**

- 30 factory presets use the new room, 19 of them instead of the "Room" of the studio reverb. The presets with compressor, wah or vibe are matched to the new pedals
- Your own projects with one of these three pedals sound a little different ([what to look at](docs/manual.md#projects-from-80-and-older))
- The circuits take about a quarter less computing time, on hard strokes as well, and sound exactly the same: the tubes that conduct at the moment are solved by code made for just that case

**Fixed**

- LV2: a preset chosen in the list of the DAW no longer sets INPUT, INTERFACE and the noise gate back, and no longer clears the other A/B slot

## 8.0.0

Now the whole way of the signal is calculated: after amps and springs also the drive pedals in front of them, and the loudspeakers and microphones behind.
All amps sound a little different, also in projects from 7.0.0 and older ([what to look at](docs/manual.md#projects-from-70-and-older)).

**New**

- **Loudspeakers and microphones calculated from physics**: how the paper cone vibrates and breaks up, how the sound leaves an open or closed cabinet, and
  what a microphone hears at every place in front of it, instead of a set of filters. This changes the sound of all amps
  ([how it works, what is assumed](docs/speaker.md))
- **BODY** in the cabinet panel: from lean and open to a full bass. Fully up, where all presets and older projects start, the bass is that of 7.0
- **Green Screamer (TS and BB), Golden Blend and Round Fuzz as complete circuits**, part by part like the amps and checked against ngspice, instead of filters
  and distortion curves. The fuzz takes the pickup, the volume pot and the cable of the guitar into its circuit and cleans up when you turn down there. The overdrives
  keep the clean signal of the original circuits under the distortion ([parts and checks](docs/pedals.md))
- **Favourites**: a star next to the preset name and in the preset menu, a folder of their own, and arrows that step through them only
  ([how](docs/manual.md#favourites))
- **INTERFACE** is remembered: a new project starts with the value you set last. Existing projects keep theirs

**Changed**

- The pedals see the voltage of the guitar, no longer adapted to the sensitivity of the amp. In front of Tweed, Gold ODS and Steel they distort
  a little differently than in 7.0, and the Round Fuzz drives the Tweed harder, the Gold ODS and the Steel less hard. In your own presets, correct that with its VOLUME
- TONE of the Green Screamer and TREBLE of the Golden Blend work as in the originals: 5 is darker than before, 7 to 7.5 about as bright as 5 was. In your own
  presets with these pedals, turn them up a little. The factory presets are adapted
- The factory presets are matched in loudness to the new cabinets, now with recordings of a real guitar, and so is your own impulse response (0.7 dB quieter
  than before)
- The computing time is that of 7.0.0. Only presets with the Round Fuzz need more, on hard strokes up to a third

**Fixed**

- Saving a preset, CLAP and LV2: the letters of the name often did not arrive, because the keyboard still belonged to the DAW. Now the name can be typed at
  once, and afterwards the DAW has its shortcuts back. A click into the name no longer cancels the entry
- VST3: after opening a project, the window could show the name of another preset
- *Brit '62*: the white line of the cover ran through the buttons at the top. Now it frames the grille cloth, as on the real amps
- *Dual Amp* with *Carbon* and *Steel* together: the switches MID and DEEP and the filters of the Steel lay on top of each other, and a click on DEEP
  could change the LOW FILTER instead

## 7.0.0

Closer to the real amps, and with a sixth one. All amps have new tubes and output transformers, also in projects from
6.3.0 and older. They are as loud as before but sound a little different ([how](docs/manual.md#projects-from-63-and-older)).

**New**

- **New amp: Carbon '06**, a 100 W boutique amp for smooth, full clean tones, as a complete circuit, with the switches BRIGHT, MID and DEEP, a
  CONTOUR control in place of PRESENCE, its own cabinet *2x12 Oval Back* and eight presets
  ([what is documented, what is assumed](docs/amps.md#carbon-06-what-is-documented-what-is-assumed))
- **New spring reverb**: the tanks are calculated from the physics of helical springs. Every echo drips from low to high as in a real
  tank, and the reverb rings for about three seconds instead of one and a half. **SPRINGS** chooses between two long springs, three long ones and a
  short tank, **SEND** sets how hard they are driven (5 = as before). It takes less than half the computing time of the old one
- Tubes fitted to the complete curves of the data sheets, and an output transformer with hysteresis, in all amps
  ([Tubes and output transformer](docs/tubes.md)). The switch CIRCUIT of the test builds is gone, the setting is ignored
- **Ten presets "Soul Blues"** in *Classic Styles*: the guitar sounds of soulful blues pop of the mid 2000s
- **SPEAKER DRIVE**: the loudspeaker as a moving part. The cone runs out of travel on loud low notes, the voice coil gets warm, and the power
  amp feels both. 0 = off (as before), 5 = the real speaker, 10 = three times the travel
- **INTERFACE**: tell the plugin how much level your audio interface takes, and the amps get the true voltage of your guitar. The display next to it
  shows this voltage
- **A/B compare**: two complete sounds, one click apart. Both are stored with the project

**Fixed**

- *Steel '79*: the power amp oscillated between 24 and 29 kHz, in quality Eco at every setting, in Normal with MASTER very low or fully up.
  You could not hear that directly, but it took headroom from the notes. The four presets with this amp change by up to 1.7 dB in single
  octave bands

**Changed**

- The presets of *Tweed*, *Brit* and *Carbon* choose the tank that suits the amp, and *Surf Trem Clean* drives the springs hard. All presets are as loud
  as before
- The computing time is that of 6.3.0, although tubes, transformers, loudspeaker and springs are simulated in more detail: the solvers of the circuits
  got faster by about a tenth
- With INTERFACE set, clean presets lower their OUTPUT when they are loaded. A real guitar drives the amps harder on hard strokes, and *Steel Big
  Clean* for example went 6 dB over full scale. Without INTERFACE nothing changes
- VST3 only: hosts store automation of a list as a fraction of its length, and the lists of amps and cabinets have one more entry now. If you
  automated *Amp Model*, *Amp B Model* or *Cabinet*, check these lanes. Stored projects and CLAP are not affected
- The marked zone of the IN meter is narrower (−20 to −8 dBFS), and the hint next to it goes by the loudest note of the last three seconds

## 6.3.0

A release for quality: the whole code was reviewed, and what the review found is fixed. The sound is the same as in 6.2.0, to the last bit as
long as no control moves. Projects and your own presets of 6.2.0 open unchanged.

**Fixed**

- *Round Fuzz*: crackling when BIAS was turned while a note sounded
- Studio reverb: a click when the type was switched while a note sounded
- PRE-DELAY, TREBLE of the *Golden Blend* and fast jumps of GAIN moved in audible steps
- Delay synced to 1/2 notes: too short below 60 BPM. Notes that do not fit into the delay are halved and stay on the beat
- MIX of the delay moves equally fast at every sample rate (unchanged at 48 kHz)
- When a project was loaded while playing, the engine could keep an old value of a control
- *Transpose* could read outside its buffer for a moment if the interval was raised while playing
- IR files: the interface reported *IR loaded* for unusable files. Now it says in red why a file cannot be used. Absurd values in damaged
  files no longer lead to invalid numbers
- Windows: the field for the preset name said *new* although saving would replace a preset (`blues` and `Blues`)

**Changed**

- Documentation, installer and scripts are in English
- 29 presets have neutral names; sound and program number are unchanged, and projects with the old names still find their preset
- The packages contain the licence notices of all third-party software (`LICENSE.txt`)

**For developers**

- New tests: the sound of all presets against a stored reference, every control moved from end to end while a note sounds, projects of older
  versions, damaged files, random settings, several threads, sanitizers, and automatic runs on GitHub
- The packages are only built if all tests pass
- Results of the review: [Audit before 6.3](docs/audit-6.3.md). Known and still open: DPF, the plugin framework, can lose settings if a host reads
  projects in very small pieces. No host is known that does this

## 6.2.0

- **New amp: Steel '79**, a big, clean 100 W amp as a complete circuit, with LOW and HIGH filter switches and four presets
- **Second microphone** in front of the same cabinet, with its own type, position, distance, level and pan. The two are aligned in
  time and never cancel each other
- **Cabinets retuned**: more body between 200 and 400 Hz, less of the hard hump around 2 kHz, and the fine peaks and notches of a
  real cone
- **Fuller clean presets**: 19 clean and warm presets have more bass and low mids, most of them with a ribbon as second microphone
- **Load peaks**: the most expensive block of 64 samples at a hard attack needs 20–40 % fewer solver steps (the cause of crackling at
  small buffers), half as many in *ECO*
- **Dual Amp**: the second amp runs on its own CPU core, bit-identical and without latency. New: LEVEL A and LEVEL B
- **Gold ODS**: the extreme end of the gain control is gone. From 5 to 10 the gain now rises evenly by 23 dB (before 60 dB, most of it
  only noise). The presets are converted
- Blackface: the bright capacitor has 47 pF instead of 120 pF (about 6 dB less at 6 kHz with low gain)

*Projects from 6.1:* the Gold ODS distorts less above gain 5. The same sound: 5.5 → 7, 6 → 8.3, 6.5 and more → 10. All sounds with a
built-in cabinet are a little fuller.

## 6.1.0

A quality release without new features.

- Invalid or huge input values from a plugin in front no longer mute Bluesglow
- No more clicks when switching EQ, delay, reverb, BRIGHT and ping-pong or moving the microphone quickly
- Controls and automation move equally fast at every buffer size
- The name of the preset stays when the window is closed or the project is reloaded
- Gold ODS: both overdrive stages are one circuit (−55 dB of deviation from ngspice at full overdrive)
- Tweed '57 and Brit '62: the whole preamp is one circuit, with the 270 kΩ mixing resistors of the two channels
- **Aliasing**: inharmonic side tones are mostly 10–30 dB lower in *STD*
- **CPU**: spring reverb, tremolo, delay and studio reverb cost nothing while they are off. In silence the plugin falls asleep (below
  0.2 %)

*Projects from 6.0:* Tweed and Brit distort a little less above gain 5. The same amount of distortion: about 7 instead of 6 (Tweed) and
8 instead of 6.5 (Brit).

## 6.0.0

- The engine *Classic* is gone; all amps are circuit simulations
- New solver: about 40 % less CPU load with all effects
- New pedals: **Pure Boost** and **Bucket Echo** (analog delay before the amp). The Green Screamer has a second voice (BB)
- **Noise gate** with two stages, LEARN, release time, noise meter and LED
- New doubler with a single knob, soft fades when pedals are switched, 20 new presets

*Projects from 5.x* that used *Classic* now play through the circuit simulation and sound different.

## 5.1.0

- Gold ODS: no more motorboating and hum above gain 7 (−100 instead of −55 dBFS without a signal)
- The output is bit-identical for every buffer size of the host
- No thump when moving Tube Age, the same start after every activation

## 5.0.1

- Fixed: whistling of the Gold ODS, clicks of several controls, thumps after changing presets or amps
- Interface: small print larger and brighter

## 5.0.0

- **Dual Amp**, **Transpose**, **Doubler**, **Guitar & Cable**
- Tremolo and reverb driver as circuits, more accurate output transformers and phase inverters
- Presets in folders, 42 new ones; quality mode *ECO*

## 4.0.0

- The amps as **circuit simulations** (nodal DK method with Newton iteration, tube models after Koren, checked against ngspice)
- New controls: Variac, Rectifier, Bias, Tube Age
- Impulse responses up to 1 second without latency

## 3.0.0

- Windows version, Brit '62, Blues Wah, Round Fuzz, Liquid Vibe, tuner, your own impulse responses and presets, *HQ* mode
