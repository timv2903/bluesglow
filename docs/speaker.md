# Loudspeakers and microphones

From 8.0 on, the cabinets are no longer sets of filters. Bluesglow calculates how the cone of a 10", 12" or 15" guitar speaker vibrates and what a
microphone in front of it hears. No recordings of cabinets are contained.

## What is calculated

| Step | How |
|---|---|
| Voice coil and resonance | Resistance of the voice coil and the resonant frequency are those of the load of the power amp ([The loudspeaker](amps.md#the-loudspeaker)). The inductance belongs to the fit below, which is made at constant voltage |
| Cone | A thin shell of paper: 44 conical rings, 8 for the corrugated surround and 10 for the dust cap (finite elements, with stretching, bending and losses). Up to about 1 kHz it moves as a whole, above that it breaks up: waves run between voice coil and surround |
| Sound at the microphone | Every ring radiates on its own. The sound of all rings adds up at the place of the microphone, with the right delay for each, also close up |
| The rest of the cabinet | The other speakers, the sound that bends around the edges of the baffle, and the back of the cone: out of phase and through the open back, half of it with an oval opening, not at all with a closed one |
| Microphone | Pressure and velocity of the air. A ribbon microphone (figure of eight) hears the velocity, the others (cardioid) both. That is where the proximity effect comes from |

None of this depends on the level, so the result is an impulse response for each place of a microphone: 17 positions × 10 distances (the last one, 92 cm, only helps between 39 and 60 cm) × 3 microphones
× 7 cabinets. They are calculated when the plugin is loaded (about 0.4 s, once per sample rate for all instances). Between these places the
neighbours are blended (up to 5 kHz within 0.3 dB on average of the calculation for that very place), so a microphone can be moved while you play. There is no latency. What does depend on the level, travel and heating, is
[SPEAKER DRIVE](manual.md#speaker-drive) and acts before.

**POSITION** goes from the centre of the dust cap to 11.5 cm beside it (10" speakers: 9.5 cm), **DISTANCE** from 2 cm to 60 cm:

| DISTANCE | 0 | 2.5 | 5 | 7.5 | 10 |
|---|---|---|---|---|---|
| in front of the baffle | 2 cm | 5 cm | 11 cm | 26 cm | 60 cm |

## What the cones are fitted to

Thickness, stiffness, density, losses and shape of the paper are not published for any speaker. They were chosen, within the limits of what
is plausible for paper cones, so that two things come out right at the same time:

1. **The frequency response on the axis**, read from the data sheets of Celestion and Jensen for six speakers. That is a measurement from afar. For the [15-inch speaker](#the-15-inch-speaker) there is no curve, only figures.
2. **The balance of close microphones.** Data sheets say nothing about it. *1x12 Open Back*, *4x10 Tweed* and *4x12 Closed* follow measurements of [real cabinets](#against-real-cabinets)
   with the same speakers, *1x15 Open Back* those of a bare speaker. *2x12 Open Back*, *1x12 Closed Back* and *2x12 Oval Back* follow the same speakers
   [in other cabinets](#the-same-speakers-in-other-cabinets). None of this data is in Bluesglow.

| Cabinet | Fitted to the curve of | Deviation from the curve (rms, 90 Hz – 9.5 kHz) | Q of the resonance: speaker, cabinet |
|---|---|---|---|
| 1x12 Open Back | Jensen C12N | 2.7 dB | see below, 0.65 |
| 2x12 Open Back | Celestion Gold | 1.4 dB | 0.54, 0.61 |
| 4x10 Tweed | Jensen P10R | 2.3 dB | see below, 0.55 |
| 1x12 Closed Back | Celestion G12M-65 Creamback | 1.3 dB | 0.61, 0.98 |
| 2x12 Oval Back | Celestion G12-65 | 1.4 dB | 0.57, 0.67 |
| 4x12 Closed | Celestion G12M Greenback | 1.4 dB | 0.59, 0.90 |
| 1x15 Open Back | JBL E130, figures of the data sheet | 1.1 dB | 0.19, see below |

The deviation is that of the curves smoothed over about a sixth of an octave. With the two American speakers most of it is a hollow of the data sheets between 300 and 500 Hz that no close microphone
shows; from 600 Hz on it is 2.0 and 1.2 dB. The close microphones counted more for them, because that is what one hears. Single peaks and dips above 3 kHz are at other places than in the real speaker; that is also
the case between two real speakers of the same type. The Q follows from the published curves (their level at the resonance) and rises in the cabinet as far as the cabinet raises the resonant
frequency. The data sheets of the two American speakers state 1.0 and 1.6, measured without a cabinet. With such a Q the calculated cabinets would
have 2 to 4 dB (1x12) and 6 to 9 dB (4x10) more between 100 and 160 Hz, which the real ones do not have. So the values of the speakers used before (0.65 and 0.55) stay.

## Against real cabinets

New in 9.2. *1x12 Open Back* and *4x10 Tweed* had British speakers up to 9.1, although the cabinets they stand for came with American ones, and the amps have been working into American ones
since 9.0. Now their cones are those of a Jensen C12N and a P10R, and the cone of *4x12 Closed* is fitted again. The reference are impulse responses of three real cabinets, each with several
microphones at several places close to the speaker:

| | Real cabinet | Microphones | Difference in 9.1 | in 9.2 |
|---|---|---|---|---|
| 1x12 Open Back | Deluxe Reverb of 1966 with a C12N | 3 for the fit, 3 more to check it, 4 places each | 3.3 dB | **1.6 dB** |
| 4x10 Tweed | Super Reverb with P10R | 4 for the fit, 3 more to check it, 3 to 4 places each | 3.1 dB | **1.5 dB** |
| 4x12 Closed | 1960TV with G12M | SM57 in front of all four speakers, 4 places each | 2.3 dB | **1.2 dB** |

(rms in thirds of an octave, 100 Hz to 10 kHz, with a free overall level.) The six microphones that were not part of the fit come out as well as the others: 1.4 to 1.8 dB
instead of 3.1 to 3.7 dB. Two microphones of the same kind, or two speakers of the same 4x12, are 1 to 3 dB apart in single bands. What was wrong in 9.1:

- **1x12 Open Back**: a hump of 4 dB at 2.5 kHz too much and nearly no treble from 8 kHz on, 10 dB too little
- **4x10 Tweed**: 3 to 4 dB too much between 100 and 300 Hz and at 2.5 kHz, and 4 to 5 dB too little from 4 kHz on
- **4x12 Closed**: 3 dB too much between 2.5 and 3 kHz, 3 to 4 dB too little at 4 and 5 kHz

The calculated microphones stay as they are: with the new cones no kind of microphone is more than 1 to 2 dB away from the others over a wide range. The size of the cabinet and how far it is open at the back
changes the sound close to the speaker by less than half a dB, so these estimates stay too. Only the microphone in front of the *4x10* is now where the speaker really is, not in the middle of the baffle.

### The same speakers in other cabinets

New in 13.2. The other three 12" cabinets had only been fitted to data sheets, which say nothing about the sound close up. Now they follow impulse responses of the same speakers as well, though two of these speakers were in another cabinet than ours:

| | Speaker of the comparison | Microphones | Difference up to 13.1 | in 13.2 |
|---|---|---|---|---|
| 1x12 Closed Back | Creamback G12M-65 in a closed 4x12 | SM57 at 4 places for the fit; MD421 and M201 at 3 places each to check it | 2.7 dB | **1.8 dB** |
| 2x12 Oval Back | Heritage G12-65 in a closed 4x12 | SM57 at 4 places for the fit; MD421 at 3 places to check it | 2.0 dB | **1.3 dB** |
| 2x12 Open Back | Alnico Gold in a 2x12, places not known | 5 for the fit, 2 more to check it | 1.6 dB | **1.1 dB** |

(as above, rms in thirds of an octave.) In a 4x12, the three other speakers are heard as well: 1 to 2 dB more below 300 Hz and about 2 dB less around 600 Hz. With both the old and the new cones calculated in a closed 4x12,
it is 2.9 and 1.7 dB for the Creamback, 2.0 and 1.1 dB for the G12-65. What was wrong up to 13.1:

- **1x12 Closed Back**: 6 dB too much at 2.5 kHz, 3.5 dB too little at 5 kHz, and 1 to 2 dB too little between 300 and 600 Hz
- **2x12 Oval Back**: 3 dB too much at 2.5 kHz, 3 dB too little at 5 kHz, and 1 to 2 dB too little between 300 and 600 Hz
- **2x12 Open Back**: 3.5 dB too much at 3 kHz

**What is left:** *1x12 Closed Back* has about 2 dB too much at 8 kHz and 1.5 dB too little at 5 kHz. How the Creamback and the G12-65 sound close up in exactly these cabinets is not known: the size and the back of the cabinet are
calculated, not compared. How open the 2x12 of the Gold was is not stated either.

## The closed 4x12

The cabinet that belongs to the big British amps from the middle of the sixties on, with four speakers of 25 W. More about it is published than about the other cabinets:

| | Value | From |
|---|---|---|
| Size | 75.5 x 74.3 cm, speakers 36.0 and 35.4 cm apart. The microphone is in front of one of them, so the edges of the cabinet are at different distances | A drawing of the original |
| Resonance | 75 Hz for the bare speaker, 115 Hz in the cabinet | Data sheet; volume of about 34 litres for each speaker and the stiffness of the cone. Measured cabinets of this kind are at 107 to 117 Hz |
| Voice coil as a load | 1.0 mH parallel to 16.5 ohms, less than the other 12" speakers | Impedance curve of the sister model with the bigger magnet |
| Travel | Magnetic field and stiffness from -5 to +5 mm. The coil rests 1.4 mm beside the strongest place of the field, which gives more of the second harmonic | Laser measurement of the sister model, followed within 4 % and 11 % |

There is also a published measurement of another real cabinet with these speakers and an SM57 near the centre of the cone. It was not used for the fit. In thirds of an octave from 125 Hz to 8 kHz the
calculated cabinet is 1.9 to 3.3 dB (rms) away from it, depending on where within 4 cm of the centre the microphone was (9.1: 2.7 to 3.7 dB). The largest difference is a peak between 600 and 800 Hz, 3 to 5 dB
higher in that cabinet. Height and width of the resonance in the cabinet (45 ohms) are estimated, as is the force of the magnet.

## The 15-inch speaker

New in 12.0: *1x15 Open Back*, the cabinet of the Texas '64. Its original has one JBL D130F, a speaker with an enormous magnet, a voice coil of 4 inches made of aluminium ribbon and a dome of thin aluminium instead of a paper cap.
That gives the round, bell-like tone: the coil drives the cone far outside, the light metal dome rings on top.

| | Value | From |
|---|---|---|
| Resonance, Q | 40 Hz, 0.19 to 0.25 for the bare speaker (the 12" speakers above: 0.5 to 1.6). The magnet holds the cone so tightly that there is no hump in the bass | JBL, list of Thiele/Small parameters (E130, D130) |
| Sensitivity | 105 dB, within 1 dB from 500 to 2500 Hz; 50 Hz to 6 kHz | Data sheet of the successor E130 |
| Cone and dome | Fitted to these figures and to two impulse responses of a bare E130 close up: 1.1 dB (rms) away from both | Impulse responses: TONE3000, only to measure |
| Voice coil as a load | 0.6 mH, less than half of a 12" speaker: the highs of the amp get through | JBL, the same list |
| Travel | The coil is exactly as long as the gap of the magnet is deep, about 7 mm. So the force is halved after less than 4 mm, and the speaker softens early | JBL, *Technical Notes* Vol. 1 No. 3 |

**What is not known:** no response curve of the D130F with numbers was found. The fit uses its successor, the E130, with the same area and weight of the cone and a stronger magnet (1.35 instead of 1.2 T). How the
suspension stiffens is taken over from a measured 12" speaker.

## What came out without being fitted

- Towards the edge of the cone the sound gets darker: 4.5 cm in front of the speaker, with POSITION at 9 instead of 2, by 4 to 9 dB between 2.5 and 5 kHz. The real 1x12 above has 5.5 dB there, the calculated one 4.5 dB
- Around 2 kHz the centre and the rim of the cone move against each other. Two microphones, one at the very centre and one at the very edge, therefore
  lose up to 5 dB there; closer together they do not
- The proximity effect: 5 dB and more of bass from 60 cm to 2 cm, and most of it with the ribbon microphone

## What is assumed or simplified

- The cones are round and even. Real ones also vibrate in patterns that are not round
- The hollow of the cone in front of the baffle is not a cavity in the calculation. A more exact calculation (boundary elements) changes the balance for the same
  cone by up to 5 dB between 1 and 2 kHz. Most of that would only move into the properties of the paper, which are fitted anyway
- **Two corrections by comparison:** a wide bell of +2.5 dB at 1.7 kHz in all microphones, because the calculation has a deeper hollow there than recordings of real
  cabinets. And one of +2 dB at 530 Hz, close to the speaker, in all cabinets but *2x12 Open Back* and *1x15 Open Back*: five of the six real cabinets have that much more between 300 and 800 Hz than the calculation, with every
  microphone. Why is not known; from afar it is not there
- **The bass, set by ear:** how much of it a dynamic microphone picks up differs a lot between models, and the calculation cannot know it. With **BODY** at 10 it is
  that of the cabinets of 7.0, which were tuned by ear (about 1 dB rms apart from 80 to 450 Hz). At 0 the capsule is a lean one, with 6 dB less on the low E string and half of
  that at 150 Hz. The knob is a shelf in front of all three microphones. The ribbon and the condenser microphone need no such correction to get the bass of 7.0
- The capsules are typical ones, with a presence rise for the dynamic and a soft top for the ribbon microphone, and not particular models. The ribbon microphone has a low cut of 4 dB, as one
  would switch it in so close to a speaker
- Size of the cabinets, resonant frequencies and the way around an open back are estimates for typical combos
- Moving a microphone does not make it louder or softer with DISTANCE, as if its preamp were turned up. Towards the edge it gets softer, by about as much as in 7.0

## Sources

- Celestion, data sheets with response curves: Gold, G12M-65 Creamback, G12-65, G12M Greenback ([celestion.com](https://celestion.com))
- Jensen, data sheets with response curves: [C12N](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_C12N___Jensen_Loudspeakers.pdf),
  [P10R](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_P10R___Jensen_Loudspeakers.pdf)
- JBL: *E130* data sheet; *Technical Notes* Vol. 1 No. 3, [Choosing JBL Low-Frequency Transducers](http://warehousesound.com/r/jblTECHNOTE1-3A.pdf); bulletin SB1201 on the D130
- TONE3000, impulse responses by dahmanmusic (Deluxe Reverb of 1966, C12N), OutmodedElectronics (Super Reverb, P10R; 1960TV, G12M; Creamback G12M-65 and Heritage G12-65 in a Spider Valve 4x12), akka5 (Alnico Gold) and vulturized (JBL E130). Used to measure, not contained
- V. Dickason: *Test Bench: Celestion G12H "GreenBack" 12" Guitar Speaker Reissue*, audioXpress, with impedance and laser measurements
  ([article](https://audioxpress.com/article/Test-Bench-Celestion-G12H-GreenBack-12-Guitar-Speaker-Reissue))
- R. Aiken: *Frequency Response of a Marshall 4x12 Cabinet*, only for comparison ([aikenamps.com](https://www.aikenamps.com/index.php/frequency-response-of-a-marshall-4x12-cabinet))
- D. Greeves: *Speakers In The Spotlight*, Sound On Sound, about cone, dust cap, cabinets and placing microphones ([reprint by Celestion](https://celestion.com/wp-content/uploads/2019/10/62.pdf))
- D. T. Yeh, B. Bank, M. Karjalainen: *Nonlinear Modeling of a Guitar Amplifier Loudspeaker*, DAFx 2008

The names of speakers and manufacturers are only used to say what the calculation was compared with. Bluesglow is not connected with these companies.
