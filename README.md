# Depth FM

An 8x8 time-of-flight sensor used as a USB MIDI controller, driving a browser FM synth with Euclidean rhythms.

## Synth (`synth/index.html`)

**For players:** plug in the controller, open the **DEPTH FM** drive that appears, and double-click **Open Depth FM.html**. It opens the hosted synth at <https://deroses.github.io/depth-fm/synth/>. Use Chrome or Edge, because Safari can't read MIDI devices.

**For local development:** Web MIDI only works on `https://` or `localhost` pages, so serve the folder rather than opening the file directly:

```sh
cd synth && python3 -m http.server 8000   # then open http://localhost:8000 in Chrome
```

Without hardware, the depth grid acts as a simulated sensor: hover to move the hand, scroll to change its distance, and click to freeze it.

| Hand | Controls |
|------|----------|
| X | envelope decay, delay amount and feedback |
| Y | carrier detune, distortion drive |
| Z (closeness) | Euclidean pattern preset (closer = busier) |
| Pixels | "Scan" melody: each step plays the nearest pixel in the current column |

**Sensor** in the header picks between 8×8 at 15 Hz (more detail) and 4×4 at 60 Hz (fast mode: coarser, but four times the frame rate, so it feels tighter for percussion). The choice is remembered, and the synth tells the controller to switch, so no button is needed. It also applies to the simulated sensor, so you can hear the difference without hardware.

When the controller sends MIDI, it takes over automatically. Any MIDI keyboard's notes also play the FM voice.

## Firmware (`firmware/tof_midi/tof_midi.ino`)

Hardware: an Adafruit QT Py RP2040, a VL53L5CX breakout, and a STEMMA QT cable.

1. In Arduino IDE, add the Earle Philhower RP2040 core. Select **Adafruit QT Py RP2040**, then set **Tools → USB Stack → Adafruit TinyUSB**.
2. Install the libraries **SparkFun VL53L5CX Arduino Library** and **MIDI Library** (FortySevenEffects).
3. Flash the board. It shows up as the MIDI device "ToF MIDI".
4. It also shows up as a small read-only drive named **DEPTH FM** with one file, `Open Depth FM.html`, which redirects to `SYNTH_URL`. If you host the synth somewhere else, change `SYNTH_URL` in `tof_midi.ino`. The drive is built in `landing_drive.h`. On macOS, unplugging shows a "disk not ejected properly" notice. It's harmless, because the drive is read-only.
5. If left and right are reversed, change `FLIP_X` and `FLIP_Y`. To adjust the active range, change `NEAR_MM` and `FAR_MM`.

To change the mode the board starts in, set `BOOT_MODE`. The synth switches it live anyway.

MIDI contract:

| Channel | CC | Direction | Meaning |
|---|---|---|---|
| 2 | 0–63 | device → host | Pixel nearness, row 0 = top, 127 = nearest. In fast mode each 4×4 zone fills a 2×2 block, so it's always 64 values. |
| 1 | 20 / 21 / 22 | device → host | Blob X, Y, Z |
| 16 | 102 | device → host | Current mode (0 = 8×8 @ 15 Hz, 1 = 4×4 @ 60 Hz). Sent on every change and every 500 ms as a heartbeat. |
| 16 | 102 | host → device | Switch mode |

## Hosting (GitHub Pages)

The synth is a single static file, so GitHub Pages hosts it for free over HTTPS, which Web MIDI requires.

1. Create a **public** repository named `depth-fm` and push this folder to it. Free Pages requires a public repo.
2. On GitHub, open the repo's **Settings → Pages**. Under **Source**, choose **Deploy from a branch**, then select `main` and `/ (root)`, and save.
3. After about a minute the site is live at `https://deroses.github.io/depth-fm/`, and the synth is at `…/depth-fm/synth/`.
4. Every push to `main` redeploys automatically.

If the repo name or username changes, update `SYNTH_URL` in the firmware and reflash.
