// M5 — motion veto + three-snap pattern (stages 1, 3, 4).
// Gate: three snaps fire the trigger; knocking the device on a table does not.
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "config.h"
#include "motion.h"
#include "snapcore.h"
#include "ui.h"

static snap::Detector det;
static int16_t frame[160];
static bool ready = false;

static void on_motion(float ax, float ay, float az, uint32_t t, void*) { det.add_motion(ax, ay, az, t); }

void setup() {
  if (!board_boot("m5_pattern")) return;
  ui::begin();
  ready = audio::begin();
  det.set_motion_enabled(motion::begin());
}

void loop() {
  if (!ready) { delay(1000); return; }
  audio::read(frame, 160);
  motion::poll(on_motion, nullptr);
  const uint32_t t = millis();
  switch (det.process_audio(frame, t)) {
    case snap::Event::Snap:
      ui::flash(60);
      Serial.printf("[SNAP] snap %d/3 t=%lu\n", det.pattern_count(), (unsigned long)det.last_candidate().t_ms);
      break;
    case snap::Event::Rejected:
      Serial.printf("[SNAP] vetoed t=%lu (impact)\n", (unsigned long)det.last_candidate().t_ms);
      break;
    case snap::Event::Trigger:
      ui::buzz(HAPTIC_TRIGGER_MS);
      ui::flash(500);
      Serial.printf("[SNAP] *** TRIGGER *** t=%lu (latency from 3rd snap onset: %lu ms)\n", (unsigned long)t,
                    (unsigned long)(t - det.last_candidate().t_ms));
      break;
    default:
      break;
  }
  ui::update();
}
