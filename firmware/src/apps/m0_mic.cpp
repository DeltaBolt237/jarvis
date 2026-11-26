// M0 step 2 — is the microphone alive?
// Gate: the Serial Plotter (or `pio device monitor`) shows a loudness curve that
// clearly rises when you talk and falls when you stop.
//
// IMPORTANT: run SEEED'S OWN unmodified example first (wiki: "XIAO ESP32S3
// Sense microphone", the core-3.x version). It bisects "my code is wrong" from
// "the hardware is broken" in five minutes. This app is the same init sequence
// plus a DC blocker and a dB readout.
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "snapcore.h"

static int16_t frame[160];
static bool ready = false;

void setup() {
  if (!board_boot("m0_mic")) return;
  ready = audio::begin();
}

void loop() {
  if (!ready) { delay(1000); return; }
  audio::read(frame, 160);
  float e = snap::TransientGate::frame_energy(frame, 160);
  float db = 10 * log10f(e + 1);  // dBFS-ish (0 dB = 1 LSB^2): ~25 quiet room, ~60+ speech
  int16_t peak = 0;
  for (int i = 0; i < 160; ++i) peak = max(peak, (int16_t)abs(frame[i]));
  static uint32_t n = 0;
  if (++n % 5 == 0) Serial.printf("level_db:%.1f peak:%d\n", db, peak);  // Serial Plotter format
  // All-zero or constant output = PDM not clocking (wrong core API / pins / seating).
  static uint32_t zero_frames = 0;
  zero_frames = (peak == 0) ? zero_frames + 1 : 0;
  if (zero_frames == 300) Serial.println("[MIC] !! 3 s of exact zeros: see docs/m0-mic-diagnostics.md");
}
