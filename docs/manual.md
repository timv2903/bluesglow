# Manual

- [Installing the packages](#installing-the-packages)
- [Which plugin format?](#which-plugin-format)
- [The window](#the-window)
- [Set the input level first](#set-the-input-level-first)
- [The amp and its circuit](#the-amp-and-its-circuit)
- [Noise gate](#noise-gate)
- [The order of the pedals](#the-order-of-the-pedals)
- [Mouse](#mouse)
- [Undo and redo](#undo-and-redo)
- [Presets](#presets)
- [When you come from Bluesface](#when-you-come-from-bluesface)
- [Your own presets](#your-own-presets)
- [Tuner](#tuner)
- [Cabinet and microphones](#cabinet-and-microphones)
- [Two microphones](#two-microphones)
- [Your own impulse responses](#your-own-impulse-responses)
- [Dual Amp, Transpose, echoes, Doubler, Guitar & Cable](#dual-amp-transpose-echoes-doubler-guitar--cable)
- [Low latency](#low-latency)
- [Parameters](#parameters)

## Installing the packages

The packages are made with [`packaging/build-release.sh`](building.md#windows-version-and-release-packages).

### Linux

1. Unpack `Bluesglow-<version>-Linux-x86_64.tar.gz`.
2. Open a terminal in the unpacked folder and run:

```bash
./install.sh
```

This installs for your user into `~/.clap`, `~/.lv2` and `~/.vst3` (no root rights needed). `./install.sh --system` installs for
all users into `/usr/lib/{clap,lv2,vst3}`. To uninstall: `./uninstall.sh` (your own presets stay, `--purge` deletes them too).

You need a 64-bit PC and glibc 2.38 or newer: Ubuntu/Kubuntu 24.04 or newer, Debian 13, Fedora 39+ or a current Arch/Manjaro.
`install.sh` checks this and names missing system libraries together with the command that installs them. On older systems
[build from source](building.md).

### Windows (10 and 11, 64 bit)

1. Double-click `Bluesglow-<version>-Windows-Setup.exe`. If Windows shows "Windows protected your PC" (the installer has no
   commercial signature): **More info → Run anyway**.
2. Choose CLAP and/or VST3.
3. Choose the folders. The installer suggests the standard ones, in which every DAW looks for plugins:
   `C:\Program Files\Common Files\CLAP` and `C:\Program Files\Common Files\VST3`. If you take others, add them to the plugin folders in the settings of
   your DAW. Some DAWs, such as Cubase, may find VST3 plugins only in the standard folder. The next version suggests your folders again, and if you change them, the plugin
   is removed from the old one.
4. To uninstall: *Settings → Apps → Bluesglow*.

Without the installer: unpack `Bluesglow-<version>-Windows-x64.zip` and copy the two plugins into these folders by hand
(instructions in `README.txt`).

### Then, in your DAW

Restart it and search for **Bluesglow**, in **Reaper** in the FX browser. If it is not there: *Options → Preferences → Plug-ins → CLAP* → **Re-scan**. Other
DAWs: scan for plugins again.

**After an update** always restart the DAW. While it is running it may go on using the old version, even after a re-scan, and even if another format (VST3 instead of CLAP) already shows the new one.

## Which plugin format?

| Format | Reaper | Ardour | Bitwig | Carla | Cubase / Studio One / Live / FL | Notes |
|--------|:------:|:------:|:------:|:-----:|:------:|-----------|
| **CLAP** | ✅ (from 6.71) | ✅ (from 8) | ✅ | ✅ | ⚠️ some | **Recommended for Reaper and Bitwig.** A modern open standard, sample-accurate automation |
| **LV2** (Linux only) | ✅ | ✅ | ❌ | ✅ | – | The native Linux standard. Best for Ardour, Carla and Qtractor |
| **VST3** | ✅ | ✅ | ✅ | ✅ | ✅ | For all other hosts |

## The window

At the top is what you need all the time: the preset, undo and redo, the two sounds **A** and **B**, **SAVE**, **TUNER**, the levels at the input and at the
output, and the settings (the gear).

Below it is the way of the signal, from the guitar on the left to the studio on the right. It shows what is switched on, and it is how you get around: a click on
one of the five parts opens its page, a click on a device switches it on or off, wherever you are. The pedals are there with their knobs as they are set, and you can
[drag them to another place](#the-order-of-the-pedals). At the cabinet you see its size, its back (open, closed or oval) and the microphone.
With the **mouse wheel** over the amp or the cabinet you go through all of them without leaving the page. The name stands below. It leaves out *Off*, and *User IR* until you have loaded one.

| Page | What is there |
|---|---|
| [**GUITAR**](window-guitar.jpg) | Input level with AUTO, INTERFACE with a short guide, noise gate, guitar and cable, transpose |
| [**PEDALS**](window-pedals.jpg) | The board with up to eight pedals in the order in which the signal goes through them, first the upper row, then the lower one. Drag them to change it. Below it the [shelf](#the-shelf) with the others, sorted by type |
| [**AMP**](window-amp.jpg) | The amp with its controls. At the bottom: the arrows to the next amp, [**ALL AMPS**](window-amps.jpg), [**INSIDE THE AMP**](#inside-the-amp), and three drawers: **SPRINGS**, **POWER & TUBES**, **DUAL AMP** |
| [**CABINET & MICS**](window-cabinet.jpg) | Cabinet, microphones, room. At the bottom: the arrows to the next cabinet, **ALL CABINETS**, **LOAD IR**, and the cloth in front of the speaker (only for the eye) |
| [**STUDIO**](window-studio.jpg) | Equalizer, doubler, delay and reverb behind the microphones |

**Blue letters** on an amp mark what the original does not have: a *Blackface* has no master volume and a *Tweed* no reverb, but here they do. Everything else has the name it has on the original.
So the first knob is called VOLUME on some amps and GAIN on others; it is the same parameter.

**The tubes glow** as the simulation runs: the heaters are always orange, and the blue light in the power tubes grows with the current that the circuit calculates at this moment. It shines through the cloth of the
amp, and you see the tubes themselves in **POWER & TUBES**. In the settings you can choose **OFF**, **SUBTLE** or **STRONG**.

**Settings** (the gear): glow of the tubes, quality, size of the window and [INTERFACE](#the-exact-way-interface). Glow and size apply to all projects from then on.

## Set the input level first

This matters more than any other setting. In a new project a card on the page **AMP** points at the exact way below, until you have set **INTERFACE** once in any project, or have clicked **NO, THANKS**.
Both ways are fine: the simple one sounds good with every interface, the exact one responds like your guitar on the real amp.

1. Plug in the guitar and strike the strings as hard as you ever will.
2. Open the page **GUITAR** and turn **INPUT** until the mark in the bar stands in the zone **GOOD** on hard strokes. It stays at your loudest note for three seconds. A hint is shown above it
   ("Input low: raise INPUT" / "Input level good" / "Input hot: lower INPUT"). The same knob is at the top right on every page.
3. Done. All presets are matched to this level. Humbuckers usually need less, weak single coils more input.

### AUTO: let the plugin set INPUT

Instead of steps 1 and 2 you can click **AUTO** on the page **GUITAR** and play as hard as you ever do for about five seconds, chords and single notes, with the volume of the guitar all the way up. It starts to listen at the first note. INPUT is then set so
that your hardest strokes lie in the middle of the zone **GOOD**. It is set only once: while you play, nothing moves on its own.

| It says | What to do |
|---|---|
| *The interface clips* | The level is too high before it reaches the plugin. Turn the gain of the interface down, then click **AUTO** again |
| *Too quiet* | Turn the gain of the interface up, then click **AUTO** again |
| *Nothing heard* | Check the cable, the volume of the guitar and the input of the track |

A second click (**STOP**) cancels, and undo brings back the old value. Click **AUTO** again when you change the guitar or the gain of the interface. With **INTERFACE** set there is no AUTO: then INPUT belongs at 0.

### The exact way: INTERFACE

A real amp gets a certain voltage from the guitar, and how it responds depends on that. The plugin can work with this true voltage if
it knows your audio interface:

1. Look up the **maximum input level of the instrument input** in the data sheet of your interface, in dBu, at minimum gain. Example:
   Focusrite Scarlett 2i2 (4th Gen) = 12 dBu. The instrument input is often called "Inst" or "Hi-Z"; the values for mic and line are different ones and do not fit here.
   If the value is given in dBV, add 2.2. If you cannot find it, or if it is below 0 dBu, stay with the simple way.
2. Set **INTERFACE** (page **GUITAR** or settings) to this value. The setting is part of the project; presets do not change it. A new project takes over the
   value you set last, as soon as you open the window of the plugin there ("INTERFACE 12.0 dBu, as last time"). Projects in which you have already set something keep theirs.
3. Turn the gain of the interface for the guitar **all the way down** and switch off any automatic gain. The level looks low in the DAW: that is right.
4. Leave **INPUT** at 0 dB.

The display then shows the real voltage of your guitar. Single coils reach about 0.1 to 0.5 V on hard strokes, hot humbuckers 1 V and more.
A strong guitar now drives the amp harder than a weak one, as in reality. If a preset has too much or too little gain that way, use its
gain knob, not INPUT.

INTERFACE at 0 (*not set*) is the simple way described above and the behaviour of all versions before 7.0.

Two things to know once INTERFACE is set:

- **Load the preset again.** On hard strokes a real guitar gives the amps more level than the simple way does. A driven amp hardly gets louder from that, a
  clean one does, so the clean presets lower their **OUTPUT** by 2 to 8 dB when they are loaded with INTERFACE set.
- **LEARN the noise gate again** after changing the gain of the interface, because its threshold belongs to the old level.

## The amp and its circuit

Gain, tone stack, master and presence are the real parts of each circuit (pots, capacitors, resistors), and the pots [open as those of the originals](amps.md#how-the-knobs-turn): on most amps
VOLUME and BASS do very little up to 1.5 and are only open to a tenth in the middle, while TREBLE of *Tweed* and *Brit* goes evenly. The drawer **POWER & TUBES** at the bottom
of the page holds the power supply and the tubes: **RECTIFIER** (*STOCK* is the one of the original), **VARIAC**, **BIAS** and **TUBE AGE**. On slow
computers the quality **ECO** helps (settings). The amps themselves are described [on their own page](amps.md).

**ALL AMPS** shows all eight at once. With the switch **WITH ITS CABINET** below them, an amp brings the cabinet of its original: *Texas '64* the 1x15, *Stack '70* the closed 4x12 and so on, also with the arrows and the
mouse wheel. The switch is off at first, so that you can compare amps in front of the same cabinet, and Bluesglow remembers it. With your own impulse response or *Off* the cabinet stays as it is.

*Stack '70* has two volumes that work at the same time: **VOLUME I** for the bright channel, **VOLUME II** for the full one ([more](amps.md#stack-70-two-channels-at-once)).

## Inside the Amp

**INSIDE THE AMP** at the bottom of the page **AMP** opens the running amp with all of its parts, laid out along the way of the signal: input and preamp tubes, phase inverter, power tubes, transformer, loudspeaker, and below them the power supply that
feeds them all. You do not need any of it to get a good sound. It is there for everyone who wants to see why the amp does what it does.

[![Inside the Amp](window-inside.jpg)](window-inside.jpg)

- **Every number is alive**: voltages, currents and power are read off the running simulation. Reading them does not change the sound
- **NEW VALUES PER SECOND** at the top sets how often the numbers change: 1, 2, 5 or 30. Two is the usual choice, about what a multimeter does. A number stands for everything since the one before: the mean, and for *p-p* and *up to* the highest and lowest value, so that no hard
  stroke gets lost. The waves, the light of the tubes and the bars always move smoothly. Bluesglow remembers the choice
- **Red** means overdriven: here the signal is cut. The line at the top says which stages are at it. Turn GAIN up slowly and see which one is the first; it is a different one in every amp
- **Click a part** to see on the right what it does, its values, the wave in front of it and behind it, and what the data sheet allows
- **From** and **to** in this list say what acts on the part and what it acts on. A click goes there. So one can follow, for example, how the power tubes pull the supply down, and how that takes gain away from the preamp
- **The small knobs** in the picture are those of the amp, at the places where they sit in the circuit. They can be turned there

Things to try:

| Do this | Watch this |
|---|---|
| Play one hard chord and let it ring | The voltage of the supply falls and comes back: *sag*. With **RECTIFIER** at SILICON it hardly moves |
| Turn **BIAS** up and down, without playing | The current at rest and the heat of the power tubes, against the limit of the data sheet |
| **VARIAC** down to 0 | All voltages fall, and everything overdrives earlier: the "brown" sound |
| Two amps side by side with **DUAL AMP** | Which stage gives in first in one, and which in the other. **A** and **B** choose the amp you look at |
| Turn **PRESENCE** | Less of the highs comes back in the feedback |

With some hosts that run the window in a process of its own the page stays without values, and says so.

## When you come from Bluesface

Up to 13.0.0 this plugin was called Bluesface. Only the name has changed, the sound is the same:

- **Projects** open as before. For the DAW it is the same plugin, in all formats
- **Your own presets, favourites and settings** are copied when the window opens for the first time. The old folder (`Bluesface`, next to the [new one](#your-own-presets)) stays as it was. You can delete it
- **The installers** remove the old plugin. If you installed it by hand, delete `bluesface.clap`, `bluesface.lv2` and `bluesface.vst3` yourself, or the DAW finds it twice
- **New names**: the pedal *Golden Horse* is now the *Golden Blend*, and the presets *Bluesface Default*, *Brown Sugar Breakup*, *Horse Push*, *Modern Blues - Gravity Groove* and *Blues Rock - Gold Horse Lead* are called
  *Bluesglow Default*, *Warm Brit Breakup*, *Golden Push*, *Modern Blues - Half-Time Groove* and *Blues Rock - Pushed Gold Lead*. Projects and favourites find them under their old names, too

## Projects from 12.x and older

In 13.0 [the knobs turn as those of the originals](amps.md#how-the-knobs-turn), and three pedals are built anew. Older projects and your own presets are converted: **when the window opens for the first time, the knobs go to where they mean the
same as before**, and the line at the bottom says so. Nothing has to be done for that, and the sound stays very close. What to know:

- **Automation** of knobs that turn differently now writes the old numbers into the new scales, once the window has been open. This concerns GAIN, the tone controls, MASTER, REVERB, tremolo, MIX and REPEATS of the echo and the knob of Pure Boost. Adjust it, or leave the window closed:
  then the project plays on the old scales
- **Green Screamer in the BB voice** is now the [*Velvet Breaker*](#pedals), a pedal of its own, in the same place and with the same settings. An automation of the Green Screamer does not reach it
- **Pure Boost** is a [real circuit](pedals.md#pure-boost) now and [has a volume pot](#pedals): fully down is silence. The level of older projects is kept. Pushed hard it is a little warmer than before
- **Bucket Echo** is a [real circuit](pedals.md#bucket-echo), too: rounder echoes, with more mids. **REPEATS** is converted so that the echoes die away as fast as before, up to 4.3. From about 4.5 on the echo of today feeds itself
- **Presets bring only the pedals they use** ([more](#the-shelf)). In a project the board stays as it is

What 5 on the old knobs is now:

| | Blackface | Tweed | Gold | Brit | Steel | Carbon | Texas | Stack |
|---|---|---|---|---|---|---|---|---|
| GAIN | 3.0 | 5.8 | 5.0 | 5.9 | 5.3 | 5.3 | 4.6 | 5.3 |
| TREBLE | 4.6 | 2.7 | 5.0 | 2.7 | 6.3 | 5.2 | 4.6 | 4.6 |
| MIDDLE | 2.8 | 3.2 | 5.4 | 3.2 | 3.2 | 3.2 | 5.0 | 5.0 |
| BASS | 5.4 | 5.4 | 5.4 | 5.4 | 5.4 | 5.4 | 5.4 | 4.4 |
| MASTER | 5.0 | 5.0 | 5.7 | 5.0 | 5.7 | 5.7 | 5.0 | 5.0 |

REVERB: 3 is now 1.8, 5 stays 5, 7 is 9.8. Tremolo: SPEED 5 is 3.7, INTENSITY 5 is 7.

## Projects from 11.0 and older

12.0 brought two amps and two pedals, which stand on the [shelf](#the-shelf). Two things to know:

- **VST3 only**: if you have automated one of the lists *Amp Model*, *Amp B Model* or *Cabinet*, set the automation again. The lists have more entries, and VST3 hosts store such a list as a fraction of its length. Projects
  without such an automation, and CLAP and LV2, are not affected
- **If you have automated a *Pedal Order …***: 16 used to be the last place, now it means the shelf. Use 15 instead. Whoever moves the pedals with the mouse has nothing to do

## Projects from 9.1 and older

In 9.2 the spring reverb and three cabinets follow measurements of real ones. Older projects open with them and are about as loud as before. What to know:

- **1x12 Open Back**: more mids, less of the hard range around 2.5 kHz, more air at the very top, a little less bass. **4x10 Tweed**: more mids and clearly more bite. If a project is too bright now, turn **POSITION** up
  (towards the edge of the cone) or use the ribbon microphone. **4x12 Closed**: a little softer around 2.5 kHz ([in numbers](speaker.md#against-real-cabinets))
- **All cabinets**: microphones that stand between two of the places the plugin calculates have a little more treble than before, above all at DISTANCE 2 and more
- **Spring reverb**: a shorter drip and more of a wash, it rings about half a second shorter. **2 LONG** is more open, **3 LONG** and **3 SHORT** are darker ([in numbers](amps.md#the-spring-tank-what-is-calculated-what-is-assumed))

## Projects from 9.0 and older

9.1 corrects what differed from real devices ([the comparison](real-devices.md)). Three things to know:

- **Green Screamer, BB voice** (now the *Velvet Breaker*): it is warmer, as the original is. If a project with it sounds too dark, turn **TONE** up: 10 is about what 5 was before
- **Brit '62 with BRIGHT on**: a little warmer as long as GAIN is below 10. *Blackface*, *Steel* and *Carbon* differ slightly in the treble, by up to 2 dB in single bands
- **VST3 only**: if you have automated the list *Cabinet*, set the automation again. The list has one more entry, and VST3 hosts store such a list as a fraction of its length

## Projects from 8.1 and older

In 9.0 *Blackface*, *Tweed*, *Gold ODS* and *Brit* are built after the schematics of the originals ([what is behind it](audit-originals.md)), and all six amps drive a loudspeaker that behaves like a
measured one. Older projects open with these amps, too. Two things to know:

- **GAIN has another scale.** The originals have less gain, so the knob has to be turned further for the same sound. Projects and your own presets are converted [as above](#projects-from-12x-and-older)
- **The sound is a little different.** More presence above 1 kHz, tighter lows, and at full gain more open, because the originals cannot distort as much as the amps of 8.1. If you miss something there, use *Pure Boost*
  or another drive pedal in front, as with the real amps. The springs are softer behind much gain, because no overdriven power amp pulls them up any more: turn REVERB up by 1 or 2 if you miss them

## Projects from 8.0 and older

8.1 calculates compressor, wah and vibe as circuits ([how](pedals.md)). Amps, cabinets and the other pedals sound as before, and **ROOM** is at 0. If a project uses one of
the three:

- **Studio Comp**: loud notes are held down more, quiet ones less, and the whole is about as loud as before. SUSTAIN 5 takes away about 4 dB on normal strokes and 9 dB on hard ones
- **Blues Wah**: the peak is some 6 dB louder and the bass below it leaner. **PEDAL** 5 lies at 810 instead of 980 Hz: turn it up by about 1 to get the old voice
- **Liquid Vibe**: the movement is less even, with a short bright and a long dark part, and a loud pedal in front of it makes it distort

## Projects from 7.0 and older

8.0 calculates the loudspeakers and microphones ([how](speaker.md)) and the drive pedals ([how](pedals.md)). Older projects open with them, with
**BODY** at 10, so that the bass is as full as before. Still, every amp sounds a little different, above all between 1 and 8 kHz, where a real
cone has many more peaks and dips than the filters of 7.0.

If a project uses the *Green Screamer* or the *Golden Blend*, turn **TONE** or **TREBLE** up from 5 to 7–7.5 to get the old brightness, and if it uses the
*Round Fuzz*, check its **VOLUME**.

## Projects from 6.3 and older

7.0 has new tubes and output transformers in all amps ([what is behind it](tubes.md)). Older projects open with them and are as loud as before,
but sound a little different:

| Amp | Compared with 6.3 |
|---|---|
| Blackface | The power amp stays clean a little longer and delivers about 20 % more power, slightly less second harmonic |
| Tweed | Warmer: clearly more second harmonic while clean and at the edge of breakup |
| Gold ODS | More headroom in the power amp, a little more third harmonic at the edge |
| Brit | Cleaner before it breaks up, more second harmonic when overdriven |
| Steel | Clean tones have about half the distortion |

The [spring reverb](#spring-reverb-send-reverb-and-springs) is new as well: as loud as before, but with the drip of real springs, and it rings
longer. If that is too much, choose **3 SHORT** or turn REVERB down a little.

## Spring reverb: SEND, REVERB and SPRINGS

In a real amp a small tube amplifier drives the springs, and a second control brings their sound back into the amp:

- **SEND** sits in front of the springs: how hard they are driven. Low, the reverb is soft and clean. High, the driver tube distorts and the
  reverb gets denser, rougher and splashier. 5 is the fixed level of the versions before 7.0.
- **REVERB** sits behind them: how loud you hear the springs next to the dry guitar. It does not change their character.

If either is at 0, there is no reverb. SEND also makes it louder, so set the character with SEND first, then the amount with REVERB. For a
deep surf reverb: SEND 8, REVERB 3. For a light, clean one: SEND 3, REVERB 6. REVERB is a linear pot, as in the originals, so with SEND in the middle 2 to 3 is already plenty.

The drawer **SPRINGS** at the bottom of the amp page chooses the tank. On *Steel '79* and *Carbon '06* the two knobs are called **SEND** and **RETURN**, as on the originals.

| | |
|---|---|
| **2 LONG** | Two long springs, as in the classic American combos: clear single echoes, a short drip that soon turns into a wash, rings for a good two seconds |
| **3 LONG** | Three long springs: denser, smoother and darker, about the same length |
| **3 SHORT** | Three springs in a tank of half the length, as in smaller amps: tighter, closer to the guitar, rings a little shorter |

The three are equally loud. How the springs are simulated: [The spring tank](amps.md#the-spring-tank-what-is-calculated-what-is-assumed).

## Carbon '06: MID, DEEP and CONTOUR

- **BRIGHT**, **MID** and **DEEP** are the three switches of this amp. BRIGHT raises the treble (only while GAIN is not turned up fully), MID the
  range around 700 Hz by about 3 dB, DEEP lows and low mids by up to 2 dB. While the *Carbon '06* is amp B, MID and DEEP are in the drawer **DUAL AMP**.
- **PRESENCE** becomes **CONTOUR** on this amp. It takes treble off behind the preamp: 5 is neutral, 0 dark, 10 a little more open.

## Speaker Drive

**SPEAKER DRIVE** (page **CABINET & MICS**) makes the loudspeaker a moving part instead of a fixed filter:

- The cone has only a few millimetres of travel. Loud low notes reach its limit, get thicker overtones and stop getting louder.
- The voice coil gets warm within seconds and then takes less power, so long loud passages compress a little.
- Both act back on the power amp, which sees the speaker as its load.

| Setting | Effect |
|---|---|
| 0 | Off: exactly the sound of the versions before 7.0 |
| 5 | The real speaker, fitted to published measurements. Subtle: you notice it on low notes of a loud amp, hardly in clean chords |
| 10 | Three times the travel, as if a much too small speaker had to take the power. Clearly audible |

It also works with your own impulse response, which contains only the linear part of a speaker. The loudness stays about the same up to 5; at
10 loud sounds get 1 to 3 dB softer.

## Compare two sounds (A/B)

The buttons **A** and **B** next to the preset name hold two complete sounds. Click **B**: it starts as a copy of A. Change it as you like or load
another preset, then switch back and forth. **COPY** copies the sound that is playing into the other slot. Both slots are
stored with the project. Input, interface, noise gate, quality and tuner are the same for both.

## Noise gate

On the page **GUITAR**; the lamp **GATE** in the way of the signal switches it on and off. The quickest way is **LEARN**:

1. Set the input level first (see above) and turn up the volume of the guitar.
2. Mute the strings with your hand, click **LEARN** and keep still for about three seconds.
3. "Threshold set": the threshold is now 9 dB above the measured noise. "Too loud, mute the strings" means that something could still
   be heard; try again. A second click cancels.

You can then change **THRESHOLD** by hand; fully left is off. If the gate cuts off soft notes, turn it back a little. Learn again
after changing **INPUT** or the guitar.

**RELEASE** is the fade-out time: 50–100 ms for tight riffs, 200 ms as a standard, 500 ms and more for long notes. If the power amp
is deep in saturation, the fade-out takes a little longer.

The bar below shows the measured noise, how loud you are playing, and the threshold as a line. A green noise lies safely
below the threshold. The green lamp is on while the gate is open. The gate always listens to the signal of the guitar, before all
pedals.

## When open strings begin to whistle

A note dies away, comes back on its own and ends as a whistle after a few seconds; with a hand on the strings it is gone: that is feedback, as in front of a real amp. The sound of the loudspeakers moves the open strings, the pickup hears that, and the amp makes it
louder again. It takes a lot of gain, loudspeakers that are loud or close, or both. It does not happen with headphones, and the plugin cannot do it on its own.

- Damp the strings you do not play, or turn the guitar and yourself a little away from the loudspeakers
- Less gain for soft signals: **GAIN** of the amp, then **OUTPUT**, **LEVEL** and **TREBLE** or **TONE** of the pedal in front of it, then **BRIGHT**. A lead sound that is saturated already hardly changes by that
- The noise gate does not help while the strings are ringing

The factory presets keep a distance to it: none has more gain for soft signals than the most sensitive settings of a real amp of this kind with a pedal in front ([figures](real-devices.md#gold-ods)).

## Mouse

| Action | Effect |
|--------|---------|
| Drag a knob or fader up/down | Change the value (**Shift** for fine steps). Its name and value appear next to it |
| Mouse wheel | Change the value (**Shift** for fine steps); on amp and cabinet, in the way of the signal and at the bottom: the next one; in a list: scroll |
| Double-click | Reset the control to its default |
| Click a footswitch, lamp or switch | On/off |
| Drag a pedal | Move it to [another place](#the-order-of-the-pedals), on its page or in the way of the signal; to the [shelf](#the-shelf) or from it |
| Click a pedal on the shelf | It goes onto the board, to its usual place, and is switched on |
| Click the pin / the × of a pedal | It stays on the board with every preset / it goes to the shelf |
| Click a pedal in the way of the signal | On/off |
| Drag a microphone in front of the speaker | up/down = position (centre ↔ edge), left/right = distance |
| Drag on the plate of the wah | **PEDAL** |
| Click the preset name | [Browser](#presets) with all presets; the arrows go to the previous/next one |
| Click the star next to the name or in the browser | Mark a preset as a [favourite](#favourites), or no longer |
| **A** / **B** | Switch between two sounds ([more](#compare-two-sounds-ab)); **COPY** copies |
| **SAVE** | Save the current sound as your own preset (type a name, **Enter** = save, **Esc** = cancel) |
| **TUNER** | Tuner on/off |
| Drag the corner of the window | Scale the window, from half to more than double its size (or choose a size in the settings, which is then kept for all projects) |

A `*` behind the preset name shows that you have changed something.

## Undo and redo

The two bent arrows next to the preset name take back what you did in the window and do it again, up to 200 steps: a turned knob, a switch, a preset, another amp, a loaded impulse response. What the
automation of the DAW did in the meantime stays as it is. **A** and **B** have steps of their own. Input, tuner, quality and the glow of the tubes are not part of the sound, but turning **INPUT**, **INTERFACE** or the noise
gate can be taken back, too. The steps are gone when the window is closed.

## Presets

A click on the preset name opens [the browser](window-presets.jpg). On the left you choose what is shown: all, favourites, factory presets or your own ones (**Mine**), one amp, one style. The field at the top searches in names, amps and styles, with the
words in any order: "brit lead" finds all lead sounds with the *Brit '62*. One click on a preset plays it, and the browser stays open; a double-click takes it and closes the browser. While you type in the field,
the arrow keys ↑ and ↓ go through what was found.

The two arrows next to the name step through what the browser shows, for example the clean sounds of one amp.

### Favourites

Click the star next to the preset name, or the one of any preset in the browser. **Favourites** in the browser shows all of them, factory presets and your own, in the order in which you marked them. The two arrows then
step only through your favourites, for example the sounds for a gig, until you choose **All** again. Favourites are there in all projects.

Choose presets in the window of the plugin. The preset list that some DAWs offer themselves is of limited use: with LV2, some presets are louder than in the window while INTERFACE
is set, with VST3 it can move the knobs without changing the sound.

## Your own presets

Your own presets are small text files (`*.bfpreset`) in:

| System | Folder |
|--------|--------|
| Linux | `~/.config/Bluesglow/presets/` |
| Windows | `%APPDATA%\Bluesglow\presets\` (enter it in the address bar of the Explorer) |

You can back them up, copy and share them; the same file works on Linux and Windows. The same name overwrites. A preset holds the
whole sound including the path of your own IR, but not the settings of your setup (input, interface, noise gate, quality, tuner).

To delete one, choose **Mine** in the browser and click **DELETE** next to it, then a second time on **SURE?**.

The favourites, the pins of the pedals, the last value of INTERFACE, the switch WITH ITS CABINET, the glow of the tubes and the size of the window are in the file `settings.txt` one folder further up.

## Tuner

Click **TUNER** and play a string: the display shows the note, the octave and the deviation in cents. Green = in tune (±3 cents).
The output is muted while you tune; **MUTE WHILE TUNING** switches this off.

## Cabinet and microphones

How the cone of the speaker vibrates and what the microphone hears is calculated ([how](speaker.md)). So the place of the microphone acts as
on a real cabinet:

- **POSITION** 0 is the centre of the dust cap: most bite and presence. Towards the edge the sound gets darker and rounder.
- **DISTANCE** 0 is 2 cm in front of the baffle. There the bass is strongest (proximity effect), most of all with *Ribbon*. Further away the
  sound gets leaner and more even, and the room joins in. 10 is 60 cm.
- *1x12 Open Back* and *4x10 Tweed* have American speakers, as the *Blackface '65* and the *Tweed '57* came with: clear and open the one, with more bite the other. Both have less bass than the
  rest.
- *1x12 Closed* pushes most between 125 and 200 Hz, *2x12 Open Back* and *2x12 Oval Back* reach lower and more evenly.
  *4x12 Closed* has four British 25 W speakers: a firm push between 100 and 200 Hz and rounder highs. It belongs to the *Brit '62* and the *Stack '70*.
- *1x15 Open Back* has one big American speaker with an aluminium dome: deep, round lows without a hump and a bell-like top. It belongs to the *Texas '64*.
- **BODY** sets how full the bass of the cabinet is: 10 is full, as in 7.0, towards 0 it gets lean and open (6 dB less on the low E string, nothing
  above about 500 Hz). All presets start at 10. It does nothing while your own impulse response or *Off* is chosen.

## The room

**ROOM** adds two more microphones, a stereo pair a few metres in front of the cabinet, and with them the room the amp stands in
([how it is calculated](room.md)). **S**, **M** and **L** are a small recording room, a studio and a large live room.

- 0 is off. **1 to 3** you hardly hear as a room, but the amp gets depth and air, as if you were standing in front of it. **4 to 6** is an audible room, from 7 on it is as
  much in the foreground as the microphones at the speaker.
- Good starting points: S at 3–5 for dry funk and clean sounds that should stay close, M at 3–4 for blues and crunch, L at 3–5 for leads and single notes.
- It is not a replacement for the studio reverb, but goes well in front of it. If a preset has both, turn the reverb down a little.
- The loudness stays the same, also in stereo. The microphones at the speaker keep their place in the middle.

## Two microphones

The studio classic: a dynamic microphone for bite and presence, a ribbon for warmth and body. In Bluesglow: switch on microphone **2**
(blue) and choose **RIBBON**. Then blend between present and round with the two **LEVEL** knobs.

- In a studio, two microphones at different distances partly cancel each other, because the sound reaches them at different
  times. Here they are always aligned, as after moving the tracks into place in the DAW. What remains are the small differences of two real microphones at two places of the cone.
- The overall loudness stays about the same however you blend them, so you hear the tone and not just "louder".
- **PAN** to the left and right gives a wide stereo image that still works in mono.
- With your own impulse response the microphone section is off, because the response already contains the microphone.

## Your own impulse responses

**LOAD IR** (page **CABINET & MICS**) loads any cabinet IR in WAV format (16/24/32 bit, float, any sample rate, mono or stereo; of stereo files the
left channel is used). The IR is converted to the sample rate of the project, silence at its start is removed and its level is
matched to the built-in cabinets, so nothing jumps when you switch. Length: up to 1 second (longer IRs are faded out). The
convolution has no latency. The microphone section has no effect on your own IR; the room part of *Distance* stays, and **ROOM** works as well.

## Dual Amp, Transpose, echoes, Doubler, Guitar & Cable

- **Dual Amp** (drawer at the bottom of the amp page): switch it on, then choose amp B with the arrows below its picture. **A / B** blends the two, **SPREAD** distributes
  them in stereo. The tone controls (treble, middle, bass, master, presence, sag, variac …) apply to both amps, and so does VOLUME II if one of them is a *Stack '70*; separate are
  **GAIN B** and the volumes **LEVEL A** and **LEVEL B**. Amp B is computed on a second CPU core, but the total load is still
  higher. On slower computers choose **ECO** or a buffer of 128 samples. The latency stays at 0.
- **Transpose** (page **GUITAR**): **SHIFT** in semitones, **MIX** 10 = only the shifted signal. Good for drop tunings
  (−1 / −2), as a capo (+2 … +5) or for an added octave (+12, MIX 5). The shifted signal is delayed by 9–15 ms on average, the
  original signal is not.
- **Bucket Echo** (usually the last pedal) or **Delay** (rack)? The Bucket Echo sits before the amp: with an overdriven amp the echoes distort
  too, melt into the tone and step back while you play. The delay in the rack comes after amp and cabinet, stays clear and stereo
  and can follow the tempo. For slapback: **TIME** 100–140 ms, **REPEATS** 0–2, **MIX** 4–6. **Careful with REPEATS above 4.5:** the Bucket Echo then feeds itself and gets louder by
  itself, as the real ones do. The noise of real bucket-brigade chips is left out on purpose.
- **Doubler** (page **STUDIO**): makes two tracks out of one, left and right. The second comes **TIME** milliseconds
  later and drifts a little, as if played a second time; 15–25 ms is a good range. With **Dual Amp** on, amp B is delayed instead:
  two different amps come closest to two real takes. **SPREAD** then sets the width.
- **Guitar & Cable** (page **GUITAR**): pickup, cable and input form a resonance (single coil with 2 m of cable around
  5.6 kHz, with 10 m around 3 kHz). Your DI signal already contains the pickup (interface with 1 MΩ, short cable), so the model only
  computes the difference: at **CABLE** 2 m and **VOLUME** 10 the signal is unchanged. A longer cable makes the tone darker,
  turning **VOLUME** down takes away level and treble. If the **fuzz** comes first, turn down here instead of at the real guitar: then it
  cleans up as it should (see below).

## The order of the pedals

Take a pedal with the mouse, away from its controls, and drag it where you want it: on the page **PEDALS**, or its small picture in the way of the signal at the top, on any page. The others make room, and the sound follows as soon as you let go. **USUAL ORDER**
below the board brings back the order from the beginning. The order belongs to the sound: projects, your own presets, **A** and **B** keep it, and undo takes a move back. The factory presets have the usual order, except for two leads with the boost behind the overdrive.

The usual order works for nearly everything: treble booster, radio boost, wah, comp, boost, fuzz, octave fuzz, screamer, breaker, golden blend, vibe, echo. In projects from before 11.0 the boost stands where its switch PRE / POST had it. Some others worth trying:

| Order | What you hear |
|---|---|
| **Boost** behind the overdrives | A solo boost: louder, and it pushes the amp. In front of them it gives more distortion and sustain, but hardly more volume |
| **Boost** first, in front of the wah | Always on with **BOOST** at 1 to 3, it makes everything behind it a little stronger and fuller |
| **Fuzz** first, in front of the wah | The fuzz cleans up with the volume of the guitar, and the wah goes through a sound full of overtones: a wide, vocal sweep |
| **Velvet Breaker** in front of the screamer | The soft one gives the body, the screamer behind it the mids and the push. The other way round the screamer drives the breaker, which is denser |
| **Octave Fuzz** in front of the round fuzz | The octave goes into the thick fuzz and gets longer and fuller. Behind it there is hardly any octave left: it needs a rounded wave to double, not one that is already cut square |
| **Vibe** in front of the fuzz or the overdrives | A soft, chewy movement inside the distortion, as in the late sixties. Behind them the throb is clearer and deeper |
| **Comp** behind the overdrives | Long, even sustain, but the noise comes up as well |
| **London Treble** behind another pedal | It no longer loads the pickup: more than 10 dB more at 5 kHz, sharp and thin. So it belongs first |
| **Radio Boost** last, with **OUTPUT** low | The limiter holds everything in front of it together: denser, hardly louder |
| **Echo** in front of the overdrives | The echoes distort along with the notes and melt into them. Behind them they stay clean and separate |

A pedal that is off does not count: it is out of the way as if it were not there. The order can also be automated: the parameters *Pedal Order …* hold the place of each pedal, 1 to 8 (0 for the boost: where *Pure Boost Position* puts it, Pre in front of the drive pedals, Post behind them). Only what is lower and what is higher counts: numbers up to 15 may be left out, and when two pedals have the same one, the usual order decides between them. 16 is the shelf.

### The shelf

There are twelve pedals, and the board has room for eight. The others stand on the shelf at the bottom of the page, sorted by type: wah and compressor, boost, drive, fuzz, modulation and echo.

- **From the shelf onto the board**: click the pedal, and it goes to its usual place and is switched on. Or drag it to a place of your choice. If the board is full, a click puts one away that is off; dragged onto another pedal, it takes its place
- **From the board to the shelf**: the **×** at its upper right corner, or drag it down there. The way of the signal at the top only shows what is on the board, and up to four pedals stand in a single row
- A pedal on the shelf is silent and costs no computing time. It keeps its settings, and comes back with them

**A preset brings only the pedals it uses.** So the board and the way of the signal show what makes this sound, and nothing else. If you always want some pedals at hand, your own boost for example, click the **pin** at the upper left corner of the pedal:
it stays on the board with every preset, switched off where the preset does not use it. Pins count for all projects. *Bluesglow Default* brings the classic board with all eight.

What stands on the board belongs to the sound, like the order: presets, projects, **A** and **B** keep it, and undo takes a change back.

## Pedals

All twelve pedals are circuits ([parts and checks](pedals.md)) and react like the real ones:

- **Round Fuzz** wants to be the first pedal behind the guitar. If no pedal in front of it is on, and transpose is off, pickup, volume pot and cable are a part of its
  circuit: those of *Guitar & Cable*, or a single coil with 2 m of cable while that is off. Set **FUZZ** to 6–8 and turn **VOLUME** in *Guitar & Cable*
  down to 5–7: the fuzz gets clean and glassy and only a little quieter. With FUZZ at 10 it stays dirty. **BIAS** below 3 cuts off the notes while they fade.
- **Green Screamer**: as a boost in front of a tube amp set **DRIVE** to 0–3 and **LEVEL** to 7 or more. **TONE** at 5 is darker than up to 7.0, 7–7.5 is about as
  bright as 5 was.
- **Velvet Breaker**: softer and more open than the Green Screamer, with full bass. **GAIN** 2 to 4 just roughens the notes, 7 is a warm crunch. **TONE** at 5 is warm, 8 to 10 open. Up to 12.0 it was the BB voice of the Green Screamer; now both can be on: the breaker
  always on with little gain, the screamer for the solo.
- **Pure Boost**: **BOOST** is a volume pot behind a stage with fixed gain, as on the original: 0 is silence, at about 0.6 the pedal is as loud as the guitar, 2 gives 10 dB, 5 gives 18, 10 gives 24. For a clean lift 1 to 2 is enough, from 4 on it pushes the amp hard. The display
  shows the decibels. **FAT** adds 7 dB below the highs: thick, for thin single coils or a solo. Strong pickups make it warm by itself.
- **Octave Fuzz**: a rough fuzz with the octave above. The octave comes out best with the **pickup at the neck, the tone turned down, and single notes from about the twelfth fret on**. Down at the first frets and with chords it is a wild, tearing fuzz. Two notes at once growl like
  a ring modulator. **OCTAVE** to the left leaves the nasal fuzz without the octave.
- **Bucket Echo**: warm, soft echoes with a hump in the mids, which sit behind the notes. **TIME** up to 300 ms is the range of the original; beyond that it gets grainier. **REPEATS** 0 is one echo, and **from 4.5 to 5 on it feeds itself**: a swell that grows until the pedal holds it. Fun with a hand on the knob, but
  watch the volume. Turning TIME bends the pitch.
- **Golden Blend**: with **GAIN** below 3 it is a full, nearly clean boost. The more gain, the more the mids stand out and the clean signal steps back.
  **TREBLE**: 7–7.5 is as bright as 5 was up to 7.0.
- **Studio Comp**: **SUSTAIN** decides how much it works, not how loud it is. 3 rounds off the hard strokes, 5 is clearly heard, from 7 on every note stands and the noise comes up. The pick always
  gets through first. **BLEND** below 10 mixes the untouched signal in: 5 keeps the attack and still fills up the notes. The bar in the pedal shows what is taken away.
- **Blues Wah**: loud notes make its peak lower and wider, so try it with a boost or a drive pedal behind it, and turn **VOLUME** in *Guitar & Cable* down for a softer voice. **RESO** 5 is the original.
  If it is the first pedal that is on, and transpose is off, the wah hangs on the pickup and takes a little treble away.
- **London Treble** is meant for an amp that is already distorting a little and set rather dark: it lifts everything above the lows, so the amp breaks up in the mids and highs while the bass stays firm. **BOOST** 5 to 7 is a good place to start.
  **RANGE** at TREBLE is the original, MID and FULL push the lows as well. Turned down to around 6 at the guitar it gets clear and bright. It wants to be the first pedal: right behind the pickup it is much softer at the top. With a bright, clean amp it is shrill.
- **Radio Boost**: louder, denser and more direct, over the whole range. **OUTPUT** says how hard it pushes the amp: 2 to 4 is enough for the *Stack '70*. With **INPUT** at 5 only the hardest strokes make its chip clip, with 8 and more all strong ones. **LIMIT** holds the peaks;
  the bar in the pedal shows how much.
- **Liquid Vibe**: the throb is strongest with **SPEED** 2–4 and **INTENSITY** 6 and more. Faster, the lamp no longer keeps up, and the effect gets flatter, as in the original.
  Clean amps show the movement of the bass, overdriven ones the movement of the mids.

## Low latency

The plugin itself adds **no** latency. The total latency depends on your audio setup:

- Linux, Reaper: *Preferences → Audio → Device*: JACK or PipeWire (or ALSA directly) with a buffer of **64–128 samples**. With
  PipeWire for example `PIPEWIRE_LATENCY=128/48000 reaper`.
- Linux: a kernel with `PREEMPT_RT` / `lowlatency` and the group `audio` with real-time rights help against crackling. With these
  rights (`ulimit -r` shows more than 0) the second computing thread of *Dual Amp* also gets real-time priority.
- Windows: the ASIO driver of your interface with a buffer of 64–128 samples.

## Parameters

| Section | Parameter | Range | Description |
|---------|-----------|---------|--------------|
| Global | Input | −12 … +18 dB | Input level (see above) |
| | Interface Level | 0 (not set) … 26 dBu | Level your interface takes at full scale; gives the amps the true voltage of the guitar (see above) |
| | Noise Gate | −90 (off) … −30 dB | Threshold of the noise gate |
| | Gate Release | 20–1000 ms | Fade-out time of the gate to −60 dB |
| | Output | −24 … +12 dB | Output level |
| | Oversampling Quality | Normal / High / Eco | Oversampling: *Normal* 4× (practically always enough), *High* 8× (for mixing down), *Eco* 2× (easy on slow CPUs, a little more aliasing on high notes with much gain) |
| | Tuner / Tuner Mutes Output | on/off | Tuner; output muted while tuning |
| Blues Wah | On / Mode | on/off, Manual / Auto | *Manual*: pedal position by **Pedal** (for automation), *Auto*: follows your attack |
| | Pedal / Sens / Reso | 0–10 | Pedal: 0 = heel (dark), 10 = toe (bright); Sens = sensitivity in auto mode; Reso = sharpness of the filter |
| Studio Comp | On / Sustain / Level / Blend | on/off, 0–10 | Optical compressor; Blend adds the uncompressed signal (parallel compression) |
| Round Fuzz | On / Fuzz / Volume / Bias | on/off, 0–10 | Germanium fuzz; bias below 5 = a broken, spitting "dying battery", above 5 = rounder and smoother |
| Pure Boost | On / Boost | on/off, 0–10 | Boost with a volume pot: 0 = silence, 0.6 = 0 dB, 2 = +10 dB, 5 = +18 dB, 10 = +24 dB |
| | Fat | on/off | 7 dB more below the highs |
| | Position | Pre / Post | Only for projects from before 11.0: with Pre the pedal stands in front of the fuzz. As soon as you move a pedal, its place in the order counts |
| Green Screamer | On / Drive / Tone / Level | on/off, 0–10 | Overdrive with strong mids and tight bass |
| Velvet Breaker | On / Gain / Tone / Volume | on/off, 0–10 | Soft, open overdrive with full bass; warm with Tone at 5, open at 8 to 10 |
| Octave Fuzz | On / Fuzz / Volume | on/off, 0–10 | Fuzz with the octave above |
| | Octave | on/off | Off: the same fuzz without the octave |
| Golden Blend | On / Gain / Treble / Output | on/off, 0–10 | Transparent overdrive: little gain = clean booster, much gain = open, dynamic drive |
| Liquid Vibe | On / Speed / Intensity / Mode | on/off, 0–10, Chorus / Vibrato | Photocell vibe; Chorus adds the dry signal (the typical throbbing rhythm sound), Vibrato is the modulated signal alone |
| Bucket Echo | On / Time | on/off, 40–600 ms | Analog delay before the amp. 80–150 ms = slapback, 300–600 ms = long, dark echoes |
| | Repeats / Mix | 0–10 | Repeats: 0 = one echo, from 4.5 to 5 on it feeds itself. Mix: level of the echoes (5 = −8 dB), the dry signal keeps its level |
| London Treble | On / Boost | on/off, 0–10 | Treble booster with one germanium transistor; 5 = +15 dB, 10 = +31 dB at 2 kHz |
| | Range | Treble / Mid / Full | How much of the lows it takes along: as the original, 7 dB more, 14 dB more |
| Radio Boost | On / Input / Limiter / Output | on/off, 0–10 | The audio part of an early wireless system. Input = how hard it works, Limiter = how early it holds the peaks, Output = level; all at 5 = +16 dB |
| Order of the pedals | Pedal Order Wah … Pedal Order Octave Fuzz | 1–16 (boost: 0–16) | [Place of each pedal](#the-order-of-the-pedals), the lowest is the first one behind the guitar, 16 is the [shelf](#the-shelf) |
| Amp | Amp Model | Blackface '65 / Tweed '57 / Gold ODS / Brit '62 / Steel '79 / Carbon '06 / Texas '64 / Stack '70 | The amp |
| | Bright | on/off | Treble boost (mostly at low gain); off by default |
| | Gain | 0–10 | Gain of the preamp. Stack: volume of the bright channel (VOLUME I) |
| | Gain Normal Channel | 0–10 | Stack only: volume of the normal channel (VOLUME II), 0 = the bright channel alone |
| | Treble / Middle / Bass | 0–10 | Passive tone stack (each model with its own parts) |
| | Spring Reverb | 0–10 | Spring reverb (before the power amp, as in the originals). A linear pot: 2 to 3 is plenty |
| | Spring Reverb Send | 0–10 | How hard the springs are driven, 5 = as before 7.0 |
| | Spring Tank | 2 Long / 3 Long / 3 Short | Which springs |
| | Tremolo Speed / Intensity | 0–10 | Optical tube tremolo (simulated as neon lamp and LDR), 1.5 to 11 per second |
| | Master | 0–10 | How hard the power amp is driven |
| | Presence | 0–10 | Treble in the negative feedback of the power amp. *Carbon '06*: Contour, a treble cut, 5 = neutral |
| | Sag | 0–10 | Rectifier sag: more = softer and more compressed |
| | Variac | 0–10 | Mains voltage, 5 = 100 %, 0 = 80 %, 10 = 110 % |
| | Low Filter / High Filter | 1–6 | Filter switches of the *Steel '79*, no effect on the other amps |
| | Mid Switch / Deep Switch | on/off | Switches of the *Carbon '06*, no effect on the other amps |
| | Rectifier | Stock / Tube / Silicon | *Stock* = as in the original (silicon for Gold ODS, Steel, Carbon and Stack, tube for the others) |
| | Bias | 0–10 | Idle current of the power tubes, 5 = set properly, higher = hotter |
| | Tube Age | 0–10 | 0 = new tubes, 10 = worn out |
| Cabinet | Cabinet | Off, 1x12 Open, 2x12 Open, 4x10 Tweed, 1x12 Closed, 2x12 Oval Back, 4x12 Closed, 1x15 Open, User IR | *Off* = for an external IR loader, *User IR* = your own impulse response |
| | Cabinet Body | 0–10 | Bass of the cabinet: 0 = lean and open, 10 = full |
| | Speaker Drive | 0–10 | Limited travel and heating of the loudspeaker: 0 = off, 5 = as in reality, 10 = three times the travel |
| | Mic Type | Dynamic / Ribbon / Condenser | Dynamic = present, ribbon = warm and soft, condenser = open and detailed |
| | Mic Position | 0–10 | 0 = centre of the cone (bright), 10 = edge (dark, soft) |
| | Mic Distance | 0–10 | 0 = right at the grille, 10 = further away with more room (stereo) |
| | Mic Level | −24 … +6 dB | Level of the first microphone |
| | Mic Pan | −10 … +10 | Panorama: left … right, 0 = centre |
| Microphone 2 | On | on/off | A second microphone in front of the same cabinet |
| | Type / Position / Distance / Level / Pan | like microphone 1 | Only have an effect while it is on |
| Room | Room | 0–10 | Two microphones a few metres away: 0 = none, 5 = 10 dB quieter than those at the speaker, 10 = as loud |
| | Room Size | Small / Medium / Large | Small recording room (0.3 s), studio (0.5 s), large live room (1.2 s) |
| EQ | On + 80 / 250 / 800 / 2.5k / 6k Hz | ±12 dB | 5-band EQ after the cabinet |
| Delay | On / Time / Sync | on/off, 40–1500 ms, Free … 1/16 | With Sync the delay follows the tempo of the project. The longest echo is 2.6 s; a longer note (1/2 below 46 BPM) is halved and stays on the beat |
| | Feedback / Mix / Mod / Tone | 0–10 | Mod = wow & flutter, Tone = bandwidth of the repeats |
| | Ping-Pong | on/off | The repeats jump between left and right |
| Studio Reverb | On / Type | on/off, Plate / Hall / Room | Reverb after the cabinet |
| | Mix / Decay / Tone | 0–10 | Mix, reverb time, brightness |
| | Pre-Delay | 0–200 ms | Delay before the reverb |
| Dual Amp | On | on/off | A second amp in parallel (clearly more CPU load) |
| | Amp B Model | Blackface / Tweed / Gold / Brit / Steel / Carbon / Texas / Stack | Model of the second amp |
| | Gain B | 0–10 | Gain of the second amp (all other amp controls apply to both) |
| | A / B | 0–10 | 0 = only amp A, 5 = both the same, 10 = only amp B |
| | Spread | 0–10 | 0 = both in the centre, 10 = A hard left, B hard right |
| | Level A / Level B | ±12 dB | Volume of each amp without changing its distortion (only with Dual Amp) |
| Transpose | On / Shift | on/off, −12 … +12 semitones | Shifts the pitch, 0 = off |
| | Mix | 0–10 | 10 = only the shifted signal, 5 = mixed with the original (octave effect) |
| Doubler | On / Time | on/off, 5–40 ms | A second track, later by this many milliseconds. Small values = tighter, large = looser |
| Guitar & Cable | On / Pickup | on/off, Single Coil / Humbucker | The pickup of your guitar |
| | Cable | 0–10 m | Cable length (100 pF/m); 2 m = like your DI signal |
| | Volume | 0–10 | Volume pot of the guitar (leave the real one at 10) |
