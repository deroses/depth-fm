# Depth FM

Wave your hand over a small box and it plays music. An 8×8 time-of-flight depth sensor works as a USB MIDI controller, and a synth in the browser turns your hand's position into FM tones and Euclidean rhythms.

**Try it without hardware:** open <https://deroses.github.io/depth-fm/synth/> in Chrome, click **Start audio**, and move the mouse over the depth grid (scroll to change how close the "hand" is). A simulated sensor stands in for the real one.

![Depth FM enclosure](enclosure/enclosure.png)

## Parts

| Part | Notes |
|---|---|
| [Seeed Studio XIAO RP2040](https://www.seeedstudio.com/XIAO-RP2040-v1-0-p-5026.html) | The microcontroller |
| [SparkFun Qwiic Mini ToF Imager, VL53L5CX](https://www.sparkfun.com/sparkfun-qwiic-mini-tof-imager-vl53l5cx.html) (SEN-19013) | The 8×8 depth sensor. The enclosure is made for this exact board. |
| USB-C cable with a **right-angle plug and a flat cable section** | The flat section is what the enclosure clamps. The slot fits a cable about 5.5 × 1.8 mm, and it can be resized (see [Adjusting the enclosure](#adjusting-the-enclosure)). |
| 3D-printed lid and base | [`enclosure/lid.stl`](enclosure/lid.stl), [`enclosure/base.stl`](enclosure/base.stl), PLA |
| 4 rubber feet, 8 mm (optional) | Stick-on, so it doesn't slide on the desk |

You also need a soldering iron for the header pins, and either the iron or a dab of hot glue to fix the sensor in the lid.

## Build

### 1. Wire the sensor

Connect four wires, going by the labels printed on the boards. All four XIAO pins are on the same edge, so you only need to solder one side of it.

| Sensor | XIAO |
|---|---|
| 3V3 | **3V3** (not 5V) |
| GND | GND |
| SDA | **D8** |
| SCL | **D10** |

The sensor's INT and RST pins stay unconnected. Keep the wires short, because the sensor's I2C bus runs at 1 MHz.

### 2. Flash the firmware

With [arduino-cli](https://arduino.github.io/arduino-cli/) and the board plugged in:

```sh
arduino-cli config add board_manager.additional_urls https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core update-index && arduino-cli core install rp2040:rp2040
arduino-cli lib install "SparkFun VL53L5CX Arduino Library" "MIDI Library"
arduino-cli board list    # find the XIAO's port
arduino-cli compile --upload -b rp2040:rp2040:seeed_xiao_rp2040:usbstack=tinyusb -p <port> firmware/tof_midi
```

Or in Arduino IDE:
1. Add the [Earle Philhower RP2040 core](https://github.com/earlephilhower/arduino-pico).
2. Install the two libraries above.
3. Select **Seeed XIAO RP2040** and set **Tools → USB Stack → Adafruit TinyUSB**.
4. Upload `firmware/tof_midi/tof_midi.ino`.

Once flashed, the board shows up as a MIDI device called **ToF MIDI**, and as a small read-only drive called **DEPTH FM**.

### 3. Print and assemble the enclosure

Print in PLA with 0.2 mm layers, 3 walls and no supports. The lid prints top face down, and the STL is already oriented that way. Matte black is best for the lid, because it reflects less stray light into the sensor. The base prints open side up.

1. Peel the protective film off the sensor chip.
2. Press the sensor into the lid, **chip side toward the window**, with the two pegs through its mounting holes. The pegs stick out 2.5 mm: melt the tips flat with a soldering iron, or add a dab of hot glue, so the board can't lift.
3. Push the XIAO and the wires into the base.
4. Lay the flat part of the USB cable in the slot at the end of the base, and snap the lid on. The lid clamps the cable, so a tug on it doesn't pull on the USB port. To open the box, lever a coin in the notch at the other end.
5. Optional: stick rubber feet into the recesses underneath.

## Play

1. Plug in the box, open the **DEPTH FM** drive, and double-click **Open Depth FM.html**. It opens the synth.
2. Use **Chrome or Edge** on a computer, and allow MIDI access when asked. Safari can't read MIDI devices, and neither can any browser on iPhone or iPad. Chrome on Android should work with the box plugged into the phone, but this hasn't been tested.
3. Click **Start audio** and hold a hand 6–60 cm above the box.

| Hand | Controls |
|---|---|
| Left / right | Envelope decay, delay amount and feedback |
| Up / down | Carrier detune, distortion drive |
| Closeness | Rhythm pattern: closer is busier |
| Shape | "Scan" melody: each step plays the nearest point in one column of the grid |

The **Sensor** menu switches between 8×8 at 15 Hz (more detail) and 4×4 at 60 Hz (coarser, but four times as responsive, which suits percussion). The synth remembers the choice and switches the sensor itself. Any MIDI keyboard you plug in also plays the FM voice.

## Troubleshooting

| Problem | Fix |
|---|---|
| The drive appears, but the grid ignores your hand | The board didn't find the sensor. The drive appears either way. Unplug, check the wiring (SDA and SCL swapped is the usual cause) and the solder joints, and plug back in. The board only looks for the sensor when it starts up. |
| The top-right label says "Simulated sensor" | Chrome hasn't been allowed to use MIDI. Click the icon in the address bar, allow MIDI, and reload. |
| It works but drops out | Shorten the wires, or change `TOF_WIRE.setClock(1000000)` to `400000` in the firmware and reflash. |
| Left/right or up/down is reversed | Change `FLIP_X` or `FLIP_Y` in the firmware and reflash. |
| The edge of the grid stays lit with no hand | Something within 60 cm is in view, such as a shelf or lamp. Aim away from it, or lower `FAR_MM` in the firmware. |
| macOS says the disk wasn't ejected properly | Harmless: the drive is read-only. |

## Reference

### Firmware settings

These are at the top of [`firmware/tof_midi/tof_midi.ino`](firmware/tof_midi/tof_midi.ino):

| Setting | What it does |
|---|---|
| `NEAR_MM`, `FAR_MM` | Active range (default 60–600 mm) |
| `IGNORE_MM` | Anything closer is ignored (default 25 mm), so reflections off the case window don't count as a hand |
| `FLIP_X`, `FLIP_Y` | Mirror the grid to match how the sensor is mounted |
| `BOOT_MODE` | Start in 8×8 (0) or 4×4 fast mode (1). The synth can switch it anyway. |
| `SMOOTH_MS` | Smoothing of the hand position: higher is steadier but laggier |
| `SYNTH_URL` | The page that the drive's file opens |

The firmware also supports the Adafruit QT Py RP2040, with the sensor on its STEMMA QT port. Select that board when flashing.

### MIDI messages

Any software can use the controller, not just this synth.

| Channel | CC | Direction | Meaning |
|---|---|---|---|
| 2 | 0–63 | device → host | Nearness of each pixel, row by row from the top. 0 is nothing, 127 is nearest. In fast mode each 4×4 zone fills a 2×2 block, so there are always 64 values. |
| 1 | 20 / 21 / 22 | device → host | Hand X (0 = left), Y (0 = bottom), Z (0 = none, 127 = near) |
| 16 | 102 | device → host | Current mode (0 = 8×8 @ 15 Hz, 1 = 4×4 @ 60 Hz), sent on change and every 500 ms |
| 16 | 102 | host → device | Switch mode |

Only changed values are sent, plus a rolling refresh that resends every pixel about once a second, so a page opened mid-session catches up.

### Adjusting the enclosure

All settings are at the top of [`enclosure/depthfm_box.scad`](enclosure/depthfm_box.scad). Edit one, then re-export with [OpenSCAD](https://openscad.org):

```sh
cd enclosure
openscad -D 'part="lid"'  -o lid.stl  depthfm_box.scad
openscad -D 'part="base"' -o base.stl depthfm_box.scad
```

| If | Change |
|---|---|
| The lid won't close over the cable, or the cable slides freely | `flat_t` (cable thickness, default 1.8 mm), or `clamp_bite` (how hard the lid squeezes it) |
| The cable is wider than the slot | `flat_w` (default 5.5 mm) |
| The lid is too tight or too loose | `fit` (clearance per side, default 0.1 mm), or `bead` (snap strength, default 0.55 mm) |
| You need more room inside | `base_extra` (makes only the base taller; the lid stays the same) |
| The sensor pegs are too tight or too loose | `peg_d` (default 3.0 mm, for 3.3 mm holes) |

### Developing the synth

The synth is a single file, [`synth/index.html`](synth/index.html). Web MIDI only works on `https://` or `localhost` pages, so serve it rather than opening the file directly:

```sh
cd synth && python3 -m http.server 8000   # then open http://localhost:8000
```

The hosted copy is served by GitHub Pages from this repo's `main` branch, and it updates on every push. If you host it somewhere else, point `SYNTH_URL` in the firmware at the new address and reflash.
