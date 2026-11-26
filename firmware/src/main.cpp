// JARVIS v1 — snap, snap, snap, buzz, speak, hear the answer.
//
// State machine (one loop, no RTOS tasks of our own — easier to reason about):
//   LISTEN --3 snaps--> [buzz] RECORD --speech ends--> ASK --reply--> PLAY --> LISTEN
//
// Privacy invariant (v1 success condition): no audio leaves the device until
// a confirmed trigger. The ONLY call that sends audio is net::ask(), and it is
// only reachable from the RECORD state, which is only entered on Event::Trigger.
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "config.h"
#include "motion.h"
#include "net.h"
#include "play.h"
#include "recorder.h"
#include "snapcore.h"
#include "ui.h"

static snap::Detector det;
static int16_t frame[FRAME_SAMPLES];
static bool ready = false;

static void on_motion(float ax, float ay, float az, uint32_t t, void*) { det.add_motion(ax, ay, az, t); }

void setup() {
  if (!board_boot("jarvis-v1")) return;  // no PSRAM -> do nothing (fail loud, not weird)
  ui::begin();
  bool mic = audio::begin();
  bool rec = recorder::begin();
  bool amp = play::begin();
  det.set_motion_enabled(motion::begin());  // missing accelerometer = degraded, not dead
  net::begin();
  ready = mic && rec;
  Serial.printf("[BOOT] mic=%d rec=%d amp=%d motion=%d -> %s\n", mic, rec, amp, motion::ok(),
                ready ? "LISTENING" : "DEGRADED (no mic)");
  ui::led(0.02f);  // faint glow = alive and listening
}

static void handle_trigger(uint32_t t_trigger) {
  ui::buzz(HAPTIC_TRIGGER_MS);  // local feedback FIRST, before any network activity
  ui::led(0.6f);
  Serial.printf("[SNAP] TRIGGER at %lu ms\n", (unsigned long)t_trigger);

  size_t n = recorder::record(det.gate().noise_floor());
  if (n == 0) {
    play::tone(330, 120, ui::knob());  // low blip: "didn't hear a question"
    return;
  }
  ui::led(0.25f);
  net::Reply r;
  bool got_audio = net::ask(recorder::wav(), n, &r);
  if (got_audio) {
    play::wav(r.wav, r.len, ui::knob());
  } else {
    // No audio at all = transport failure (WiFi/TLS/timeout). Two low beeps.
    play::tone(300, 150, ui::knob());
    delay(80);
    play::tone(300, 150, ui::knob());
  }
  Serial.printf("[ASK] done: status=%d round_trip=%lu ms, snap->answer %lu ms\n", r.status, (unsigned long)r.ms,
                (unsigned long)(millis() - t_trigger));
}

void loop() {
  if (!ready) { ui::update(); delay(100); return; }
  audio::read(frame, FRAME_SAMPLES);
  motion::poll(on_motion, nullptr);
  const uint32_t t = millis();
  const snap::Event ev = det.process_audio(frame, t);
  if (ev == snap::Event::Snap) {
    ui::flash(40);
    Serial.printf("[SNAP] %d/3\n", det.pattern_count());
  } else if (ev == snap::Event::Trigger) {
    handle_trigger(t);
    ui::led(0.02f);
    // Audio captured while we were busy is stale; the detector re-settles on
    // fresh frames. (I2S DMA keeps running, so drain ~100 ms.)
    for (int i = 0; i < 10; ++i) audio::read(frame, FRAME_SAMPLES);
  }
  ui::update();
}
