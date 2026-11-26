// M1 — record speech and listen to it on the laptop.
// Type 'r' in the monitor, talk for 5 s; the WAV is streamed over serial as
// base64 and tools/serial_wav.py saves it. Gate: it sounds like you, not static.
//
// (Rejected for now: writing to the SD card. Serial needs no extra hardware and
// no FAT library; SD becomes worth it at M4 for long dataset collection.)
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "recorder.h"

static bool ready = false;
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void dump_base64(const uint8_t* p, size_t n) {
  char line[77];
  size_t li = 0;
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = p[i] << 16 | (i + 1 < n ? p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
    line[li++] = B64[(v >> 18) & 63];
    line[li++] = B64[(v >> 12) & 63];
    line[li++] = i + 1 < n ? B64[(v >> 6) & 63] : '=';
    line[li++] = i + 2 < n ? B64[v & 63] : '=';
    if (li >= 76) { line[li] = 0; Serial.println(line); li = 0; }
  }
  if (li) { line[li] = 0; Serial.println(line); }
}

void setup() {
  if (!board_boot("m1_record")) return;
  ready = audio::begin() && recorder::begin();
  Serial.println("[MIC] type 'r' + Enter to record 5 s");
}

void loop() {
  if (!ready) { delay(1000); return; }
  if (Serial.available() && Serial.read() == 'r') {
    Serial.println("[MIC] recording 5 s... talk now");
    size_t n = recorder::record(0, 5000);
    Serial.printf("[MIC] WAV BEGIN %u\n", (unsigned)n);
    dump_base64(recorder::wav(), n);
    Serial.println("[MIC] WAV END");
  }
  delay(10);
}
