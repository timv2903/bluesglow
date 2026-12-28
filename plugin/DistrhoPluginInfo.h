// Bluesglow – plugin metadata for DPF
#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND    "timv2903"
#define DISTRHO_PLUGIN_NAME     "Bluesglow"
// identifiers, not addresses. The DAW finds the plugin in saved projects by them, so they never change. They still
// have the name that the plugin had up to 13.0.0
#define DISTRHO_PLUGIN_URI      "https://github.com/timv2903/git/bluesface"
#define DISTRHO_PLUGIN_CLAP_ID  "io.github.timv2903.bluesface"

#define DISTRHO_PLUGIN_BRAND_ID  Tv29
#define DISTRHO_PLUGIN_UNIQUE_ID Blsf

// The GUI can be disabled at build time (cmake -DBLUESGLOW_GUI=OFF),
// hosts then show their generic parameter UI.
#ifdef BLUESGLOW_NO_UI
# define DISTRHO_PLUGIN_HAS_UI      0
#else
# define DISTRHO_PLUGIN_HAS_UI      1
# define DISTRHO_UI_USE_NANOVG      1
# define DISTRHO_UI_USER_RESIZABLE  1
# define DISTRHO_UI_FILE_BROWSER    1   // user IR loader
# define DISTRHO_UI_DEFAULT_WIDTH   1200
# define DISTRHO_UI_DEFAULT_HEIGHT  792
#endif

#define DISTRHO_PLUGIN_IS_RT_SAFE    1
#define DISTRHO_PLUGIN_NUM_INPUTS    1   // guitar is mono
#define DISTRHO_PLUGIN_NUM_OUTPUTS   2   // stereo (room mic, delay, reverb)
#define DISTRHO_PLUGIN_WANT_PROGRAMS 1   // factory presets
#define DISTRHO_PLUGIN_WANT_TIMEPOS  1   // tempo synced delay
#define DISTRHO_PLUGIN_WANT_STATE    1   // user IR file path
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1

#define DISTRHO_PLUGIN_LV2_CATEGORY    "lv2:SimulatorPlugin"
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Distortion|Mono"
#define DISTRHO_PLUGIN_CLAP_FEATURES   "audio-effect", "distortion", "mono"

#endif
