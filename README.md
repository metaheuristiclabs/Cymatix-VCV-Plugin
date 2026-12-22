# Cymatix for VCV Rack

**Metaheuristic Labs · Cymatix** is a live-coded video synth for VCV Rack. It plays patches written in the [Hydra](https://hydra.ojack.xyz/docs/) live-coding language, built on the hydra-synth library by Olivia Jack and contributors. Rack voltages drive the visuals, the visuals can send voltages back into Rack, and a resizable screen on the panel shows the picture.

Cymatix is an independent plugin. It is not made or endorsed by the Hydra project; it uses hydra-synth's code under its AGPL-3.0 license (see [Licenses](#licenses)).

![Cymatix panel](screenshots/panel-mockup.png)

## Quick start

1. Install the plugin (see [Install](#install)) and add **Cymatix** to your rack.
2. The screen starts an example patch right away, drawn inside the module. No browser is needed. The dot on OPEN lights while the patch runs.
3. Patch an LFO into **CV 1** (0 to 10 V) and another into **CV 2** (±5 V). The stripes and their motion follow the LFOs.
4. Patch **OUT 1** to a filter cutoff. It carries the brightness at the centre of the picture as 0 to 10 V.
5. Add **Cymatix Editor** beside it to edit the code, or **Cymatix Scenes** to switch between 16 saved patches. The code is saved in your Rack patch.

## In the module, or in the browser

Cymatix draws the patch inside the module, with OpenGL in the panel's screen. Nothing opens and nothing listens on the network. **In-module resolution**, in the right-click menu, sets 320, 640 (the default), 960 or 1280 px wide, in the screen's own shape.

**Open in browser** is a toggle, for what needs a web browser: cameras and video (`s0.initCam()`), the microphone (`a.fft`), the datamosh scenes, or fullscreen on a second screen or projector. Press **OPEN**, or tick **Open in browser** in the right-click menu: the module starts a small server on your own computer (`127.0.0.1`) and opens the page, where the full hydra-synth library renders. Once the page connects, it draws the patch and sets the outputs, and the screen shows its picture.

Close the browser tab and Cymatix goes back to drawing in the module by itself, a few seconds later, and the server stops. You can also untick **Open in browser** to go back at once. Code you run on the page is kept, so the module carries on with your edits. A new or reloaded patch always starts in the module.

What works in each:

| | In the module | In the browser |
|---|---|---|
| Hydra sources, effects, feedback, `o0` to `o3`, `render()` | Yes | Yes |
| CV in and out, `lfo`, `pixel()`, `average()` | Yes | Yes |
| hydra-arithmetics, Hydra-FCS (`loadScript`) | Yes | Yes |
| Cameras, video, images, screen capture (`s0` to `s3`) | No, they stay black | Yes |
| Microphone (`a.fft`) | No, it stays at 0 | Yes |
| Datamosh (`mosh()`) | Plays without the mosh effect | Yes |
| Fullscreen on another screen | No | Yes |

So all 16 example scenes play in the module; pads 10, 11, 12 and 16 play without the datamosh effect; open them in the browser for it.

## The panel

| Control | What it does |
|---|---|
| **K1 to K4** | Four knobs, read in the patch with `knob(n)` |
| **CV 1 to CV 8** | Voltage inputs, read with `uni`, `bi`, `voct`, `gate` or `cv` |
| **CLK** | Clock input. Sets the patch's `bpm` and drives `beat()` and `phase()` |
| **RST** | Reset input. Sets the patch's `time` and the beat count back to 0 |
| **OPEN** | Opens the patch in your browser (see [In the module, or in the browser](#in-the-module-or-in-the-browser)). While the page is open, double-clicking the screen opens it again |
| **OUT 1 to OUT 4** | Voltage outputs, set from the patch with `outUni`, `outBi`, `outGate` or `outVolts`. The bars under them show the level |
| **Screen** | Live preview of the visuals. Drag the module's right edge to resize it, from 12 HP (no screen) to 96 HP |

**Right-click menu:** the Open in browser toggle, the in-module resolution, copy the browser page's address, the port, the panel preview size (while open in the browser), smoothing on the outputs, and clock pulses per beat (1, 2, 4, 8 or 24).

**Panel preview (while open in the browser):** **Auto**, the default, sizes the preview to the screen's real pixel size, counting Rack's zoom and your monitor, up to 1024 px wide, so it stays sharp on a wide module. You can also fix it at 128, 256, 384, 768 or 1024 px, or turn it off.

**Preview in the screen:** **Fit**, the default, shows the whole picture with dark bars where the shapes differ. **Fill** covers the whole screen and crops the edges that don't fit. **Stretch** covers the screen and squashes the picture to its shape. With Auto, Fill asks for enough pixels to stay sharp after the crop. Larger previews cost more CPU in the browser and in Rack, so above 384 px they update 20 times a second, and above 768 px 15 times a second.

**Panel theme:** **Dark**, the default, **Light**, or **Follow Rack's panel setting**, which uses Rack's own "Use dark panels if available" choice. Cymatix Scenes has the same choice in its right-click menu. The theme is saved in the patch, and the preview screens stay dark in both.

## Using voltages in a patch

Each input call returns a function, so it goes straight into any Hydra function argument and is read on every frame.

```js
osc(uni(1, 4, 60), bi(2, -0.2, 0.2), 1.2)   // CV 1 sets the stripes, CV 2 scrolls them
  .rotate(bi(3, -3.14, 3.14))               // CV 3 turns the picture
  .modulate(noise(knob(1, 0.5, 6)), knob(2, 0, 0.4))
  .out()

outUni(1, () => pixel(0.5, 0.5))           // centre brightness to OUT 1, 0 to 10 V
outBi(2, () => Math.sin(time * 2))         // a sine to OUT 2, ±5 V
```

### Voltages in

| Call | Gives you |
|---|---|
| `uni(n, min, max)` | 0 to 10 V on CV n, scaled to min..max (default 0..1) |
| `bi(n, min, max)` | -5 to +5 V on CV n, scaled to min..max (default -1..1) |
| `voct(n, base)` | 1 V/oct pitch: `base × 2^volts`, so the visuals follow a melody |
| `gate(n, thresh)` | 1 while CV n is at or above `thresh` volts (default 1 V), otherwise 0 |
| `knob(n, min, max)` | Knob K1 to K4, scaled to min..max |
| `cv(n)` | The raw voltage on CV n, as a number |
| `patched(n)` | true when a cable is plugged into CV n |
| `beat(mul)` | Beats counted from CLK since the last reset |
| `phase(mul)` | Position inside the beat, 0 to 1. `phase(0.25)` cycles once per bar of 4 |
| `lfo(rate, min, max, shape, offset)` | A smooth oscillator for second-order control: `rate` in Hz can be a knob, a CV or another `lfo`, and turning it never makes the output jump. `shape` is `'sine'` or `'tri'`, `offset` (0 to 1) starts it part way round. RST puts it back to its start. `lfo(knob(1, 0, 0.5), -0.1, 0.1)` |

Add `.lag(seconds)` to smooth a value or `.step(size)` to quantize it, for example `uni(1).lag(0.2)`. To use a value inside your own arrow function, call it: `() => uni(1)() * 2`. Create a `.lag()` once in a `const`, outside the arrow function.

### Voltages out

| Call | Sends |
|---|---|
| `outUni(n, value, min, max)` | min..max as 0 to 10 V on OUT n (default 0..1) |
| `outBi(n, value, min, max)` | min..max as -5 to +5 V on OUT n (default -1..1) |
| `outGate(n, value, thresh)` | 10 V while the value is at or above `thresh` (default 0.5), otherwise 0 V |
| `outVolts(n, value)` | The value as volts, limited to ±10 V |

`value` can be a number or a function. Two helpers read the picture:

| Call | Gives you |
|---|---|
| `pixel(x, y, ch)` | Brightness 0 to 1 at x, y (each 0 to 1). `ch` is `'l'` for brightness, or `'r'`, `'g'`, `'b'` |
| `average(ch)` | Average brightness of the whole picture |

Outputs update about 60 times a second and are smoothed so the steps don't click. Turn **Smooth outputs** off in the menu for sharp gates. Running all the code clears the outputs first, so an output you delete from the code returns to 0 V.

## The browser page

While the patch is open in the browser, the page has its own editor.

| Keys | Action |
|---|---|
| Ctrl+Shift+Enter | Run all the code and save it in the Rack patch |
| Ctrl+Enter | Run the current line, or the selection |
| Alt+Enter | Run the current block |
| Ctrl+Shift+H | Hide or show the editor |
| Ctrl+Shift+F | Fullscreen |

The top bar has **CV help** (this function list), **Mic** (turns on the microphone input, `a.fft`), **Fullscreen** and **Hide**. Add `?scale=0.5` to the page address to render at half resolution on a slower computer.

All of Hydra works on the page. See the [Hydra documentation](https://hydra.ojack.xyz/docs/) for its sources, effects and examples.

## Scenes expander

**Cymatix Scenes** is a 10 HP expander that keeps up to 16 patches on a 4 by 4 grid of pads, so you can switch between them live.

![Scenes expander](screenshots/scenes-mockup.png)

1. Place **Cymatix Scenes** directly beside a Cymatix module, on either side. The dot in its screen lights when it's linked.
2. Press a pad to load that scene into Cymatix. The active pad lights, and the screen shows the scene's name, taken from the first comment line of its code.
3. Edit the code in the browser and press **Ctrl+Shift+Enter**. The change is saved into the active scene.
4. Press an empty pad to copy the patch that's running into it, then edit it into a variation.

All 16 pads start with example scenes, and all scenes are saved in the Rack patch. Pads 4 to 16 put algebraic curves inside the feedback loop, so the picture keeps its structure instead of fading to noise. Each scene lists its knobs and CV in its first comment lines.

| Pads | Scenes | Library |
|---|---|---|
| 1 to 3 | Attractor Lattice, Elliptic Feedback, Four Curves | Hydra functions only |
| 4 to 9, 15 | Cassini Feedback, Torus Chart, Spiral Lens, Devil's Curve, Hypercone, Klein Loop, Lissajous Chart | [Hydra-FCS](https://github.com/ymaltsman/Hydra-FCS) |
| 10, 11, 12, 16 | Moshed Rings, Moshed Folium, Beat Mosh, Moshed Torus | [hydra-datamosh](https://github.com/emptyflash/hydra-datamosh) with Hydra-FCS |
| 13 | Modular Arithmetic | [hydra-arithmetics](https://github.com/geikha/hyper-hydra/blob/main/doc/hydra-arithmetics.md) |
| 14 | Level Set Algebra | hydra-arithmetics with Hydra-FCS |

On a Scenes module from an earlier version, choose **Restore example scenes** in its right-click menu to get the new pads. That replaces all 16 pads, so copy any scene you changed first.

In the datamosh scenes, CV 1 sets how hard it moshes and a gate on CV 2 resets it to a clean frame (Beat Mosh resets on each beat from CLK). Datamosh needs a browser with WebCodecs, such as a current Chrome, Edge or Firefox; without it these scenes play without the mosh.

| Jack | What it does |
|---|---|
| **NEXT** | A trigger steps to the next scene that holds a patch |
| **RST** | A trigger goes back to the first scene that holds a patch |
| **SEL** | Selects a scene by voltage: 0 to 10 V across the 16 pads, 0.625 V per pad. It acts when the voltage moves to another pad, and skips empty pads |
| **CHG** | A short trigger each time the scene changes |
| **SCN** | The active scene as a voltage, 0.625 V per pad (pad 1 is 0 V) |

Right-click a pad for its own menu:

- **Save the running patch here:** stores the patch Cymatix is running, as last run with Ctrl+Shift+Enter, in that pad.
- **Randomize into this pad:** makes a new random patch, stores it in the pad and plays it.
- **Copy** and **Paste:** copy a pad's code to the clipboard, and paste the clipboard into a pad. The clipboard is the system one, so you can also paste into the browser editor or a text file.
- **Name:** type a new name and press Enter. The name is the first comment line of the scene's code, so it goes along with Copy and Paste.
- **Clear this pad.**

Each of these, renaming included, can be taken back with Edit > Undo. To make a variation, copy a pad, paste it into an empty pad, press that pad, edit it in the browser and press Ctrl+Shift+Enter.

**Randomize the running patch**, in the module's right-click menu, plays a new random patch without changing any pad, and lets go of the active pad so your edits don't land on it. Random patches use plain Hydra functions, so they work offline: a seed shape, a feedback loop that warps and recolors it, and K1 to K4 and CV 1 to 4 wired to the shape, warp, color, trail, spin and zoom. The dice are only rolled when the patch is made; the patch itself has no random values, so your Rack modulators drive it.

The pads can be mapped to MIDI with Rack's MIDI-MAP module. The right-click menu clears the active scene, clears all scenes, restores the example scenes, or sets the panel theme.

## Editor expander

**Cymatix Editor** shows the running patch as text inside Rack, so you can edit it there.

![Editor expander](screenshots/editor-mockup.png)

1. Place **Cymatix Editor** beside Cymatix, or beside Scenes when Scenes is next to Cymatix. Any order works as long as the Editor and Scenes each sit within one module of Cymatix.
2. The patch that's running appears in the editor: the default patch, a pad you press, a browser edit or a random patch.
3. Edit it and press **Ctrl+Enter** (or Shift+Enter, or **RUN**). It runs in the browser and is saved in the Rack patch and into the active Scenes pad, the same as Ctrl+Shift+Enter in the browser.
4. The line under the text shows the browser's status, with errors in red. **REVERT** throws away your edit and shows the running patch again.

Long patches scroll with the mouse wheel over the text, the scrollbar on the right (drag it or click the track), the arrow keys, Page Up and Page Down, and Ctrl+Home or Ctrl+End; the view follows the cursor. Tab indents by two spaces. The right-click menu sets the width (16 to 48 HP) and the panel theme. It works with either renderer; its status line shows the last error.

## Example patches

The `examples` folder has the 16 example scenes, plus three shorter patches to paste into the editor:

- **clock-sync.js:** shapes change on each beat and turn once per bar, with a gate per beat and a bar ramp sent back to Rack
- **picture-to-cv.js:** four points of the picture become four voltages, so the image plays your patch
- **pitch-and-gate.js:** a V/OCT pitch sets the stripe count and a gate lights the picture

## Install

1. Download the `.vcvplugin` file for your system from the Releases page.
2. In Rack, choose **Help > Open user folder** and open the `plugins-win-x64` folder (`plugins-mac-x64`, `plugins-mac-arm64` or `plugins-lin-x64` on other systems).
3. Copy the `.vcvplugin` file into that folder, directly and not inside a subfolder, then restart Rack.
4. Right-click the rack and search for **Cymatix**.

If it doesn't appear, open `log.txt` in the user folder and search for `MetaheuristicLabs`. To build the plugin yourself, see [BUILDING.md](BUILDING.md).

## Good to know

- **In the module:** the patch runs on QuickJS, a small JavaScript engine built into the plugin, and hydra-synth's own shader generator turns it into OpenGL shaders. A frame that runs longer than 100 ms is stopped, so an endless loop in a patch can't freeze Rack.
- **Network:** the in-module renderer opens no port. It only goes online when a patch loads a library from a web address with `loadScript`, as the Hydra-FCS scenes do; the first load is kept in Rack's user folder (`MetaheuristicLabs/cache`), so later loads work offline.
- **Open in browser:** while the toggle is on, the module runs a small web server on your own computer (`127.0.0.1`, port 7400 or the next free one), reachable only from that computer and only by its own page. You can open the page in more than one window; the newest one drives the outputs and the preview. Each Cymatix module takes its own port, shown under OPEN.
- **Shared patches:** code saved in a patch runs when you load it, like opening someone's Hydra link. Read code in patches from people you don't know.
- **Offline:** hydra-synth and hydra-arithmetics are included, so pads 1 to 3 and 13 work without internet. Hydra-FCS and hydra-datamosh load from their authors' GitHub at a fixed version (through the jsDelivr CDN) the first time a scene uses them.
- **Extensions:** `await loadScript(url)` works as in the Hydra editor and loads each address once. In the browser, `await mosh(h => h.osc().out(), { speed, key })` wraps hydra-datamosh and returns a source for `src()`; `speed` (1 to 16) and `key` can be numbers or CV functions. In the module, `mosh()` returns the same source without the effect.

## Licenses

- This plugin: GPL-3.0-or-later (`LICENSE-GPLv3.txt`).
- `res/web/hydra-synth.js` and the shader generator in `res/native/hydra-synth/`: hydra-synth 1.4.0 by Olivia Jack and contributors, AGPL-3.0, included unchanged (`res/web/hydra-synth-LICENSE.txt`, `res/native/hydra-synth/LICENSE.txt`). Source: https://github.com/hydra-synth/hydra-synth. "Hydra" is the name of that project; Cymatix uses the name only to say which language its patches are written in.
- QuickJS (quickjs-ng 0.10.1) by Fabrice Bellard, Charlie Gordon, Ben Noordhuis, Saúl Ibarra Corretgé and contributors, MIT (`src/quickjs/LICENSE.txt`, `res/licenses/QuickJS-LICENSE.txt`). Source: https://github.com/quickjs-ng/quickjs
- Figtree font: SIL Open Font License (`res/fonts/Figtree-OFL.txt`).
- `res/web/hydra-arithmetics.js`: from hyper-hydra by geikha, GPL-3.0, included unchanged apart from a note at the top. Source: https://github.com/geikha/hyper-hydra
- Hydra-FCS by Yoni Maltsman and hydra-datamosh by emptyflash are not included. Their repositories carry no license, so the scenes load them from their own GitHub repositories at run time.
- The Metaheuristic Labs logo (`res/mhlabs-logo.svg`) is Metaheuristic Labs artwork. Its "metaheuristic" word is converted to outlines in Liberation Sans (`tools/logo_text_to_paths.py`).
- The panel's look is inspired by the Signal Function Set modules by Stuart Frederich-Smith. The panels are an original design: no code, panel art or layout from that plugin is included.
