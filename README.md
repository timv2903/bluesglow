# 🎸 Bluesglow

**Classic tube amps, calculated part by part.** Eight amps and twelve pedals as true circuit simulations, cabinets with two microphones, studio effects
and 135 presets in one guitar plugin for Linux and Windows.

![The window of Bluesglow, page AMP](docs/window-amp.jpg)

## The circuit makes the sound

There is no recording, no capture and no neural network of an amp in Bluesglow. Each amp is its circuit: the tubes, the output transformer, the power supply, the loudspeaker as a load, and
80 to 100 resistors, capacitors and coils between them, for six of the eight amps with the values from [the drawings of the originals](docs/amps.md#the-originals). While you play, Bluesglow
works out the voltages and currents in it 192,000 times a second (at 48 kHz). How the amp reacts to your playing is not programmed anywhere. It follows from the parts:

| What you feel | Where it comes from |
|---|---|
| **It gives in when you dig in, and comes back** | The power tubes pull the supply voltage down, and the supply takes a moment to recover: *sag* |
| **It cleans up when you turn the guitar down** | Each tube distorts only as much as the voltage at its grid makes it |
| **The knobs influence each other** | Volume and tone controls load each other, with [the pots of the originals](docs/amps.md#how-the-knobs-turn) |
| **Every amp breaks up in its own way** | In one the preamp gives in first, in another the phase inverter or the power tubes |
| **The loudspeaker answers** | Its impedance and the movement of its cone act back on the power amp |

### Look inside the running amp

One click on **INSIDE THE AMP** opens the circuit while you play: the wave, the voltage and the current in every tube, how far the supply falls, where the power goes, and in red what is overdriven at this moment. Click a
part to see its limits and what it acts on. Turn a knob where it sits in the circuit and watch what happens. These are the values that make the sound, not an animation.

[![Inside the Amp: the circuit of the Blackface '65 while it is played](docs/window-inside.jpg)](docs/manual.md#inside-the-amp)

### Checked against the real thing

| | |
|---|---|
| **Real amps and pedals** | A [Deluxe Reverb reissue](docs/real-devices.md#blackface-65) and the *Blackface '65* have the same frequency response within 0.15 dB, a [JTM45 reissue](docs/real-devices.md#brit-62) and the *Brit '62* within 1.1 dB over 79 settings of the knobs. Between a [Tube Screamer](docs/real-devices.md#pedals) and the *Green Screamer*, playing the same guitar, a difference of 0.2 % of the energy is left |
| **Data sheets** | The tubes follow [the published curves](docs/tubes.md) of the manufacturers |
| **A second simulator** | The pedals and the tube stages are compared with [ngspice](docs/pedals.md#checks), a circuit simulator that engineers use |
| **Openly documented** | [The amps](docs/amps.md) and [Bluesglow against the originals](docs/audit-originals.md) say which values are documented and which are assumed, because nobody has published them |

## What is in it

| Pedals | Cabinet and microphones | Presets |
|---|---|---|
| ![Page PEDALS](docs/window-pedals.jpg) | ![Page CABINET & MICS](docs/window-cabinet.jpg) | ![The preset browser](docs/window-presets.jpg) |

| | |
|---|---|
| **Eight amps** | [Blackface '65, Texas '64, Tweed '57, Gold ODS, Brit '62, Stack '70, Steel '79 and Carbon '06](docs/amps.md). Two of them can run in parallel (*Dual Amp*) |
| **Twelve pedals** | Wah, compressor, two fuzzes, three boosters, three overdrives, vibe and an analog echo before the amp, up to eight of them at once and [in any order](docs/manual.md#the-order-of-the-pedals): drag them where you want them. All of them are [circuits](docs/pedals.md) like the amps |
| **Cabinet** | Seven cabinets, from 4x10 to 1x15, with one or two microphones you can move freely, [calculated from the physics](docs/speaker.md) of the paper cone, or your own impulse responses up to 1 second. The [room around the amp](docs/room.md) in three sizes. *Speaker Drive*: the loudspeaker with limited travel, heating and reaction on the power amp |
| **Studio** | Noise gate with LEARN, tuner, EQ, delay, reverb, doubler, transpose |
| **Presets** | 135 presets, all at the same loudness, plus your own. Browser with search and filter by amp and style, favourites, A/B compare of two sounds, undo and redo |
| **Window** | Five pages from the guitar to the studio, with the way of the signal and all pedals at the top. Each amp has a front of its own, and its tubes glow with the current that the simulation calculates |
| **Latency** | 0 samples |
| **Formats** | CLAP, LV2 and VST®3 on Linux · CLAP and VST3 on Windows |

**CPU load:** a typical preset takes 20 to 32 % of one core at 48 kHz while you play (Tweed, Gold ODS and Brit the most), measured on a server core with 2.1 GHz (a
desktop processor like the Ryzen 5 3600 should need little more than half of that). With *all* effects, the tuner and an impulse
response of 0.5 s it is about 48 % (*HIGH* 67 %, *ECO* 26 %, *Dual Amp* 53 %). In silence the plugin sleeps (below 0.2 %).

## Download

Bluesglow is free. Ready-made packages for Linux and Windows are on the [Releases](https://github.com/timv2903/bluesglow/releases) page. The
[manual](docs/manual.md#installing-the-packages) explains how to install them, and why Windows shows a warning when you start the installer.

## Set the input level first

All presets are matched to a certain level of the guitar. There are two ways to get there, both on the page **GUITAR**. You only need one of them:

| | The simple way | The exact way |
|---|---|---|
| **What you get** | Sounds good with every interface | The amps get the true voltage of your guitar: a humbucker drives them harder than a single coil, as in reality |
| **Gain of your interface** | Any, as long as it does not clip | All the way down |
| **INTERFACE** | Leave it at *Not set* | The maximum input level of your interface in dBu |
| **INPUT** | Click **AUTO** and play as hard as you ever do for five seconds, or turn it by hand until your hardest strokes reach the zone **GOOD** | Leave it at 0 dB |

**Which value does INTERFACE need?** Look in the data sheet of your interface for the **maximum input level** of the **instrument input** ("Inst" or "Hi-Z", not mic or line)
at **minimum gain**. Example: Focusrite Scarlett 2i2 (4th Gen) = 12 dBu. If the value is given in dBV, add 2.2. If you cannot find it, take the simple way.

More about both ways is in the [manual](docs/manual.md#set-the-input-level-first).

## Build it yourself

```bash
sudo apt install build-essential cmake git libgl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libdbus-1-dev
```

```bash
git clone --recursive https://github.com/timv2903/bluesglow.git
```

```bash
cd bluesglow
```

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build -j$(nproc)
```

```bash
cmake --install build
```

This installs into `~/.clap`, `~/.lv2` and `~/.vst3` of your user. Then scan for plugins again in your DAW and look for
**Bluesglow**. In Reaper and Bitwig the CLAP version is the best choice.

## Documentation

| Page | What is in it |
|------|---------------|
| [Manual](docs/manual.md) | Installing the packages, plugin formats, using every part of the plugin, all parameters |
| [Amps](docs/amps.md) | The eight amps, the signal path, what they are built after, what is documented and what is assumed |
| [Loudspeakers and microphones](docs/speaker.md) | How the cabinets are calculated, what they are fitted to, what is assumed |
| [The room around the amp](docs/room.md) | How the three rooms are calculated, what was checked, what is simplified |
| [Tubes and output transformer](docs/tubes.md) | Which data sheets the tubes are fitted to, and how closely |
| [Pedals](docs/pedals.md) | The circuits of the pedals, with all values and the comparison with ngspice |
| [Presets](docs/presets.md) | All 135 presets with amp and idea |
| [Building](docs/building.md) | Building from source, the Windows version, release packages |
| [Testing](docs/testing.md) | The test programs and what they check |
| [Audit before 6.3](docs/audit-6.3.md) | Review of the whole code: findings by severity, what was checked |
| [Bluesglow against the originals](docs/audit-originals.md) | Every value of the amps compared with schematics and data sheets: what was wrong up to 8.1, and what 9.0 does about it |
| [Bluesglow against real devices](docs/real-devices.md) | Pedals and amps compared with recordings of real ones, what was corrected because of it |
| [Changelog](CHANGELOG.md) | What has changed from version to version |

## Project structure

```
bluesglow/
├── dsp/            sound: signal path, pedals, effects, presets (header-only, independent of the plugin framework)
│   └── circuit/    circuit simulation: netlist, DK solver, tube models, circuit blocks, amps
├── plugin/         plugin formats, what the window does, user presets
│   └── ui/         the window: pages, controls, tables of all amps, pedals and cabinets, pictures, fonts
├── tests/          test programs and small hosts for CLAP, LV2 and the window
├── tools/          making of the pictures
├── packaging/      release script, Linux install scripts, Windows installer
├── cmake/          toolchain for the Windows build
├── docs/           documentation
└── dpf/            DISTRHO Plugin Framework (git submodule)
```

## Questions, bugs, taking part

Something does not work, or an amp or a pedal does not behave like the real one? Open an [issue](https://github.com/timv2903/bluesglow/issues). If you want to change something yourself, read
[CONTRIBUTING.md](CONTRIBUTING.md) first. It is short.

## Privacy

Bluesglow does not connect to the internet, needs no account and collects nothing. It only writes [your own presets](docs/manual.md#your-own-presets) and a few settings to your computer.

## Made with AI

Bluesglow was developed with the help of AI. The idea, the decisions and the playing tests with a real guitar come from [timv2903](https://github.com/timv2903). The code, the pictures and the documentation were made with
Claude by Anthropic. How the result was checked is open to everyone: [the tests](docs/testing.md), [the comparison with real devices](docs/real-devices.md) and [what is documented and what is assumed](docs/audit-originals.md).

## Licence and trademarks

Bluesglow is free and open source under the [ISC licence](LICENSE): you may use, change and pass it on, also commercially, as long as
the copyright notice stays. As the licence says, there is no warranty. The plugins contain third-party software under similarly free licences (DPF, pugl, NanoVG, the fonts
Barlow Condensed and DejaVu Sans, CLAP, LV2 and others). All notices are in [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt) and in the
`LICENSE.txt` of every package.

Bluesglow is an independent project. It is not affiliated with, sponsored or endorsed by any manufacturer or musician. The amps, pedals and cabinets in it have names of their own. Where this documentation names
real devices, it only says which circuit a simulation is built after, what it was compared with, or what it works with. These names are trademarks of their respective owners, among them "Fender", "Deluxe Reverb",
"Twin Reverb", "Super Reverb", "Vibroverb" and "Bassman", "Marshall", "Super Lead", "Plexi", "JTM45" and "Bluesbreaker", "Ibanez" and "Tube Screamer", "Dumble", "Overdrive Special" and "Steel String Singer",
"Two-Rock", "Klon", "Fuzz Face", "Uni-Vibe", "Keeley" and "Katana", "Way Huge" and "Aqua-Puss", "Celestion", "Jensen", "JBL", "Shure", "TONE3000", "Focusrite" and "Scarlett", "Reaper" and "Windows".

The simulations were written for this project, and all pictures were drawn for it. No software, recordings, captures, impulse responses, photographs or logos of other products are contained. Recordings and captures of
real devices only served to measure: how close a simulation comes, and which values the springs and the loudspeakers have. Their authors are named where the results are: [amps and pedals](docs/real-devices.md#sources),
[loudspeakers](docs/speaker.md#sources), [spring reverb](docs/amps.md#the-spring-tank-what-is-calculated-what-is-assumed).

VST is a registered trademark of Steinberg Media Technologies GmbH.
