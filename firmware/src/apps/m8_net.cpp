// M8 — the device talks to the backend. THE CONTRACT FREEZES WHEN THIS PASSES.
// Type 'r': record 4 s, POST it to /v1/ask over HTTPS through the phone hotspot.
// Gate: the device logs a 200 and the expected number of bytes back.
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "net.h"
#include "recorder.h"
#include "wav.h"

static bool ready = false;

void setup() {
  if (!board_boot("m8_net")) return;
  ready = audio::begin() && recorder::begin();
  net::begin();
  net::ensure();
  Serial.println("[NET] type 'r' + Enter: record 4 s and ask the backend");
}

void loop() {
  if (!ready) { delay(1000); return; }
  if (Serial.available() && Serial.read() == 'r') {
    size_t n = recorder::record(0, 4000);
    net::Reply r;
    bool ok = net::ask(recorder::wav(), n, &r);
    WavInfo w;
    bool parsed = ok && wav_parse(r.wav, r.len, &w);
    Serial.printf("[NET] GATE: status=%d bytes=%u wav=%s (%u Hz, %u ms)  rssi=%d\n", r.status, (unsigned)r.len,
                  parsed ? "valid" : "INVALID", (unsigned)w.rate, (unsigned)(w.data_bytes / 32), net::rssi());
  }
  delay(10);
}
