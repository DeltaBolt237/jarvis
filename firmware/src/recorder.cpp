#include "recorder.h"

#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "config.h"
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
  const float speech_e = fmaxf(floor * REC_SPEECH_RATIO, 4.0e4f);
  size_t n = 0;
  uint32_t t0 = millis(), last_speech = 0;
  bool spoke = false;
  while (n + FRAME_SAMPLES <= limit) {
    size_t got = audio::read(pcm + n, FRAME_SAMPLES);
    if (got == 0) break;
    if (!fixed_ms) {
      const uint32_t el = millis() - t0;
      if (snap::TransientGate::frame_energy(pcm + n, got) > speech_e) { spoke = true; last_speech = el; }
      // Endpointing: stop after a pause that follows speech, or give up if the
      // user never starts talking.
      if (!spoke && el > REC_NO_SPEECH_MS) { Serial.println("[MIC] no speech heard"); return 0; }
      if (spoke && el > REC_MIN_MS && el - last_speech > REC_TRAILING_MS) { n += got; break; }
    }
    n += got;
  }
  // Trim most of the trailing silence (keep 200 ms) — less to upload, faster STT.
  if (!fixed_ms && spoke) {
    size_t keep = (size_t)SAMPLE_RATE * (last_speech + 200) / 1000;
    if (keep < n) n = keep;
  }
  wav_write_header(buf, n * 2, SAMPLE_RATE);
  Serial.printf("[MIC] recorded %u ms (%u bytes)\n", (unsigned)(n * 1000 / SAMPLE_RATE),
                (unsigned)(n * 2 + WAV_HEADER_BYTES));
  return n * 2 + WAV_HEADER_BYTES;
}
}  // namespace recorder
