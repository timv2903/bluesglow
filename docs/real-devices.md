# Bluesglow against real devices

Schematics say which parts belong in an amp. Whether Bluesglow then sounds like the amp can only be said by the amp itself. So for 9.1 pedals and amps were compared with recordings of
real ones, in December 2026. The two new amps of 12.0 were measured in the same way while they were built.

## How it was measured

- **The recordings.** For the TS voice and the Golden Blend: a test signal and what the pedal made of it, from the open dataset *ToneTwist AFx*. For everything else: captures from
  [TONE3000](https://www.tone3000.com), neural networks that were trained to do what one device does at one setting of its knobs. A small program of our own plays them; it gives the same
  numbers as the reference player to one part in a million. They only served as a measure. Neither recordings nor captures are part of Bluesglow or this repository
- **The signal.** Passages of a real guitar, soft to loud, and tones of 220 Hz at many levels
- **The number.** Bluesglow gets the same signal. Level and delay are aligned, then the difference is taken: how much of its energy is left, between 50 Hz and 12 kHz (amps: 70 Hz to 9 kHz). 1 % is −20 dB
- **The knobs.** Often only a rough position is known, and pots differ by 20 %. So the knobs of Bluesglow were turned until the difference was smallest, and it was checked that they end up in a
  plausible place. The loudspeaker or load box on the amps is not known either and was fitted along
- **What is changed.** Only what is wrong for certain: several devices or a drawing have to agree against Bluesglow. A deviation can be the capture's, or one of a single worn device

## Pedals

| Bluesglow | Real device | Difference | |
|---|---|---|---|
| Green Screamer | Ibanez TS9 | 0.2 % | unchanged |
| Velvet Breaker | Marshall Bluesbreaker, original | 2.3 % before, **0.12 %** now | **corrected** |
| | Marshall Bluesbreaker, reissue of 2023 | 2.8 % before, **0.21 %** now | |
| Golden Blend | Self-built clone, GAIN 3, 5 and 9 | 0.9 %, 1.0 %, 5.7 % | unchanged: with parts that differ within their tolerances the last one falls to 2.3 %. For 13.0 every part was compared with a [published list](https://aionfx.com/app/files/docs/refractor_documentation.pdf) once more: all agree |
| Round Fuzz | Analog Man Sunface, guitar turned down to 8 and 9 | 3.0 %, 3.8 % | unchanged: it cleans up with the guitar like the real one |

**The error in the BB voice,** now the *Velvet Breaker*. The two resistors and capacitors at the first op-amp were taken as two branches side by side. In the original one of them sits on top of the other. The capacitor
between the two op-amps and the second half of the tone circuit were missing. With the right [circuit](pedals.md#velvet-breaker) both real pedals are met, and that at knob
positions that fit those stated. The voice is warmer now: at the same TONE there is 4 to 7 dB less above 1.5 kHz, and TONE at 10 is about what 5 was.

Not compared: the Studio Comp, the Blues Wah and the Liquid Vibe. The open recordings of a studio compressor (LA-2A) are of a different circuit, and all at one level, so they do not show how
the compression lets go.

## Blackface '65

| Real amp | Frequency response | Guitar |
|---|---|---|
| Deluxe Reverb reissue, volume 3, bass 5, treble 7 | within 0.15 dB (55 Hz to 11 kHz) | level of the recording unknown |
| Deluxe Reverb of 1967, vibrato channel | within 0.9 dB | 5.8 % |

The amp of 1967 was recorded with known voltages. With the volume that fits it best, about 5, the Blackface begins to distort at the same level, gets louder with the playing in the same way within
1 dB, and in both the third harmonic leads. Unchanged.

Its VOLUME opened later than the pot of the real amps up to 12.0: their 5 was about 6.7. Since 13.0 it is [the pot of the original](amps.md#how-the-knobs-turn).

## Brit '62

A JTM45 reissue in 79 settings of volume, tone controls and presence, and a second JTM45:

- **Frequency response**: over all 79 settings together within 1.1 dB (55 Hz to 9 kHz), with one set of parts and one load for all
- **Distortion**: with known voltages, level against level within 1.5 dB at volume 3, 5, 8 and 10, from soft to 40 dB louder. Difference with the guitar 1.6 % at volume 3, 3 % at 5, 6 % at 8 and 12 % at 10
- **Presence** acts the same up to 3 kHz; at 10 kHz the real one has 4 dB more range
- **Corrected: the capacitor of BRIGHT.** Bluesglow had 500 pF, as in later factory drawings. The reissue behaves like 104 pF, the second amp like 190 pF, and with 500 pF the
  79 settings can only be met within 2.9 dB. The traced amps of the sixties have 100 pF, 250 pF or none, and the Bassman the amp was copied from has 100 pF. So it is 100 pF now. With
  BRIGHT on and GAIN below 10 the Brit is warmer than in 9.0; with BRIGHT off or GAIN at 10 nothing changes
- Up to 12.0 the volume pot of the original was slower than ours: its 5 was about 3.5, its 8 about 8.5. Since 13.0 it is [the pot of the original](amps.md#how-the-knobs-turn)

## Gold ODS

Number 102, another amp than the one Bluesglow is built after (124), at settings that are not known in numbers, so only for orientation:

- **Clean** both stay clean up to the same level and then distort alike: third harmonic first, the second about 10 dB below it
- **Overdrive** has more second harmonic in number 102: about 6 to 8 dB. Whether that belongs to this amp, to its settings or to all of them cannot be told from one amp. Unchanged
- **Sensitivity.** How soft may a guitar be and still drive the amp to its full output? In 52 settings of the overdrive channel of number 102 this is between −36 and −63 dBFS (12 dBu, at the most sensitive frequency). The Gold ODS reaches −56 at GAIN 6.5 and −63 with BRIGHT, the end of what
  was measured. A boost in front adds its own gain on top, and up to the first test version of 13.0 some lead presets with a pedal were at −82 to −88: so much that open strings began to [whistle](manual.md#when-open-strings-begin-to-whistle) in front of the loudspeakers after a few
  seconds. They are at −71 to −74 now, about 10 dB for the pedal, and a test keeps all presets below 67 dB of gain for soft signals. GAIN fully up with BRIGHT goes to −79, all pots open: there is no recording to compare that with

## Texas '64

A Vibroverb, volume 5 and 10, without a cabinet:

- **Frequency response**: within 0.3 dB (rms, 45 Hz to 9 kHz) at both settings
- **Guitar**: difference 2.2 to 3.7 % at volume 5, 4 to 7 % at volume 10
- **Distortion** rises in the same way, the third harmonic first
- **Where VOLUME makes it break up.** The pot of the real one is open to about 0.27 at 5, from its distortion as well as from its frequency response. The vibrato channel of the Super Reverb below says the same
  (0.28 at 5, from ten captures at 3 to 6). VOLUME of the Texas follows that. With a tone of 220 Hz, volume 5:

| Input (V, peak) | 0.018 | 0.045 | 0.083 | 0.11 | 0.18 | 0.28 |
|---|---|---|---|---|---|---|
| Real amp, gain | 0 dB | +0.5 dB | −0.7 dB | −2.6 dB | −6.1 dB | −9.8 dB |
| Texas '64 | 0 dB | +0.3 dB | −0.3 dB | −2.5 dB | −6.1 dB | −9.8 dB |

- **The circuit once more, in another amp.** The Super Reverb has the same preamp with four other parts. With these parts in place, the calculation was compared with 20 captures of a Super Reverb of 1964: within
  0.9 dB (rms) over all settings together, after one common curve for each channel (load box). What remained came from the unknown pots, not from the circuit

## Stack '70

A Super Lead of 1972 in 16 settings of both volumes, tone controls and presence, straight behind the head:

- **Frequency response**: within 1.8 dB (rms, 50 Hz to 5 kHz) over all 16 settings, with one set of parts, one load and one set of pots for all; 1.6 dB if the level is free
- **Bright capacitor**: this amp has none at VOLUME I. It behaves like ours with **BRIGHT** off. All other values of the drawing of 1970 fit best, or as well as any other
- **Distortion**: level against level within 1.4 dB (rms). The real one begins to give in a little earlier and more gradually, and has more second harmonic when played softly. The values of the drawing were kept:
  one amp of more than fifty years does not say which of its parts have aged
- **Power amp by itself**, compared with captures of the power amp of a 1959: what PRESENCE adds at 1.6 kHz

| PRESENCE | 3 | 5 | 8 | 9 |
|---|---|---|---|---|
| Real amp | 1.3 dB | 4.0 dB | 6.4 dB | 7.7 dB |
| Stack '70 | 1.2 dB | 2.9 dB | 6.2 dB | 7.5 dB |

## Not available

No captures without a cabinet were found of a Bassman 5F6-A, a Steel String Singer and the amp behind the Carbon. The captures of an old silver Klon could not be used: all six settings give nearly
the same, almost undistorted sound.

## Sources

- M. Comunità, C. J. Steinmetz, J. D. Reiss: [ToneTwist AFx Dataset](https://github.com/mcomunita/tonetwist-afx-dataset), Zenodo 2024 (CC BY-NC 4.0)
- B. Colburn, S. Hawley: [SignalTrain LA2A Dataset](https://zenodo.org/records/3824876), Zenodo 2020 (CC BY 4.0)
- [TONE3000](https://www.tone3000.com), captures by slamminmofo (JTM45 reissue, Overdrive Special 102, Vibroverb, power amp of a 1959), ideofunk (Super Lead of 1972), maestrodimusica (Super Reverb of 1964), fatdracula (JTM45), gindabestari and newgearmag (Deluxe Reverb), chrisedmo and nicolasthiry (Bluesbreaker),
  danielnguyen (Sunface), ideofunk (Klon)
- [General Guitar Gadgets, original Bluesbreaker](https://generalguitargadgets.com/effects-projects/distortion/bluesbreaker/): the circuit of the BB voice

The names of devices and manufacturers only say what Bluesglow was compared with. It is not connected with these companies or persons.
