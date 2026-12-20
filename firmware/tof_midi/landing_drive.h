// landing_drive.h — a tiny read-only USB drive that holds one file, "Open Depth FM.html",
// which redirects to the hosted synth. Plug in, open the drive, double-click.
//
// The disk is a 16-sector FAT12 image built in RAM at boot (sectors 0-3 hold data, the rest read as zeros):
//   0 boot sector · 1 FAT · 2 root directory (volume label + long-filename entry) · 3 the HTML file

#pragma once
#include <Adafruit_TinyUSB.h>

namespace landing {

const uint32_t SECTORS = 16, SECTOR = 512;
const char VOLUME[12] = "DEPTH FM   ";             // 11 chars, space-padded: the drive's name
const char LONG_NAME[] = "Open Depth FM.html";
const char SHORT_NAME[12] = "OPENDE~1HTM";        // 8.3 fallback, 11 chars
const uint16_t FAT_DATE = ((2026 - 1980) << 9) | (12 << 5) | 19;  // 2026-12-19
const uint16_t FAT_TIME = 12 << 11;                               // 12:00

Adafruit_USBD_MSC msc;
uint8_t disk[4][SECTOR];

inline void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
inline void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }

inline void build(const char *url) {
  memset(disk, 0, sizeof disk);

  // --- boot sector (BPB) ---
  uint8_t *b = disk[0];
  const uint8_t jmp[3] = {0xEB, 0x3C, 0x90};
  memcpy(b, jmp, 3);
  memcpy(b + 3, "MSDOS5.0", 8);
  put16(b + 11, SECTOR);  // bytes per sector
  b[13] = 1;              // sectors per cluster
  put16(b + 14, 1);       // reserved sectors
  b[16] = 1;              // number of FATs
  put16(b + 17, 16);      // root dir entries (one sector)
  put16(b + 19, SECTORS); // total sectors
  b[21] = 0xF8;           // media: fixed disk
  put16(b + 22, 1);       // sectors per FAT
  put16(b + 24, 1);       // sectors per track
  put16(b + 26, 1);       // heads
  b[36] = 0x80;           // drive number
  b[38] = 0x29;           // extended boot signature
  put32(b + 39, 0xDE97F00D);
  memcpy(b + 43, VOLUME, 11);
  memcpy(b + 54, "FAT12   ", 8);
  b[510] = 0x55; b[511] = 0xAA;

  // --- FAT: entries 0 and 1 reserved, cluster 2 (the file) = end of chain ---
  const uint8_t fat[5] = {0xF8, 0xFF, 0xFF, 0xFF, 0x0F};
  memcpy(disk[1], fat, 5);

  // --- the file: a redirect page ---
  char *html = (char *)disk[3];
  int len = snprintf(html, SECTOR,
    "<!DOCTYPE html><meta charset=\"utf-8\"><title>Depth FM</title>"
    "<meta http-equiv=\"refresh\" content=\"0;url=%s\">"
    "<p>Opening Depth FM&hellip; If nothing happens, <a href=\"%s\">click here</a>. "
    "Use Chrome or Edge.</p>\n", url, url);
  if (len >= (int)SECTOR) len = SECTOR - 1;  // URL too long; keep it under ~180 chars

  // --- root directory ---
  uint8_t *d = disk[2];
  memcpy(d, VOLUME, 11); d[11] = 0x08;       // entry 0: volume label
  put16(d + 22, FAT_TIME); put16(d + 24, FAT_DATE);

  uint8_t sum = 0;                           // checksum of the 8.3 name, ties LFN entries to it
  for (int i = 0; i < 11; i++) sum = ((sum & 1) << 7) + (sum >> 1) + (uint8_t)SHORT_NAME[i];

  // Long filename: 13 UTF-16 chars per entry, stored last-chunk-first. 18 chars → 2 entries.
  const int n = strlen(LONG_NAME), parts = (n + 12) / 13;
  static const uint8_t slot[13] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
  for (int p = 0; p < parts; p++) {
    uint8_t *e = d + 32 * (1 + p);
    int seq = parts - p;                     // entry 1 holds the last chunk
    e[0] = seq | (p == 0 ? 0x40 : 0);
    e[11] = 0x0F; e[13] = sum;
    for (int k = 0; k < 13; k++) {
      int i = (seq - 1) * 13 + k;
      uint16_t ch = i < n ? (uint8_t)LONG_NAME[i] : (i == n ? 0x0000 : 0xFFFF);
      put16(e + slot[k], ch);
    }
  }

  uint8_t *f = d + 32 * (1 + parts);        // the 8.3 entry for the file
  memcpy(f, SHORT_NAME, 11);
  f[11] = 0x21;                              // read-only + archive
  put16(f + 14, FAT_TIME); put16(f + 16, FAT_DATE); put16(f + 18, FAT_DATE);
  put16(f + 22, FAT_TIME); put16(f + 24, FAT_DATE);
  put16(f + 26, 2);                          // first cluster
  put32(f + 28, len);
}

inline int32_t onRead(uint32_t lba, void *buf, uint32_t size) {
  uint8_t *out = (uint8_t *)buf;
  for (uint32_t off = 0; off < size; off += SECTOR, lba++) {
    if (lba < 4) memcpy(out + off, disk[lba], SECTOR);
    else memset(out + off, 0, SECTOR);
  }
  return size;
}
inline int32_t onWrite(uint32_t, uint8_t *, uint32_t) { return -1; }  // read-only
inline void onFlush() {}
inline bool isWritable() { return false; }  // host mounts it read-only, so the OS won't add hidden files to it

// Call before TinyUSB enumerates (i.e. before the detach/attach in setup()).
inline void begin(const char *url) {
  build(url);
  msc.setID("DepthFM", "Synth Link", "1.0");
  msc.setCapacity(SECTORS, SECTOR);
  msc.setReadWriteCallback(onRead, onWrite, onFlush);
  msc.setWritableCallback(isWritable);
  msc.setUnitReady(true);
  msc.begin();
}

}  // namespace landing
