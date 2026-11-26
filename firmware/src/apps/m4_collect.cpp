// M4 step 1 — collect a classifier dataset ON THE WRIST.
//
// Every Stage-1 ONSET (before the isolation tests, so you get the hard
// negatives too) saves a 1 s clip — 0.5 s before onset, 0.5 s after — to the
// microSD card as /m4/<ms>_<gate-verdict>.wav. Wear it all day, snap now and
// then, then label the clips (snap / clap / other_noise / background_noise)
// and upload them to Edge Impulse (see docs/m4-classifier.md).
//
// The LED is OFF in this app: GPIO21 is the SD card's chip-select.
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>

#include "audio.h"
#include "board.h"
#include "config.h"
#include "pins.h"
#include "snapcore.h"
#include "wav.h"

static constexpr int PRE = SAMPLE_RATE / 2, POST = SAMPLE_RATE / 2, RING = SAMPLE_RATE;  // 1 s ring
static int16_t* ring = nullptr;
static int16_t* clip = nullptr;
static size_t head = 0;  // next write position in the ring
static snap::TransientGate gate;
static int16_t frame[FRAME_SAMPLES];
static bool ready = false;
static uint32_t saved = 0;
static int post_left = -1;  // frames until the clip after an onset is complete
static uint32_t onset_ms = 0, onsets_seen = 0;

void setup() {
  if (!board_boot("m4_collect")) return;
  if (!SD.begin(PIN_SD_CS)) { Serial.println("[SD] mount FAILED (card inserted? FAT32?)"); return; }
  SD.mkdir("/m4");
  ring = (int16_t*)psram_alloc(RING * 2, "ring");
  clip = (int16_t*)psram_alloc((PRE + POST) * 2, "clip");
  ready = ring && clip && audio::begin();
  Serial.printf("[SD] %llu MB free\n", (SD.totalBytes() - SD.usedBytes()) >> 20);
}

static void save_clip(uint32_t passed_before) {
  // Unroll the ring: the newest RING samples, oldest first.
  for (int i = 0; i < RING; ++i) clip[i] = ring[(head + i) % RING];
  const bool passed = gate.stats().passed > passed_before;
  char path[48];
  snprintf(path, sizeof(path), "/m4/%010lu_%s.wav", (unsigned long)onset_ms, passed ? "pass" : "rej");
  File f = SD.open(path, FILE_WRITE);
  if (!f) { Serial.printf("[SD] open %s FAILED\n", path); return; }
  uint8_t h[WAV_HEADER_BYTES];
  wav_write_header(h, RING * 2, SAMPLE_RATE);
  f.write(h, sizeof(h));
  f.write((uint8_t*)clip, RING * 2);
  f.close();
  ++saved;
  Serial.printf("[SD] %s  (saved=%lu onsets=%lu)\n", path, (unsigned long)saved, (unsigned long)onsets_seen);
}

void loop() {
  if (!ready) { delay(1000); return; }
  audio::read(frame, FRAME_SAMPLES);
  for (int i = 0; i < FRAME_SAMPLES; ++i) { ring[head] = frame[i]; head = (head + 1) % RING; }
  const uint32_t t = millis();
  static uint32_t passed_at_onset = 0;
  const uint32_t onsets_before = gate.stats().onsets;
  snap::Candidate c;
  gate.process(frame, t, &c);
  if (post_left < 0 && gate.stats().onsets > onsets_before) {
    ++onsets_seen;
    onset_ms = t;
    passed_at_onset = gate.stats().passed;
    post_left = POST / FRAME_SAMPLES;
  }
  if (post_left > 0 && --post_left == 0) {
    save_clip(passed_at_onset);  // ~30 ms SD write; DMA buffers absorb it
    post_left = -1;
  }
}
