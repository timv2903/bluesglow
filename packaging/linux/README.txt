BLUESGLOW @VERSION@ - Blues Amp Suite for Linux
==========================================

Simulation of eight tube amps (Blackface '65, Tweed '57, Gold ODS, Brit '62,
Steel '79, Carbon '06, Texas '64, Stack '70) with twelve pedals (wah,
compressor, two fuzzes, three boosters, three overdrives, vibe, analog echo),
tuner, spring reverb, tremolo, delay, reverb, cabinet and microphone simulation,
your own impulse responses and your own presets.
Formats: CLAP, LV2 and VST3 (64 bit).

What has changed: https://github.com/timv2903/bluesglow/blob/main/CHANGELOG.md


INSTALL
-------
1. Unpack the archive (right click -> "Extract here").
2. Open a terminal in the unpacked folder and enter:

       ./install.sh

   This installs for your user into ~/.clap, ~/.lv2 and ~/.vst3 (no
   administrator rights needed). For all users of the computer:

       ./install.sh --system

3. Restart your DAW and search for "Bluesglow". If it is not there, scan for
   plugins again. Reaper: Options -> Preferences -> Plug-ins -> CLAP ->
   "Re-scan". For Reaper the CLAP version is the best choice.

To update, close your DAW, unpack the new version and run ./install.sh again.
A DAW that is running may go on using the old version until it is restarted,
even after a re-scan. The old version is replaced, your own presets stay.

Up to version 13.0.0 the plugin was called Bluesface. The installer removes that
version. Your projects open as before, and your own presets are copied from
~/.config/Bluesface when the window opens for the first time.


REQUIREMENTS
------------
- 64-bit PC (x86_64)
- glibc 2.38 or newer: Ubuntu/Kubuntu 24.04 or newer, Debian 13, Fedora 39 or
  newer, current Arch/Manjaro/openSUSE Tumbleweed. install.sh checks this.
  On older systems build from source (see README.md in the repository).
- A DAW with CLAP, LV2 or VST3 (Reaper, Ardour, Bitwig, Carla, Qtractor,
  Zrythm, ...)


YOUR OWN PRESETS
----------------
Click SAVE in the plugin window, type a name, press Enter.
They are stored as text files in:

    ~/.config/Bluesglow/presets/

You can back up, copy and share these files (*.bfpreset). They work on Linux
and Windows alike. Your favourites (the stars) are in settings.txt one folder
further up.


UNINSTALL
---------
    ./uninstall.sh           (removes the plugins, presets stay)
    ./uninstall.sh --purge   (also deletes your own presets)


TIPS
----
- Level: plug the electric guitar straight into the interface (Hi-Z/instrument
  input). Then click AUTO on the page GUITAR and play as hard as you ever do
  for five seconds.
- Low latency: Bluesglow itself has 0 samples of latency. Set a buffer size of
  64-128 samples in your audio driver (JACK/PipeWire/ALSA).
- Quality in the settings (the gear): HIGH for even cleaner distortion at the
  price of more CPU load, ECO for slow computers.

Bluesglow does not connect to the internet and collects nothing.

Licence: ISC. See LICENSE.txt, which also lists the third-party software and
its licences. The names of plugins, DAWs and systems are trademarks of their
owners. VST is a registered trademark of Steinberg Media Technologies GmbH.
