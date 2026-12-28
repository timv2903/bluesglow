# Audit before 6.3

A review of the whole code base after 6.2.0, before any new feature. The sound of 6.2.0 counts as approved, so nothing here is about taste.

1. **Safety net** – tests that notice every unintended change of the sound, broken projects, damaged files and data races. *Done.*
2. **Reading** – every file of `dsp/`, `plugin/` and `packaging/`, each suspicion checked with a small program or a measurement. *Done; the result is this list.*
3. **Fixing** – what is worth it from the list, each fix with a test that fails without it. *Done, except D1, which belongs to DPF.*
4. **Tidying up** – only where the list says so, with bit-identical output. *Done.*

## Findings

| | Finding | Effect for the player | Severity | Status |
|---|---|---|---|---|
| [F1](#f1) | Round Fuzz: spikes while BIAS moves | Crackling when the knob is turned or automated | **medium** | fixed |
| [F2](#f2) | Studio reverb: changing the type clicks | One soft click if a note sounds | **medium** | fixed |
| [R1](#r1) | Settings are handed over between two threads without protection | None seen; in theory a wrong setting until the next change | **medium** | fixed |
| [F3](#f3) | PRE-DELAY and Golden Blend TREBLE move in steps | Faint zipper noise during fast moves | low | fixed |
| [F4](#f4) | GAIN moves in steps when it jumps from one end to the other | Faint zipper noise for 10 ms | low | fixed |
| [S1](#s1) | Delay synced to 1/2 notes is too short below 60 BPM | Echoes off the beat in very slow songs | low | fixed |
| [U1](#u1) | Windows: a preset can replace another one unannounced | `blues` overwrites `Blues`, the field says *new* | low | fixed |
| [U2](#u2) | "IR loaded" also appears for unusable files | Contradicts the red text in the IR field | low | fixed |
| [D1](#d1) | DPF loses settings if a host reads projects in small pieces | None known; the common hosts read at once | low | open (DPF) |
| [R2](#r2) | Meters are read while they are written | None | low | fixed |
| [T1](#t1) | The release script skips the new tests | A mistake could reach a package | low | fixed |

### F1
**Round Fuzz, BIAS** (`dsp/BluesPedals.hpp`, `Fuzz::set()`). The anti-aliasing compares the integral of the distortion curve at two neighbouring
samples. BIAS changes the curve, but the stored value still belongs to the old one; where the signal is nearly flat, the small difference is
divided by almost nothing.
*Measured:* a slow turn from 2 to 8 gives a peak of 0.88 instead of 0.28; a jump from 0 to 10 gives −35 dBFS above 5 kHz, where a click may
have −60 at most. *Fixed:* the stored value is computed again when the curve changes. No spikes any more, −72 dBFS like the note itself.

### F2
**Studio reverb, type** (`dsp/StudioReverb.hpp`, `setType()`). The delay lines are emptied while the output is muted, but the input of the reverb
carries on at full level, so the first reflections of the new type start with a step. The line of the early reflections also still holds what was
played when *Room* was last in use.
*Measured:* −46 dBFS above 5 kHz (Plate → Room). *Fixed:* all lines are emptied, and a note that sounds at that moment comes in within 20 ms (−119 dBFS).

### R1
**Settings between threads** (`AmpEngine::setParams()`, `params_` in the plugin). Loading a project writes all settings from the main thread of the
host while the audio thread reads them and may write automation at the same moment. The thread sanitizer reports it. On today's processors a single
value cannot be torn, but two writers at the same instant can leave an old value in the engine until the setting changes again.
*Fixed:* one atomic value per setting (`SharedParams`); the audio thread copies them at the start of a control interval. The plugin keeps no second
copy any more. The sound is the same.

### F3
**Steps.** PRE-DELAY jumps every 32 samples (−53 dBFS during a jump over the whole range), and so do the filter coefficients of the Golden Blend
TREBLE (−57 dBFS). *Fixed:* both glide from sample to sample.

### F4
**GAIN.** Not in the first version of this list: the new test for all controls found it. A jump from 10 to 0 reaches −59 dBFS with a clean amp and −52 dBFS
with the overdrive channel of the Gold ODS, because the first steps of such a jump are the largest. *Fixed:* no control travels from end to end in
less than 60 ms, and the overdrive share glides from sample to sample (−63 dBFS at most). A knob turned
by hand is slower than that and moves as before.

### S1
**Slow tempos.** The delay line ends at 2000 ms: a 1/2 note at 50 BPM should be 2400 ms. Only 1/2 is affected at real tempos
(1/4 below 30 BPM). *Fixed:* up to 2600 ms, which fits into the same memory, so 1/2 is right from 46 BPM on. A longer note is halved and stays on the beat.

### U1
**Preset names.** Windows file names ignore upper and lower case, the comparison behind *new / replaces* does not. *Fixed:* the plugin asks the file system.

### U2
**Message.** The interface says "IR loaded" before the file has been read. *Fixed:* the interface checks the
file by the same rules as the plugin and says why it cannot be used; error messages are red.

### D1
**DPF, not Bluesglow** (`stateLoad` in `DistrhoPluginCLAP.cpp`, `setState` in `DistrhoPluginVST3.cpp`; the newest DPF still has it). If the host hands
over the project in pieces of less than 511 bytes, the end of a text is recognised by a leftover byte of the previous piece. *Measured with CLAP:* 200
to 240 of 510 piece sizes lose settings, depending on what that byte happens to be; the VST3 code has the same pattern. *Open:* belongs into DPF. No host is known that does
this, and carrying a patch along would cost more than it brings. `state_test` counts the losses and says so.

### R2
**Meters** are plain numbers, written by the audio thread and read by the host. *Fixed:* atomic.

### T1
`packaging/build-release.sh` runs the large test program only. *Fixed:* it runs the complete `ctest`, and all programs under Wine for Windows. The click tests turn every knob in
silence, but only 54 chosen moves are tried while a note sounds. With every control in that list, F1 to F3 would have been found.
*Fixed:* every control jumps from end to end and back while a note sounds.

## Already fixed

Two mistakes the new tests found by themselves. Neither changes the sound of a preset.

- **Transpose:** if the interval was raised during a crossfade, a negative position was used as an index (undefined behaviour)
- **IR loader:** absurd sample values in damaged files overflowed into invalid numbers (1 of 16 000 damaged files)

## Tidying up

Nothing here was wrong, and none of it could be heard.

| | Status |
|---|---|
| The table of amp values was built anew every 32 samples just to look up the rectifier (`AmpEngine::circuitControls()`) | done |
| Early reflections of *Room* computed four powers per sample that never change | done, constants |
| `CircuitAmp::recover()` was never called | removed |
| The smoothing of the delay's MIX depended on the sample rate (42 ms at 48 kHz, 10 ms at 192 kHz) | done, 42 ms everywhere |
| The error text of the IR loader did not cover 64-bit float files | done together with [U2](#u2) |
| Spring reverb at 192 kHz: the chirp should sit slightly lower than at other rates | a mistake of this review: measured, it arrives at the same time at all rates (within 0.1 ms) |
| `BluesglowUI.cpp` draws everything in one file of 2000 lines | left alone. It is well divided inside; splitting it only pays off with the next larger change |

*Checked:* 120 random settings at six sample rates, with controls and presets changing while a note sounds: every output sample is identical with the
version before. The only exception is the delay's MIX while it moves, at other rates than 48 kHz.

## Checked and in order

- **Circuits:** netlists, solver, tube models, operating points and the reuse of matrices; no calculation errors found
- **Real time:** no memory allocation on the audio thread in any mode. The most expensive 64-sample block while switching amp, cabinet or
  quality: 0.4–0.7 ms, with *Dual Amp* 0.5–0.9 ms of 1.33 ms available (the output is silent at that moment)
- **Loading:** preparing the engine takes 12–24 ms, an IR 0.11 s at most
- **Second thread** of *Dual Amp*: start, handover and shutdown
- **Convolution, oversampling, filters, noise gate, tuner, delay, echo, doubler, cabinets**
- **Files:** presets are replaced atomically, numbers do not depend on the language of the system, umlauts work on Windows
- **Projects** of 5.1.0, 6.0.0, 6.1.0 and 6.2.0 load with every value
- **Installers:** old versions are replaced, own presets stay
- **Licences:** all permissive, every notice is in the packages

## Results of the safety net

| Test | Result |
|---|---|
| Sound of all 88 presets against 6.2.0 | Bit-identical (GCC and Clang); Windows: 0.005 dB at most |
| Does it notice changes? | Yes: a treble capacitor of 265 instead of 250 pF, and 0.3 dB at one microphone peak |
| 16 000 damaged WAV and 16 000 damaged preset files | No crash, no invalid value |
| 9266 random control changes at all sample rates | Output finite, never above full scale |
| Memory allocations on the audio thread | None |
| Projects of 5.1.0 to 6.2.0, 3000 damaged projects | All values correct, no crash |
| Address and undefined behaviour sanitizer, all tests | Clean after the fixes above (one more hit was in a test program itself) |
| Thread sanitizer, all tests | Clean. Loading a project while playing showed [R1](#r1); it is a test of its own now (`robustness_test threads`) |
| Coverage | 99.1 % of the 4275 lines of `dsp/` and `plugin/` (without the interface). The rest are emergency exits; two real gaps: the host's tempo and the IR loader inside the plugin |
| GitHub: Linux with GCC and Clang, Windows | All tests pass |

After the fixes:

| Test | Result |
|---|---|
| Sound of all 88 presets against 6.2.0 | Still bit-identical |
| 222 jumps of all controls while a note sounds | Loudest click −61.5 dBFS above 5 kHz; before the fixes 8 of them were louder than −60 dBFS |
| Delay synced to the host, 21 to 120 BPM | Always on the beat |
| Projects: tempo of the host, usable, damaged and missing IR file | Closes the two gaps in the coverage above |
| CPU load | Unchanged |

How to run all of it: [Testing](testing.md).
