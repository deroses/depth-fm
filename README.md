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

## Enclosure (concept, not yet modeled)

A two-piece PLA box that snaps together. The **lid holds the sensor** behind an open window, and the **base holds the QT Py**. The USB cable exits through a hole split along the seam, so closing the box clamps the cable in place. There's no grommet and no glue.

Side section:

```
             ╲  35° chamfer  ╱        ← open window, no cover; the chamfer keeps
              ╲             ╱           the walls out of the sensor's view
   ┌───────────╲───────────╱────────┐
   │   ┌───────────────────────┐    │  ← lid: sensor board in a pocket under the top
   │   │   VL53L5CX breakout   │    │
   │   └──┬────────────────────┘    │
   │      │ STEMMA QT cable         │    (folds as the lid opens)
   ├┄┄┄┄┄┄│┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┤  ← seam: lid skirt snaps over the base lip
 ══╪══╗   │                         │
   │  ║ ┌─┴───────────┐             │  ← base: QT Py in a cradle
   │  ╚═╡ QT Py RP2040│             │
   │  ● └─────────────┘             │
   └────────────────────────────────┘
  ══  USB cable, clamped in the seam
  ●   strain-relief post: the cable wraps around it before the plug,
      so a yank pulls on the box, not on the USB-C port
```

Top view of the lid:

```
   ┌────────────────────────┐
   │                        │
   │        ┌──────┐        │
   │        │ ▒▒▒▒ │        │  ← window right over the sensor chip
   │        └──────┘        │
   │                        │
   └───────────◯────────────┘
               ↑ cable exits through a hole split along the seam
```

### Key decisions

- **Open window, no cover.** PLA blocks the sensor's infrared, and a clear cover reflects light back into the sensor, which then needs calibration. Make the window about 9 × 6 mm right at the sensor and chamfer it outward at 35°. The sensor sees a 45° cone (63° across the diagonal), so the chamfer keeps the box walls out of its view. Keep the sensor as close under the opening as you can. **Print the lid in matte black** so stray light inside the box doesn't bounce into the sensor.
- **Split cable hole.** Each half has a semicircular notch about 0.4 mm smaller than the cable, so the cable is squeezed when the box closes. The USB-C plug never has to fit through the hole: plug the cable in first, then close the box around it.
- **Strain relief.** The QT Py's USB-C port is surface-mounted and will tear off if someone yanks the cable. Inside the base, route the cable around a post, or through a short S-shaped channel, before the plug. Then a pull loads the box, not the port.
- **A right-angle USB-C cable** makes the box shorter and the cable route simpler.
- **Snap fit.** The lid has a skirt that overlaps a lip on the base, with two cantilever tabs on the long sides. PLA is brittle, so keep the tabs about 1.2 mm thick and 8–10 mm long with a 0.5 mm catch. Add a small pry slot so the box can be opened to reflash or recover the board, which needs the BOOT button.
- **Four small rubber feet** keep it from sliding while you play.

### Size (estimate, measure before modeling)

| Part | Size |
|---|---|
| QT Py RP2040 | 21.8 × 17.8 mm |
| VL53L5CX breakout | Depends on the brand. SparkFun's is 25.4 × 25.4 mm, so measure yours. |
| Inside the box | about 30 × 30 mm floor, 16–18 mm tall |
| Outside the box | about 36 × 36 × 22 mm with 2 mm walls |

### Measure when the parts arrive

- [ ] Sensor board width, length, mounting holes, and the chip's position on the board (the window must sit right over the chip)
- [ ] Which side of the QT Py the STEMMA QT connector is on, and how much room the cable bend needs
- [ ] USB cable diameter, and the plug's size and bend if it's a right-angle cable
- [ ] With the board flashed and running, check where the box walls start to show up in the depth image. Hold a card at the planned window edge, and if the outer pixels read "near" with no hand present, the window or chamfer is too tight.

### Print settings

- PLA, 0.2 mm layers, 3 walls, no supports
- Lid: print upside down (top face on the bed). The 35° chamfer prints without support.
- Base: print open side up
- Print a test ring of the cable notch first to tune the clamp fit
