// tof_midi.ino — VL53L5CX 8x8 ToF sensor → class-compliant USB MIDI controller
//
// Board:   Adafruit QT Py RP2040 (Earle Philhower "Raspberry Pi Pico/RP2040" core)
//          Tools → USB Stack → "Adafruit TinyUSB"
// Sensor:  any VL53L5CX breakout on the STEMMA QT / Qwiic port
// Libs:    "SparkFun VL53L5CX Arduino Library", "MIDI Library" (FortySevenEffects),
//          "Adafruit TinyUSB Library" (bundled with the core)
//
// MIDI contract (the browser synth in ../../synth expects exactly this):
//   ch 2, CC 0..63     pixel nearness, row-major, row 0 = top, 0 = nothing, 127 = nearest
//   ch 1, CC 20/21/22  blob X (0 left..127 right), Y (0 bottom..127 top), Z (0 none..127 near)
// Only changed values are sent, so a still scene produces almost no traffic.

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
const uint16_t NEAR_MM    = 60;    // this close or closer → 127
const uint16_t FAR_MM     = 600;   // farther than this → 0 (ignored)
const uint8_t  RANGING_HZ = 15;    // 15 Hz is the VL53L5CX maximum in 8x8 mode
const bool     FLIP_X     = true;  // ST's zone order is mirrored; flip to taste for your mounting
const bool     FLIP_Y     = false;
const float    SMOOTH     = 0.4;   // blob smoothing: 0 = raw, 0.9 = very smooth/laggy

// ---------------- globals ----------------
Adafruit_USBD_MIDI usb_midi;
MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usb_midi, MIDI);
SparkFun_VL53L5CX imager;
VL53L5CX_ResultsData results;

uint8_t lastPix[64];
uint8_t lastX = 255, lastY = 255, lastZ = 255;
float sx = 64, sy = 64, sz = 0;

static void sendIfChanged(uint8_t ch, uint8_t cc, uint8_t v, uint8_t &last) {
  if (v != last) { MIDI.sendControlChange(cc, v, ch); last = v; }
}

static uint8_t nearness(int i) {
  if (results.nb_target_detected[i] == 0) return 0;
  uint8_t st = results.target_status[i];
  if (st != 5 && st != 9) return 0;                 // 5/9 = valid range per ST UM2884
  int16_t d = results.distance_mm[i];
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
  landing::begin(SYNTH_URL);
  // re-enumerate so the host sees the MIDI + drive interfaces if USB came up before setup()
  if (TinyUSBDevice.mounted()) { TinyUSBDevice.detach(); delay(10); TinyUSBDevice.attach(); }

  Serial.begin(115200);
  memset(lastPix, 255, sizeof lastPix);

  // QT Py RP2040's STEMMA QT port is the second I2C bus (SDA1=GP22, SCL1=GP23)
  Wire1.setSDA(22);
  Wire1.setSCL(23);
  Wire1.begin();
  Wire1.setClock(1000000);   // 1 MHz makes the ~86 KB sensor firmware upload take ~1-2 s

  Serial.println("Uploading VL53L5CX firmware...");
  if (!imager.begin(0x29, Wire1)) {
    Serial.println("Sensor not found — check the STEMMA QT cable.");
    while (true) delay(1000);
  }
  imager.setResolution(8 * 8);
  imager.setRangingFrequency(RANGING_HZ);
  imager.startRanging();
  Serial.println("Ranging.");
}

void loop() {
  MIDI.read();  // drain host → device messages
  if (!imager.isDataReady() || !imager.getRangingData(&results)) return;

  // 1) pixels, re-oriented to row 0 = top, col 0 = left
  uint8_t px[64];
  for (int r = 0; r < 8; r++) {
    for (int c = 0; c < 8; c++) {
      int dr = FLIP_Y ? 7 - r : r, dc = FLIP_X ? 7 - c : c;
      px[dr * 8 + dc] = nearness(r * 8 + c);
    }
  }
  for (int i = 0; i < 64; i++) sendIfChanged(PIXEL_CH, i, px[i], lastPix[i]);

  // 2) blob: weighted centroid of pixels within 20% of the nearest one
  uint8_t maxV = 0;
  for (int i = 0; i < 64; i++) if (px[i] > maxV) maxV = px[i];
  float z = 0;
  if (maxV >= 20) {
    float th = maxV * 0.8f, wx = 0, wy = 0, w = 0;
    for (int i = 0; i < 64; i++) {
      float k = px[i] - th;
      if (k > 0) { wx += (i % 8) * k; wy += (i / 8) * k; w += k; }
    }
    float x = wx / w / 7.0f * 127.0f, y = (1.0f - wy / w / 7.0f) * 127.0f;
    sx = sx * SMOOTH + x * (1 - SMOOTH);
    sy = sy * SMOOTH + y * (1 - SMOOTH);
    z = maxV;
  }
  sz = sz * SMOOTH + z * (1 - SMOOTH);   // X/Y hold their last value when the hand leaves

  sendIfChanged(BLOB_CH, CC_X, (uint8_t)(sx + 0.5f), lastX);
  sendIfChanged(BLOB_CH, CC_Y, (uint8_t)(sy + 0.5f), lastY);
  sendIfChanged(BLOB_CH, CC_Z, sz < 1 ? 0 : (uint8_t)(sz + 0.5f), lastZ);
}
