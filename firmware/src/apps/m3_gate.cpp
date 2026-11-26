// M3 — Stage 1 transient gate ONLY (no classifier, no motion, no pattern).
// Gate: snapping flashes the LED; speaking normally does not.
// Then WEAR IT FOR A DAY: every candidate is logged with a timestamp, and a
// summary prints every minute. The false-positive count decides whether
// Stage 2 (TinyML) is worth building.
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "snapcore.h"
#include "ui.h"

static snap::Detector det;
static int16_t frame[160];
static bool ready = false;

void setup() {
  if (!board_boot("m3_gate")) return;
  ui::begin();
  ready = audio::begin();
  det.set_motion_enabled(false);  // stage 1 alone
}

void loop() {
  if (!ready) { delay(1000); return; }
  audio::read(frame, 160);
  const uint32_t t = millis();
  if (det.process_audio(frame, t) == snap::Event::Candidate) {
    const auto& c = det.last_candidate();
    ui::flash(120);
    Serial.printf("[SNAP] cand t=%lu ratio=%.1f dur=%dms floor=%.0f\n", (unsigned long)c.t_ms, c.peak_ratio,
                  c.dur_frames * 10, det.gate().noise_floor());
  }
  static uint32_t last = 0;
  if (t - last >= 60000) {
    last = t;
    Serial.printf("[SNAP] minute=%lu candidates=%lu floor=%.0f\n", (unsigned long)(t / 60000),
                  (unsigned long)det.stats().candidates, det.gate().noise_floor());
  }
  ui::update();
}
