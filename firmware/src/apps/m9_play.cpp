// M9 — audio out. Gate: a known sound plays recognizably, then the backend's
// answer plays recognizably.
//   1. on boot: a three-note chime (known-good, generated on device)
//   2. type 'b': POST a short silent WAV to the backend. The backend answers
//      with a SPOKEN error ("I didn't hear anything") — real backend audio,
//      no speech needed. Knob = volume.
#include <Arduino.h>

#include "board.h"
#include "net.h"
#include "play.h"
#include "ui.h"
#include "wav.h"

static bool ready = false;
static uint8_t silent_wav[WAV_HEADER_BYTES + 3200];  // 100 ms of silence

void setup() {
  if (!board_boot("m9_play")) return;
  ui::begin();
  ready = play::begin();
  if (!ready) return;
  float v = ui::knob();
  play::tone(523.25f, 180, v);
  play::tone(659.25f, 180, v);
  play::tone(783.99f, 300, v);
  wav_write_header(silent_wav, 3200, 16000);
  net::begin();
  Serial.println("[PLAY] type 'b' + Enter: fetch and play a spoken reply from the backend");
}

void loop() {
  if (!ready) { delay(1000); return; }
  if (Serial.available() && Serial.read() == 'b') {
    net::Reply r;
    if (net::ask(silent_wav, sizeof(silent_wav), &r)) play::wav(r.wav, r.len, ui::knob());
  }
  ui::update();
  delay(10);
}
