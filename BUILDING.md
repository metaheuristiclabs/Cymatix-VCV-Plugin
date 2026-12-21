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
| `src/Hydra.cpp` | The module, panel drawing, preview screen, resize handle and knob |
| `src/Hydra.hpp` | The Hydra module and the shared panel style |
| `src/Scenes.cpp` | The Scenes expander: 16 stored patches, pads, NEXT, RST and SEL |
| `res/scenes/` | The example scenes that pads 1 to 3 start with |
| `src/bridge.cpp`, `src/bridge.hpp` | The local HTTP and WebSocket server. No Rack dependency, so it can be tested alone |
| `res/Hydra.svg`, `res/Scenes.svg` | Panel art, written by `tools/make_panel.py`. Labels are drawn at runtime in Figtree, since Rack ignores text in panel SVGs |
| `res/mhlabs-logo.svg` | The logo, with its text converted to outlines by `tools/logo_text_to_paths.py` |
| `res/knob/` | The Davies 1900H style knob in three layers, drawn by `tools/make_knob.py` |
| `res/web/` | The visualizer page (`index.html`, `bridge.js`) and the bundled `hydra-synth.js` |
| `test/` | `bridge_harness.cpp` runs the server without Rack; `page_test.mjs` checks the page in headless Chrome |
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

The plugin is open source (GPL-3.0-or-later), which the free VCV Library needs.

1. Make the repository public, and check `plugin.json`: `slug`, `name`, `version`, `license`, `brand`, `author`, and `sourceUrl`, `pluginUrl` and `manualUrl` pointing at the repository.
2. Open one issue in the VCV Library repository (github.com/VCVRack/library) with the title `MetaheuristicLabs`, the plugin slug, and post the URL of this repository in it.
3. VCV builds the plugin for Windows, macOS and Linux from your source and replies in that issue.
4. For each update: raise the version, push, and comment in the same issue with the new version and the full commit hash from `git rev-parse HEAD`, not a branch name.

VCV asks plugins to follow its Plugin Ethics Guidelines: nothing that harms the user's computer or privacy. This module's server only listens on the user's own computer.
