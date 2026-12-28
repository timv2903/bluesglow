# Tubes and output transformer

From 7.0 on, the tube models of all amps follow the complete curves of the data sheets, and the output transformer has an iron core that
remembers. Up to 6.3 the tubes were Koren's equations, each fitted to one operating point of the data sheet, and the core only saturated. The
tables below compare the two; the plugin itself contains only the new ones.

## What the curves are fitted to

Points were read from the published curve sheets (plate current over plate voltage, for the grid voltages printed there) and the constants
of the equations fitted to all of them at once. The table compares both models with these points: root mean square of the relative
deviation, and the share of points that are met within 10 %.

| Tube | Source of the curves | Points | Up to 6.3 | 7.0 |
|---|---|---|---|---|
| 12AX7 | General Electric ET-T509B | 20 | 18 %, 45 % of the points | **1.6 %**, 100 % |
| 12AT7 | General Electric ET-T1440 | 16 | 17 %, 44 % | **14 %**, 88 % |
| 12AY7 | General Electric GL-6072 (the same tube, selected) | 13 | 33 %, 38 % | **3 %**, 100 % |
| 6V6 | General Electric 6V6-GTA | 56 | 13 %, 70 % | **2 %**, 100 % |
| 6L6 | General Electric 6L6-GC, ET-T1515A | 145 | 15 %, 62 % | **5 %**, 97 % |
| KT66 | GEC | 69 | 21 %, 39 % | **7 %**, 91 % |
| EL34 (new in 12.0) | Mullard | 151 | | **7 %**, 89 % |

The 12AT7 looks worse than it is: two points at low plate voltage, close to cut-off, cause nearly all of the deviation. This tube is the phase
inverter of the Blackface and drives its reverb, and works far away from there.

## Checks with values that were not used for the fit

**Output stages.** General Electric gives the operating data of seven push-pull stages with these tubes. Calculated with an ideal transformer:

| | Up to 6.3 | 7.0 |
|---|---|---|
| Output power, rms deviation | 17 % (always too low) | **3.5 %** |
| Distortion (data sheets: 1.8 to 5 %) | 2.4 to 8.4 % | 1.0 to 4.0 % |

| Stage | Data sheet | Up to 6.3 | 7.0 |
|---|---|---|---|
| 2× 6V6, 285 V, 8 kΩ | 14 W, 3.5 % | 11.3 W, 6.5 % | 13.5 W, 3.1 % |
| 2× 6L6, 360 V, 6.6 kΩ | 26.5 W, 2 % | 22.6 W, 6.3 % | 27.1 W, 1.0 % |
| 2× 6L6, 450 V, 5.6 kΩ | 55 W, 1.8 % | 49.2 W, 6.1 % | 56.2 W, 3.1 % |

For the EL34 Mullard gives push-pull stages from 250 to 400 V. Their output power comes out within 7 % (rms).

**Preamp stages.** Philips measured complete amplifier stages with the ECC83 (= 12AX7). For fourteen of them the new model gives the plate current
within 5 % and the gain within 7 %.

`circuit_test` repeats all of this for the new tubes, and compares a gain stage and a complete overdrive with the 12AX7 to ngspice, sample by
sample ([Testing](testing.md)).

## What is different in the model

- **Triodes:** Koren's equation with a contact potential added to the grid voltage, and a grid current that sets in softly from about −1 V, as
  in the data sheets, instead of at 0 V.
- **Beam tubes** (6V6, 6L6, KT66): Koren's equation has a soft knee for all currents alike. In a real beam tube the plate takes all it can carry at
  its voltage, and only what the cathode delivers beyond that goes to the screen. So all curves rise along the same steep flank, and each leaves it
  at a different voltage with a sharp knee. The plates can swing lower before the tube gives in: this is where the missing power was.
- **EL34:** a true pentode with a grid in front of the plate instead of beam plates. The same equations fit it, but with a wide, soft knee: it gives in
  earlier and more gradually than a 6L6.

## The output transformer

Up to 6.3 the core was an inductance that saturates. Now it also has **hysteresis**: the iron resists small changes and remembers where it came
from. It is described by four stop operators (Prandtl's model), which can only take energy, never give any, so the calculation is stable at every
sample rate. It saturates more suddenly than before (7th instead of 4th power), as measured on real cores.

The effect is small, and is meant to be: very quiet notes lose up to 2 dB at 40 Hz, at playing level it is less than 1 dB.

**Assumed:** the size of the hysteresis. No measurements of the transformers in these amps are published. The shape follows J. Macak, *Real-time
Digital Simulation of Guitar Amplifiers as Audio Effects* (Brno 2011), which uses measurements of a comparable transformer by R. C. D. de Paiva et
al., *Real-Time Audio Transformer Emulation for Virtual Tube Amplifiers* (EURASIP 2011), and calls its influence on the sound very subtle.

## What it costs

About 5 % more computing time than 6.3, also in the most expensive blocks. Above 1.5 kHz, fully overdriven single notes of Blackface, Tweed and Brit
have 3 to 9 dB more aliasing (at −52 dB or below), because the plates move faster; the Steel has 15 dB less.
