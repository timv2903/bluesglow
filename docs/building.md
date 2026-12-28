# Building

## From source on Linux

### 1. Dependencies (Debian/Ubuntu/Kubuntu)

```bash
sudo apt install build-essential cmake git libgl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libdbus-1-dev
```

Only the graphical interface needs the `lib…-dev` packages. If they are missing, CMake still builds the plugin, but without its own
interface (the host shows its standard controls), and prints a warning with exactly this command.

### 2. Get the source

```bash
git clone --recursive https://github.com/timv2903/bluesglow.git
```

Or download the ZIP file from GitHub and unpack it. If the folder `dpf/` is empty, CMake fetches the DPF framework by itself (`git`
must be installed for this).

### 3. Build and install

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

This installs into `~/.clap`, `~/.lv2` and `~/.vst3`.

### Options

| CMake option | Default | Effect |
|---|---|---|
| `BLUESGLOW_GUI` | `ON` | Build the graphical interface |
| `BLUESGLOW_TESTS` | `ON` | Build the test programs |
| `BLUESGLOW_TARGETS` | `clap lv2 vst3` | Plugin formats (Windows: `clap vst3`) |
| `BLUESGLOW_STATIC_RUNTIME` | `OFF` | Link the C++ runtime statically (used for the Linux packages) |

## The pictures of the window

They are in [`plugin/ui/graphics/`](../plugin/ui/graphics) and are compiled into the plugin; nothing has to be installed next to it. All of them are made by the scripts in
[`tools/graphics/`](../tools/graphics), which you only need to change them or to [add a device](../tools/graphics/README.md).

## Windows version and release packages

The Windows version is built on Linux with MinGW-w64. One script builds both versions, runs all tests (the Windows tests under Wine,
if it is installed) and puts the packages into `dist/`:

```bash
sudo apt install g++-mingw-w64-x86-64-posix nsis zip wine
```

```bash
./packaging/build-release.sh
```

| Result | Content |
|---|---|
| `Bluesglow-<version>-Linux-x86_64.tar.gz` | CLAP, LV2 and VST3 with `install.sh` and `uninstall.sh` |
| `Bluesglow-<version>-Windows-Setup.exe` | Installer with CLAP and VST3 |
| `Bluesglow-<version>-Windows-x64.zip` | The same plugins without installer |
| `SHA256SUMS.txt` | Checksums |

`build-release.sh linux` or `windows` builds only one platform. The version number comes from `CMakeLists.txt`. The script stops if
the list of [third-party licences](../THIRD-PARTY-LICENSES.txt) was not checked for the DPF revision in use.

macOS is prepared in the code, but has never been built or tested for lack of a Mac.
