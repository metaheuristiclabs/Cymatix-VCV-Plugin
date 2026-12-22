# Building and releasing

## Build on Windows

1. Install [MSYS2](https://www.msys2.org/) and open the **MSYS2 MINGW64** shell.
2. Install the build tools:
   ```
   pacman -Syu
   pacman -S git wget make tar unzip zip mingw-w64-x86_64-gcc mingw-w64-x86_64-gdb mingw-w64-x86_64-cmake autoconf automake mingw-w64-x86_64-libtool mingw-w64-x86_64-jq python zstd
   ```
3. Download the **Rack SDK for Windows x64** from the VCV Rack downloads page and unzip it, for example to `C:\Rack-SDK`.
4. Clone this repository, for example to `C:\vcv-hydra`, then in the MINGW64 shell:
   ```
   cd /c/vcv-hydra
   export RACK_DIR=/c/Rack-SDK
   make install
   ```
   `make install` builds the plugin and copies it into Rack's plugin folder. `make dist` makes the `.vcvplugin` file in `dist/` instead.
5. Restart Rack.

The same source builds on macOS and Linux with the Rack SDK for those systems (`make install` or `make dist`).

If Windows asks whether Rack can use the network: the module's server only listens on `127.0.0.1`, so allowing private networks is enough.

## Source layout

| Path | What it is |
|---|---|
| `src/Cymatix.cpp` | The module's panel, screen (which also runs the in-module renderer), resize handle and knob |
| `src/Cymatix.hpp` | The Cymatix module and the shared panel style |
| `src/native/` | The in-module renderer: QuickJS host and OpenGL drawing (`NativeEngine.cpp`), and the OpenGL calls it looks up through Rack (`gl_min.h`) |
| `src/quickjs/` | QuickJS (quickjs-ng 0.10.1, MIT), unchanged |
| `res/native/` | The in-module renderer's JavaScript (`runtime.js`) and hydra-synth's shader generator, unchanged |
| `src/Scenes.cpp` | The Scenes expander: 16 stored patches, pads, NEXT, RST and SEL |
| `res/scenes/` | The 16 example scenes the pads start with |
| `src/bridge.cpp`, `src/bridge.hpp` | The local HTTP and WebSocket server. No Rack dependency, so it can be tested alone |
| `res/Cymatix.svg`, `res/Scenes.svg` | Panel art, written by `tools/make_panel.py`. Labels are drawn at runtime in Figtree, since Rack ignores text in panel SVGs |
| `res/mhlabs-logo.svg` | The logo, with its text converted to outlines by `tools/logo_text_to_paths.py` |
| `res/knob/` | The Davies 1900H style knob in three layers, drawn by `tools/make_knob.py` |
| `res/web/` | The browser renderer's page (`index.html`, `bridge.js`) and the bundled `hydra-synth.js` |
| `test/` | `bridge_harness.cpp` runs the server without Rack; `page_test.mjs` checks the page in headless Chrome; `native_harness.cpp` runs the in-module renderer in an X11 window (Xvfb works) and saves the picture |
| `tools/render_preview.py` | Draws a mock-up of the panel without Rack |

## How the module and the page talk

- Rack to page, about 120 times a second: a JSON state message with the 8 CV voltages, which inputs are patched, the 4 knobs, bpm, beat count and reset count.
- Page to Rack, every browser frame: the 4 output voltages, and a small RGBA preview frame (`HBF1`, width, height, pixels) about 30 times a second.
- Code: the page sends the code when you run all of it; the module stores it in the patch and sends it to every page on connect or when a patch loads.
- The server only answers requests whose Host is `127.0.0.1` or `localhost` on its own port, and only accepts WebSocket connections whose Origin is that same address.

## Releasing a new version

1. Raise `"version"` in `plugin.json` (it must start with `2.` for Rack 2).
2. Commit and push.
3. Build the `.vcvplugin` files with `make dist` and attach them to a GitHub release, for people who install by hand.

## Submitting to the VCV Library

The plugin is open source (GPL-3.0-or-later), which the free VCV Library accepts. VCV's steps are in the README of github.com/VCVRack/library.

1. Make the repository public. VCV builds from the source, so it has to be able to clone it.
2. Open one issue at github.com/VCVRack/library/issues/new/choose. Its title is the plugin slug, `MetaheuristicLabs`. Its body gives the repository URL and the full commit hash to build (`git rev-parse HEAD`).
3. A VCV maintainer builds the plugin for Windows, macOS and Linux, publishes it and closes the issue.
4. For each update: raise `version` in `plugin.json`, push, tag it (`git tag v2.x.y` and `git push --tags`), and comment the new commit hash in the same issue.

The slug never changes after release, or saved patches stop loading the modules. VCV also asks plugins to follow its Plugin Ethics Guidelines. This module's server only listens on the user's own computer (127.0.0.1) and only accepts its own page.
