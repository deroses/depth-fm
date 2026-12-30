// tof_midi.ino — VL53L5CX 8x8 ToF sensor → class-compliant USB MIDI controller
//
// Board:   Seeed XIAO RP2040 or Adafruit QT Py RP2040
//          (Earle Philhower "Raspberry Pi Pico/RP2040" core)
//          Tools → USB Stack → "Adafruit TinyUSB"
// Sensor:  any VL53L5CX breakout. QT Py: STEMMA QT / Qwiic port.
//          XIAO: SDA → D8, SCL → D10, power → 3V3, GND → GND (all on the same side as 3V3/GND)
// Libs:    "SparkFun VL53L5CX Arduino Library", "MIDI Library" (FortySevenEffects),
//          "Adafruit TinyUSB Library" (bundled with the core)
//
// MIDI contract (the browser synth in ../../synth expects exactly this):
//   ch 2, CC 0..63     pixel nearness, row-major, row 0 = top, 0 = nothing, 127 = nearest
//   ch 1, CC 20/21/22  blob X (0 left..127 right), Y (0 bottom..127 top), Z (0 none..127 near)
//   ch 16, CC 102      mode: 0 = 8x8 @ 15 Hz, 1 = fast 4x4 @ 60 Hz
//                      device → host: sent on every change and every 500 ms as a heartbeat
//                      host → device: switches the mode
// Pixels are always sent as 64 CCs. In fast mode each 4x4 zone fills a 2x2 block of the 8x8 grid,
// so receivers don't need to know the mode. Only changed values are sent, plus a slow rolling refresh.

#include <Wire.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include <SparkFun_VL53L5CX_Library.h>
#include "landing_drive.h"

// ---------------- config ----------------
// Where the hosted synth lives. The board also shows up as a small USB drive named "DEPTH FM"
// with one file, "Open Depth FM.html", that opens this URL.
const char     SYNTH_URL[] = "https://deroses.github.io/depth-fm/synth/";

const uint8_t  PIXEL_CH   = 2;
const uint8_t  BLOB_CH    = 1;
const uint8_t  CC_X = 20, CC_Y = 21, CC_Z = 22;
const uint16_t IGNORE_MM  = 25;    // closer than this is ignored: reflections off the case window, not a hand
const uint16_t NEAR_MM    = 60;    // this close or closer → 127
const uint16_t FAR_MM     = 600;   // farther than this → 0 (ignored)
const uint8_t  CONFIG_CH  = 16;
const uint8_t  CC_MODE    = 102;   // CC 102-119 are undefined in the MIDI spec, so free to use
const uint8_t  BOOT_MODE  = 0;     // 0 = 8x8 @ 15 Hz, 1 = 4x4 @ 60 Hz (the synth can switch it live)
const uint32_t HEARTBEAT_MS = 500;
const bool     FLIP_X     = true;  // ST's zone order is mirrored; flip to taste for your mounting
const bool     FLIP_Y     = false;
const float    SMOOTH_MS  = 75;    // blob smoothing time constant: 0 = raw, higher = smoother/laggier.
                                   // Time-based, so it feels the same at 15 Hz and 60 Hz.

struct Mode { uint8_t side; uint8_t hz; };
const Mode MODES[2] = { {8, 15}, {4, 60} };   // each is the VL53L5CX maximum for that resolution

// Sensor I2C bus and pins, per board
#if defined(ARDUINO_SEEED_XIAO_RP2040)
  // On the XIAO, Wire is the RP2040's I2C1. D8 = GP2 (I2C1 SDA), D10 = GP3 (I2C1 SCL): same side of
  // the board as 3V3/GND, so all four wires go on one edge. (D4/D5 = GP6/GP7 would also work.)
  #define TOF_WIRE Wire
  const uint8_t TOF_SDA = 2, TOF_SCL = 3;
#else
  #define TOF_WIRE Wire1           // QT Py RP2040's STEMMA QT port is the second I2C bus
  const uint8_t TOF_SDA = 22, TOF_SCL = 23;
#endif

// ---------------- globals ----------------
Adafruit_USBD_MIDI usb_midi;
MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usb_midi, MIDI);
SparkFun_VL53L5CX imager;
VL53L5CX_ResultsData results;

uint8_t lastPix[64];
uint8_t lastX = 255, lastY = 255, lastZ = 255;
float sx = 64, sy = 64, sz = 0;
uint8_t mode = BOOT_MODE, wantMode = BOOT_MODE;
uint32_t lastFrameMs = 0, lastBeatMs = 0;

static void onControlChange(byte ch, byte cc, byte v) {
  if (ch == CONFIG_CH && cc == CC_MODE && v < 2) wantMode = v;   // applied in loop(), outside the MIDI callback
}

static bool applyMode(uint8_t m) {
  imager.stopRanging();
  bool ok = imager.setResolution(MODES[m].side * MODES[m].side) &&
            imager.setRangingFrequency(MODES[m].hz);
  imager.startRanging();
  if (ok) mode = m;
  Serial.printf("Mode %ux%u @ %u Hz %s\n", MODES[m].side, MODES[m].side, MODES[m].hz, ok ? "on" : "FAILED");
  sendCC(CONFIG_CH, CC_MODE, mode);
  lastBeatMs = millis();
  return ok;
}

