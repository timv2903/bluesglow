# Testing

All test programs are built together with the plugin and need no guitar, sound card or DAW. Everything at once (about ten minutes on four cores):

```bash
ctest --test-dir build --output-on-failure
```

GitHub runs the same tests with GCC and Clang on Linux, and the platform-independent ones on Windows, when it is told to before a release
([workflow](../.github/workflows/tests.yml)).

| Program | Checks |
|---|---|
| [`bluesglow_test`](#sound-and-engine) | Sound, levels, stability, controls, effects, presets, CPU |
| [`circuit_test`](#circuit-simulation) | Tube models, solver and circuits |
| [`fingerprint_test`](#sound-fingerprint) | The sound of all presets has not changed |
| [`pedal_order_test`](#order-of-the-pedals) | The pedals in any order: sound, and no click when they are moved |
| [`robustness_test`](#robustness) | Damaged files, random settings, threads, real-time rules |
| [`state_test`](#projects-of-older-versions) | Projects of older versions, saving and loading |
| [`session_test`](#the-window) | What the window knows and does: undo, presets, search, A/B, cabinet file, INTERFACE, LEARN, AUTO, order of the pedals, taking over the files of Bluesface |
| [`installer_test.sh`](#the-windows-installer) | The Windows installer: folders, updates, uninstalling (by hand or by the release script) |
| [`gui_test.py`](#the-window) | The window itself, with mouse and keyboard: every control, every page, no text on another one |
| [`sanitize.sh`, `coverage.sh`](#deeper-checks) | Wrong memory access, undefined behaviour, data races, coverage |

## Sound and engine

```bash
sh tests/run-tests.sh ./build/bluesglow_test
```

Spreads the checks over all processor cores (one after the other: `./build/bluesglow_test`): distortion curves of all amps, pedals,
preset levels (also with the real voltage of a guitar), settings from before 9.0 and from 9.0 to 12.x, whose knobs have other scales, the pots against their data sheets and the knobs of the amps against the drawings, stability at all sample rates and extreme settings, accuracy of the tuner, IR loader and convolution, user presets, favourites and settings (also damaged files and two windows at once),
click-free switching (every control jumps from end to end while a note sounds), the delay at every tempo, invalid input values, the same output for every buffer size and after any other preset, falling asleep and waking up, *Dual Amp* with and
without the second thread (bit-identical), two microphones without cancellation, loudspeakers and microphones between the grid points against the calculation
for that very place, against three real cabinets, at all sample rates and while they move, the room (how long it rings, how the cabinets radiate to the sides, loudness at every setting of ROOM), the spring tanks against the response calculated from
the physics of the springs and against measured tanks (delay, chirp, decay, tone), the solver finding a solution with every knob and pedal at its end, limits for the load peaks (in solver steps, so the same
on every computer) and a CPU measurement.

## Circuit simulation

```bash
./build/circuit_test
```

Tube tables against the exact models, two tubes at once against one by one, operating points, curves and complete output stages against data sheets, the transformer core,
linear networks against the bilinear transform, a 12AX7 stage, the whole preamp of the Gold ODS with its overdrive, and the twelve pedals against ngspice
(`tests/spice/`), the pedals with far too loud noise and jumping knobs, convergence of the Newton solver, the fast solver against the fully converged solution (all amps, clean to full gain),
aliasing, voltages, switches and power of the Steel '79 and the Carbon '06, power, tone and the two channels of Texas '64 and Stack '70, the voltages of Blackface, Tweed, Gold, Brit and Texas against the drawings, the feedback without delay in all amps, at all rates and with 1600 random settings, every power amp coming to rest after a burst of noise, distortion, heating
and travel of the loudspeaker against published measurements. The values of the page *Inside the Amp*, for every amp: they fit the equations of the tubes and each other, the power that goes in comes out again, and reading them does not change a single sample.

## Sound fingerprint

```bash
./build/fingerprint_test tests/fingerprint.txt
```

Renders the same phrase through all 135 presets and compares the level in nine octave bands with the stored reference; more than
0.1 dB of difference anywhere is a failure. So a change of the sound that nobody intended shows up at once. `--exact` demands that every sample is
identical, which is the measure for tidying up code (same compiler and computer). After an intended change, `--write` stores the new reference.

## Order of the pedals

```bash
./build/pedal_order_test sound
```

```bash
./build/pedal_order_test any
```

```bash
./build/pedal_order_test moving
```

`sound`: each of the 40,320 orders of eight pedals comes back from its settings, and so do boards with any choice of the twelve; a pedal on the shelf is silent to the last bit, Pure Boost with *Pre* (projects from before 11.0) sounds exactly like the pedal in front of the fuzz, wah and compressor are the same in front of the other pedals and behind them,
both fuzzes, wah, treble booster and radio boost feel the pickup only when they come first, the noise gate leaves the echoes alone at every place. `any`: random boards with random settings, also with other buffer sizes. `moving`: pedals change places while a note sounds, without a
click and with a gap of a few milliseconds at most. `--cpu` measures the load of several orders. That the usual order has the sound of 10.0 is what the [fingerprint](#sound-fingerprint) checks.

## Robustness

```bash
./build/robustness_test files
```

```bash
./build/robustness_test settings
```

```bash
./build/robustness_test threads
```

```bash
./build/robustness_test realtime
```

Thousands of damaged WAV and preset files, random jumps of all controls at all sample rates and buffer sizes, settings and IRs that change from
three other threads while the engine plays, a window that reads the values of *Inside the Amp* meanwhile, and the rule that the audio thread never allocates memory. The random numbers are the same in every run.

## Projects of older versions

```bash
./build/state_test build/bin/bluesglow.clap tests/projects
```

Opens projects that were stored with every version from 5.1 on whose settings differ (5.1 to 13.0) and compares every value, saves and loads, feeds the plugin damaged projects, and checks that a host may end without closing the plugin file.
It also checks the tempo of the host and the IR file of a project (usable, damaged, missing).
For every release that adds or changes settings, store one more project and keep both files:

```bash
./build/state_test build/bin/bluesglow.clap --make tests/projects 13.0.0
```

## The Windows installer

```bash
tests/installer_test.sh dist/Bluesglow-<version>-Windows-Setup.exe [installer of an older version]
```

Installs under Wine into the standard folders and into others, updates, changes the folders (also from an older version, which did not write them down), tries folders that are none, and uninstalls: the plugins have to be
where they belong, never in two places, and the plugins of others stay. With an installer from when the plugin was called Bluesface (up to 13.0.0) it also checks that nothing of that one is left.
The page with the folders is not part of it: look at it by hand when it has changed.

## Plugin formats

```bash
./build/clap_host_test build/bin/bluesglow.clap in.wav out.wav 18=2 7=6
```

```bash
LV2_PATH=$PWD/build/bin ./build/lv2_host_test in.wav amp_model=2 volume=6
```

```bash
LV2_PATH=$PWD/build/bin ./build/lv2_host_test in.wav ir=/path/to/cabinet.wav cabinet=5
```

`in.wav` has to be a 16-bit mono WAV file (a DI recording, for example). The CLAP test takes parameters as `ID=value` (it prints the
IDs), the LV2 test as `symbol=value`; `ir=` loads an IR through the LV2 state interface, like opening a project.

```bash
LV2_PATH=$PWD/build/bin ./build/lv2_host_test --presets
```

Loads all presets as an LV2 host finds them (`cmake/lv2_presets.cpp` writes them while building): every control has to have the value of the factory
preset, and those of the player's own setup, INTERFACE above all, must not be in them.

## The window

```bash
./build/session_test
```

Everything the window does, without a window: [`plugin/Session.hpp`](../plugin/Session.hpp) with a host that writes down what it is told, and a clock that the test moves. Undo and redo of a knob, the wheel, a preset, an impulse
response, while automation changes other values; search and filter; own presets and favourites; A and B, also after opening the project again; INTERFACE at the first start, in a new and in an existing project; LEARN; AUTO with strong, weak, missing and clipping signals; the order of the pedals and the shelf.

```bash
python3 tests/gui_test.py build/clap_gui_test build/bin/bluesglow.clap
```

The window in a small host on an invisible screen (needs `xvfb` and `xdotool`). With `BLUESGLOW_GUI_LOG=<file>` the plugin writes down the name and place of everything that can be clicked, the box of every
text, and the values. So the test clicks by names and does not depend on the design. It checks:

- **every parameter has a control**, which reaches both of its ends with the mouse and comes back to its default with a double-click (the order of the pedals is changed by dragging them)
- **the pedalboard**: pedals are dragged to other places on the board and in the way of the signal, a click there only switches them, undo and **USUAL ORDER**, the order in the project, projects from before 11.0
- **the shelf**: pedals go to it and come back, by dragging, with a click and with the × of the pedal, also with a full board, where one takes the place of another. Presets bring only their own pedals, and those with a pin stay
- **Inside the Amp**: every amp shows all of its parts with values that fit, the small knobs turn those of the amp, two amps, and the way back
- **the wheel** over the amp and the cabinet in the way of the signal, with the name of what one gets, and as one step for undo
- **WITH ITS CABINET**: an amp brings its cabinet, both in one step for undo; no cabinet and an own impulse response stay; the next project remembers the switch
- **AUTO** sets INPUT to the right value, and says what is wrong when the signal is missing, too weak or clipping
- **the layout** of every page, amp, cabinet, drawer and dialog, with all values at their default, their lower and their upper end, and with long names: no text lies on another one or on a knob, none is cut off or too small, no picture is missing
- undo, redo, wheel, Shift, double-click, also while the window is busy; the same places at half and one and a half times the size
- the preset is stored with the project, A and B bring back every setting, and opening the window changes nothing in a project, except once in one from before 13.0, whose knobs go to the scales of today
- in a DAW the keyboard belongs to the DAW: the test types names while another window has the keyboard, and looks whether that window gets its keys back
- favourites, and INTERFACE, which a new project takes over and an existing one does not
- the card of the first start: it shows the way to INTERFACE, and never comes back after an answer

One or several names at the end run only these tests (`… bluesglow.clap typing two_amps`). With `clap_gui_test.exe` and the Windows version of the plugin the same tests run under Wine;
`packaging/build-release.sh` does so with some of them. The window of LV2 and VST3 is not part of it. Before a release it is checked by hand in
[Carla](https://kx.studio/Applications:Carla): star, name of a preset, INTERFACE in a new instance, and the same again after opening the project.

`./build/clap_gui_test build/bin/bluesglow.clap 10` opens the window for 10 seconds in the small host and then lists all changed
parameters. With a state file (`… 10 1 tone project.state`) the state is loaded before and saved at the end, like a project in a DAW.

## Deeper checks

```bash
sh tests/sanitize.sh address
```

```bash
sh tests/sanitize.sh thread
```

Build everything with the sanitizers of the compiler and run the tests: access to wrong memory and undefined behaviour, or data races between
threads. Takes a while; `quick` as a second word leaves out the two large test programs.

```bash
sh tests/coverage.sh
```

Shows for every file which part of its lines the tests reach, and lists the others in `build/coverage/coverage.txt`.
