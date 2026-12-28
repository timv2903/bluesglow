BLUESGLOW @VERSION@ - Blues Amp Suite for Windows
============================================

Simulation of eight tube amps (Blackface '65, Tweed '57, Gold ODS, Brit '62,
Steel '79, Carbon '06, Texas '64, Stack '70) with twelve pedals (wah,
compressor, two fuzzes, three boosters, three overdrives, vibe, analog echo),
tuner, spring reverb, tremolo, delay, reverb, cabinet and microphone simulation,
your own impulse responses and your own presets.
Formats: CLAP and VST3 (64 bit), Windows 10 and 11.

What has changed: https://github.com/timv2903/bluesglow/blob/main/CHANGELOG.md


INSTALL (RECOMMENDED)
---------------------
1. Double-click "Bluesglow-@VERSION@-Windows-Setup.exe".
   Windows may show "Windows protected your PC", because the installer has no
   commercial signature: click "More info" and then "Run anyway".
2. Follow the steps. The installer suggests the standard folders, in which
   every DAW looks for plugins:
       C:\Program Files\Common Files\CLAP\bluesglow.clap
       C:\Program Files\Common Files\VST3\bluesglow.vst3
   You can choose others. Then add them to the plugin folders in the settings
   of your DAW. Some DAWs, such as Cubase, may find VST3 plugins only in the
   standard folder. The next version suggests your folders again.
3. Start your DAW and search for "Bluesglow" (CLAP recommended for Reaper). If
   it is not there, scan for plugins again. Reaper: Options -> Preferences ->
   Plug-ins -> CLAP -> "Re-scan".

To update, close your DAW and run the new installer. Your own presets stay.

Up to version 13.0.0 the plugin was called Bluesface. The installer removes that
version. Your projects open as before, and your own presets are copied from
%APPDATA%\Bluesface when the window opens for the first time.

Uninstall: Windows settings -> Apps -> "Bluesglow" -> Uninstall.


INSTALL WITHOUT INSTALLER (ZIP)
-------------------------------
Unpack the ZIP archive and copy:
    bluesglow.clap    to  C:\Program Files\Common Files\CLAP\
    bluesglow.vst3    to  C:\Program Files\Common Files\VST3\
(Create the CLAP folder if it does not exist.) Without administrator rights
you can put the files into any folder and add it as a plugin path in your DAW.


YOUR OWN PRESETS
----------------
Click SAVE in the plugin window, type a name, press Enter.
They are stored as text files in:

    %APPDATA%\Bluesglow\presets\

(Enter this in the address bar of the Explorer.) The files (*.bfpreset) work
on Windows and Linux alike. They stay when you uninstall Bluesglow.
Your favourites (the stars) are in settings.txt one folder further up.


TIPS
----
- Level: plug the electric guitar straight into the interface (Hi-Z/instrument
  input). Then click AUTO on the page GUITAR and play as hard as you ever do
  for five seconds.
- Low latency: Bluesglow itself has 0 samples of latency. Use the ASIO driver
  of your audio interface with a buffer of 64-128 samples.
- Quality in the settings (the gear): HIGH for even cleaner distortion at the
  price of more CPU load, ECO for slow computers.

Bluesglow does not connect to the internet and collects nothing.

Licence: ISC. See LICENSE.txt, which also lists the third-party software and
its licences. The names of plugins, DAWs and systems are trademarks of their
owners. VST is a registered trademark of Steinberg Media Technologies GmbH.
