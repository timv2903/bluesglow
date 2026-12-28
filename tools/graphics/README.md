# The pictures of the window

All amps, pedals, cabinets, knobs and tubes are drawn by the scripts in this folder: shapes and light with [Blender](https://www.blender.org) as a Python module, cloths and coverings calculated in `textures.py`. No photographs, logos or
lettering of other makers are used. The devices lean on what is typical for their kind and have details of their own.

Letters, scales, pointers and lamps are not part of the pictures. The plugin draws them, so they are sharp at every size.

```bash
python3 -m venv venv
```

```bash
venv/bin/pip install bpy pillow numpy
```

```bash
venv/bin/python tools/graphics/render.py /tmp/pictures pedal-
```

```bash
venv/bin/python tools/graphics/pack.py /tmp/pictures
```

This makes all pedals again and puts them into the plugin. Without a name at the end, `render.py` makes everything.

| File | |
|---|---|
| `render.py` | List of all pictures, makes them |
| `pack.py` | Turns them into the files the plugin embeds |
| `scene.py` | Materials, shapes, light, camera |
| `textures.py` | Cloths, coverings, brushed metal, wood |
| `amps.py`, `pedals.py`, `cabinets.py`, `tubes.py` | The devices: also plugs, rack units and pickups (`pedals.py`), the speaker cut open, microphones and the spring tank (`cabinets.py`) |
| `parts.py` | Knobs, switches, the fader, the logo |
| `logo.json` | Outline of the logo |

## Knobs that turn

The light in the window always comes from above and a little from the left, so a knob that turns cannot be a turned picture: its highlights and its shadow would turn with it.

- **Knobs with a grip** are a sheet of 8 steps from one tooth to the next, rendered one after the other in the middle of the same light. The plugin shows the step that fits and draws the pointer on top
- **Pointer knobs** are a sheet of 31 angles without a shadow. The plugin turns the nearest one the rest of the way and fades in the next. The shadow is a picture of its own (`knob-pointer-shadow`): it turns with the knob
  without a step, but is always moved to the same side

Never render several steps beside each other in one scene: each of them would get its light from another direction, and the shadow of one would fall on the next.

## A new device

1. **Picture**: one more branch in `amps.py`, `pedals.py` or `cabinets.py`, and one more line in `PICTURES` of `render.py`. An amp is 1200 x 570 points in the window, a pedal as large as its housing plus its shadow, a cabinet 500 x 450
2. **Window**: one more entry in the tables of [`Devices.hpp`](../../plugin/ui/Devices.hpp) (amps, cabinets), [`PagePedals.cpp`](../../plugin/ui/PagePedals.cpp) or [`PageStudio.cpp`](../../plugin/ui/PageStudio.cpp): picture, names, places of the
   controls. For a pedal or rack unit also the function that places its controls. The way of the signal, the galleries, the arrows and the filter of the preset browser take everything from there
3. **Check**: `python3 tests/gui_test.py build/clap_gui_test build/bin/bluesglow.clap` looks whether every parameter has a control and whether any text lies on another one ([more](../../docs/testing.md#the-window))

The order of the amps and cabinets in the tables for the sound (`kAmpLabels`, `kCabLabels`) never changes: projects store the number. New ones go to the end.