// Write one CC straight into the USB MIDI buffer and report whether it fit. MIDI.sendControlChange
// drops messages silently when the buffer is full, which happens when a hand enters or leaves and
// dozens of pixels change in one frame; those pixels then stayed stale in the synth.
static bool sendCC(uint8_t ch, uint8_t cc, uint8_t v) {
  const uint8_t pkt[4] = { 0x0B, (uint8_t)(0xB0 | (ch - 1)), cc, v };  // cable 0, CIN 0xB = control change
  for (int tries = 0; tries < 8; tries++) {
    if (tud_midi_n_packet_write(0, pkt)) return true;
    if (!TinyUSBDevice.mounted()) return false;
    TinyUSBDevice.task();       // let the host drain the buffer, then retry
    delayMicroseconds(250);
  }
  return false;                 // still full: the caller keeps the old value and retries next frame
}
static void sendIfChanged(uint8_t ch, uint8_t cc, uint8_t v, uint8_t &last) {
  if (v != last && sendCC(ch, cc, v)) last = v;
}

static uint8_t nearness(int i) {
  if (results.nb_target_detected[i] == 0) return 0;
  uint8_t st = results.target_status[i];
  if (st != 5 && st != 9) return 0;                 // 5/9 = valid range per ST UM2884
  int16_t d = results.distance_mm[i];
  if (d < IGNORE_MM) return 0;
  if (d <= NEAR_MM) return 127;
  if (d >= FAR_MM) return 0;
  return (uint8_t)(127L * (FAR_MM - d) / (FAR_MM - NEAR_MM));
}

void setup() {
  if (!TinyUSBDevice.isInitialized()) TinyUSBDevice.begin(0);
  TinyUSBDevice.setProductDescriptor("ToF MIDI");
  usb_midi.setStringDescriptor("ToF MIDI");
  MIDI.begin(MIDI_CHANNEL_OMNI);
  MIDI.turnThruOff();
  MIDI.setHandleControlChange(onControlChange);
  landing::begin(SYNTH_URL);
  // re-enumerate so the host sees the MIDI + drive interfaces if USB came up before setup()
  if (TinyUSBDevice.mounted()) { TinyUSBDevice.detach(); delay(10); TinyUSBDevice.attach(); }

  Serial.begin(115200);
  memset(lastPix, 255, sizeof lastPix);

  TOF_WIRE.setSDA(TOF_SDA);
  TOF_WIRE.setSCL(TOF_SCL);
  TOF_WIRE.begin();
  TOF_WIRE.setClock(1000000);   // 1 MHz makes the ~86 KB sensor firmware upload take ~1-2 s

  Serial.println("Uploading VL53L5CX firmware...");
  if (!imager.begin(0x29, TOF_WIRE)) {
    Serial.println("Sensor not found — check the sensor wiring.");
    while (true) delay(1000);
  }
  imager.setResolution(MODES[mode].side * MODES[mode].side);
  imager.setRangingFrequency(MODES[mode].hz);
  imager.startRanging();
  Serial.println("Ranging.");
}

void loop() {
  while (MIDI.read()) {}  // host → device messages (mode changes)
  if (wantMode != mode) { if (!applyMode(wantMode)) wantMode = mode; }
  if (millis() - lastBeatMs >= HEARTBEAT_MS) {
    sendCC(CONFIG_CH, CC_MODE, mode);   // heartbeat: tells the synth we're alive, and the mode
    lastX = lastY = lastZ = 255;        // and resend the hand position next frame
    lastBeatMs = millis();
  }
  if (!imager.isDataReady() || !imager.getRangingData(&results)) return;

  // 1) pixels, re-oriented to row 0 = top, col 0 = left, always as an 8x8 grid
  const int n = MODES[mode].side, k = 8 / n;   // k = how many 8x8 cells one zone covers per side
  uint8_t px[64];
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      int dr = FLIP_Y ? n - 1 - r : r, dc = FLIP_X ? n - 1 - c : c;
      uint8_t v = nearness(r * n + c);
      for (int i = 0; i < k; i++)
        for (int j = 0; j < k; j++) px[(dr * k + i) * 8 + dc * k + j] = v;
    }
  }
  // Resend 4 pixels every frame even if unchanged, so the whole grid refreshes about once a second:
  // a page loaded mid-session, or any message the host missed, catches up on its own.
  static uint8_t refreshAt = 0;
  for (int k = 0; k < 4; k++) lastPix[(refreshAt + k) % 64] = 255;
  refreshAt = (refreshAt + 4) % 64;
  for (int i = 0; i < 64; i++) sendIfChanged(PIXEL_CH, i, px[i], lastPix[i]);

  // 2) blob: weighted centroid of pixels within 20% of the nearest one
  uint8_t maxV = 0;
  for (int i = 0; i < 64; i++) if (px[i] > maxV) maxV = px[i];
  uint32_t now = millis();
  float dt = lastFrameMs ? (float)(now - lastFrameMs) : 1000.0f / MODES[mode].hz;
  lastFrameMs = now;
  float keep = SMOOTH_MS > 0 ? expf(-dt / SMOOTH_MS) : 0;   // share of the old value kept this frame
  float z = 0;
  if (maxV >= 20) {
    float th = maxV * 0.8f, wx = 0, wy = 0, w = 0;
    for (int i = 0; i < 64; i++) {
      float k = px[i] - th;
      if (k > 0) { wx += (i % 8) * k; wy += (i / 8) * k; w += k; }
    }
    float x = wx / w / 7.0f * 127.0f, y = (1.0f - wy / w / 7.0f) * 127.0f;
    sx = sx * keep + x * (1 - keep);
    sy = sy * keep + y * (1 - keep);
    z = maxV;
  }
  sz = sz * keep + z * (1 - keep);   // X/Y hold their last value when the hand leaves

  sendIfChanged(BLOB_CH, CC_X, (uint8_t)(sx + 0.5f), lastX);
  sendIfChanged(BLOB_CH, CC_Y, (uint8_t)(sy + 0.5f), lastY);
  sendIfChanged(BLOB_CH, CC_Z, sz < 1 ? 0 : (uint8_t)(sz + 0.5f), lastZ);
}
