# The room around the amp

With **ROOM** you hear two more microphones: a stereo pair a few metres in front of the cabinet. They get what the room makes of the
sound. Like the [loudspeakers](speaker.md), the room is calculated; no recordings of rooms are used, and none are contained.

## What is calculated

A cabinet stands on the floor of a rectangular room. For both microphones, Bluesglow follows the sound on all its ways:

| Step | How |
|---|---|
| **What leaves the cabinet** | The calculated cone, seen from far away and from every direction. On the axis it is bright, to the sides it gets duller. The bass goes everywhere if the back is closed. With an open back, the cone also radiates backwards, out of phase and with less treble: strong behind the cabinet, while both sounds cancel each other at the sides |
| **The first 60 ms** | The direct sound and every single reflection from floor, ceiling and walls (image source method): 60 of them in the large room, 1,000 in the small one, each with its own delay, its own direction out of the cabinet and what the surfaces have swallowed on its way |
| **After that** | So many reflections arrive that one can only hear their statistics. From here on it is noise with the right level, the right sound and the right decay in every octave (Eyring's formula, damping of the air) |
| **The microphones** | Two cardioids that point away from the amp, so that they hear more of the room than of the speaker. In the bass they pick up nearly the same, above that something different: that makes the sound wide |

The sound takes 5 to 12 ms to get to these microphones. That is part of the room, like in a studio. The microphones at the speaker, and with them
your playing, still have no delay.

## The three sizes

| SIZE | Room | Microphones | Reverberation time (1 kHz) |
|---|---|---|---|
| **S** | 4.3 × 3.5 × 2.5 m, carpet, a lot of absorption: a small recording room | 1.9 m away, 0.9 m apart | 0.33 s |
| **M** | 7.4 × 5.7 × 3.1 m, wooden floor with a rug: a studio | 2.6 m away, 1.3 m apart | 0.53 s |
| **L** | 13.2 × 9.3 × 5.2 m, wood and brick: a large live room | 4.0 m away, 2 m apart | 1.2 s |

The absorption of the surfaces is a mixture of published tables (wood on joists, carpet, plasterboard, brick, mineral wool).

## Checked

- The bass of an open cabinet is about 10 dB weaker at the sides and just as strong at the back, and the sound radiates forwards in an ever narrower cone from 300 Hz up. That is
  also what a measurement of a 1x12 combo found (T. de Clercq, 1999)
- The finished responses fade as fast as the formula says, within 10 % between 250 Hz and 4 kHz, and there is no step where the single reflections give way to the noise
- The balance of bass, middle and treble of the room is within about 3 dB of that of the ribbon microphone at the speaker. At ROOM 10 the tone changes by about 1 dB per third of an octave: it
  gets wider and deeper, not hollow
- Left and right have little in common above 500 Hz (correlation below 0.25)

## Good to know

- The room does not make the sound louder: at ROOM 10 the pair is as loud as the microphones at the speaker, and both together are as loud as those alone. At 5 it is 10 dB quieter
- It belongs to the cabinet: the 4x10 excites it differently from a closed 1x12, and BODY changes its bass as well. Equalizer, doubler, delay and studio reverb come after it
- With **your own impulse response**, speaker and microphone are part of that response. The room then reflects its sound, with the directions of an open 1x12
- With *Off (external IR)* there is no room
- With **Dual Amp**, both amps stand in the same room
- The small room part that DISTANCE has always added stays as it was, so older projects sound the same
- All responses are calculated when the plugin is loaded (about 0.3 s, once per sample rate for all instances). While ROOM is up, it costs about 1 to 2 % of a core; at 0 nothing

## What is simplified

- The rooms are rectangular and empty. To make up for that, the reflections are shifted by up to 8 cm: in a perfect box, the distant ones line up and whistle
- The materials reflect at all angles alike and without a phase shift, and nothing gets diffracted or scattered by furniture
- With more than one speaker, the direction in which they add up or cancel is averaged

## Sources

- J. B. Allen, D. A. Berkley: *Image method for efficiently simulating small-room acoustics*, JASA 65, 1979
- E. De Sena, N. Antonello, M. Moonen, T. van Waterschoot: *On the Modeling of Rectangular Geometries in Room Acoustic Simulations*, IEEE/ACM TASLP 23, 2015 (why the images have to be shifted)
- A. Lindau, L. Kosanke, S. Weinzierl: *Perceptual Evaluation of Model- and Signal-Based Predictors of the Mixing Time in Binaural Room Impulse Responses*, JAES 60, 2012 (from when on a room is only statistics)
- T. de Clercq: *Directivity Analysis of an Open-Back Combo Electric Guitar Amplifier's Radiation Characteristics*, New York University, 1999
- Absorption coefficients: [sengpielaudio.com](https://sengpielaudio.com/calculator-RT60Coeff.htm), [pyroomacoustics](https://pyroomacoustics.readthedocs.io/en/stable/pyroomacoustics.materials.database.html); damping of the air: ISO 9613-1
