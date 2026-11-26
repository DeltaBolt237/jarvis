#include "recorder.h"

#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "config.h"
#include "endpoint.h"
#include "snapcore.h"
#include "wav.h"

namespace recorder {
static uint8_t* buf = nullptr;
static constexpr size_t MAX_SAMPLES = (size_t)SAMPLE_RATE * REC_MAX_MS / 1000;

bool begin() {
  if (!buf) buf = (uint8_t*)psram_alloc(WAV_HEADER_BYTES + MAX_SAMPLES * 2, "record buffer");
  return buf != nullptr;
}

const uint8_t* wav() { return buf; }

size_t record(float floor, uint32_t fixed_ms) {
  if (!buf) return 0;
  int16_t* pcm = (int16_t*)(buf + WAV_HEADER_BYTES);
  const size_t limit = fixed_ms ? min(MAX_SAMPLES, (size_t)(SAMPLE_RATE * fixed_ms / 1000)) : MAX_SAMPLES;
  snap::EndpointConfig ec;
  ec.min_ms = REC_MIN_MS;
  ec.trailing_ms = REC_TRAILING_MS;
  ec.no_speech_ms = REC_NO_SPEECH_MS;
  ec.max_ms = REC_MAX_MS;
  ec.speech_ratio = REC_SPEECH_RATIO;
  snap::Endpointer ep(floor, ec);
  size_t n = 0;
  while (n + FRAME_SAMPLES <= limit) {
    size_t got = audio::read(pcm + n, FRAME_SAMPLES);
    if (got == 0) break;
    n += got;
    if (fixed_ms) continue;
    // Time from samples, not millis(): exact, and testable identically off-device.
    const uint32_t el = (uint32_t)(n * 1000 / SAMPLE_RATE);
    const auto st = ep.feed(snap::TransientGate::frame_energy(pcm + n - got, got), el);
    if (st == snap::Endpointer::State::NoSpeech) { Serial.println("[MIC] no speech heard"); return 0; }
    if (st == snap::Endpointer::State::Done) break;
  }
  // Trim trailing silence (keep 200 ms) — less to upload, faster STT.
  if (!fixed_ms) {
    size_t keep = (size_t)SAMPLE_RATE * ep.trim_ms() / 1000;
    if (keep < n) n = keep;
  }
  wav_write_header(buf, n * 2, SAMPLE_RATE);
  Serial.printf("[MIC] recorded %u ms (%u bytes)\n", (unsigned)(n * 1000 / SAMPLE_RATE),
                (unsigned)(n * 2 + WAV_HEADER_BYTES));
  return n * 2 + WAV_HEADER_BYTES;
}
}  // namespace recorder
