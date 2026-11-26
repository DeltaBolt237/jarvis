// Audio out via the MAX98357A: it takes standard I2S (BCLK, LRCLK, DIN) and
// contains its own DAC + class-D amp. Standard I2S here, NOT PDM — the mic and
// the amp speak different flavours of the same peripheral. Port 1 is used so
// port 0 stays free for the PDM mic (the only port with PDM RX on the S3).
//
// The amp needs a 4–8 Ω speaker; it cannot drive earbuds (see TRRS/PDM path in docs).
#include "play.h"

#include <ESP_I2S.h>

#include "config.h"
#include "pins.h"
#include "wav.h"

namespace play {
static I2SClass i2s(I2S_NUM_1);
static bool ok_ = false;

bool begin() {
  i2s.setPins(PIN_AMP_BCLK, PIN_AMP_LRC, PIN_AMP_DIN);
  ok_ = i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
  Serial.printf("[PLAY] MAX98357A I2S %s (BCLK=%d LRC=%d DIN=%d)\n", ok_ ? "ready" : "FAILED", PIN_AMP_BCLK,
                PIN_AMP_LRC, PIN_AMP_DIN);
  return ok_;
}

void pcm(const int16_t* s, size_t n, float volume) {
  if (!ok_) return;
  // Gain staging: software volume scales samples before the amp. The amp's own
  // gain is fixed by its GAIN pin (9 dB default) — set that once in hardware.
  // Never fully silent: an unwired/floating knob reads ~0 and "no sound" would
  // send you debugging the amp. Range is MIN_VOLUME..1.
  constexpr float MIN_VOLUME = 0.15f;
  const float v = volume < 0 ? 0 : (volume > 1 ? 1 : volume);
  const float g = MIN_VOLUME + (1 - MIN_VOLUME) * v;
  int16_t chunk[256];
  for (size_t i = 0; i < n;) {
    size_t m = min((size_t)256, n - i);
    for (size_t k = 0; k < m; ++k) chunk[k] = (int16_t)(s[i + k] * g);
    i2s.write((uint8_t*)chunk, m * 2);
    i += m;
  }
}

static void silence(uint32_t ms) {
  static const int16_t z[160] = {0};
  for (uint32_t t = 0; t < ms; t += 10) i2s.write((uint8_t*)z, sizeof(z));
}

bool wav(const uint8_t* buf, size_t len, float volume) {
  WavInfo w;
  if (!wav_parse(buf, len, &w)) { Serial.println("[PLAY] not a WAV"); return false; }
  if (w.rate != SAMPLE_RATE || w.channels != 1 || w.bits != 16) {
    Serial.printf("[PLAY] unsupported format %lu Hz %u ch %u bit\n", (unsigned long)w.rate, w.channels, w.bits);
    return false;
  }
  Serial.printf("[PLAY] %u ms at volume %.2f\n", (unsigned)(w.data_bytes / 32), volume);
  silence(30);  // lead-in avoids clipping the first syllable / start-up pop
  pcm((const int16_t*)w.data, w.data_bytes / 2, volume);
  silence(60);  // flush the DMA buffers so the tail isn't cut off
  return true;
}

void tone(float hz, uint32_t ms, float volume) {
  int16_t buf[160];
  uint32_t n = 0;
  for (uint32_t t = 0; t < ms; t += 10) {
    for (int i = 0; i < 160; ++i, ++n) buf[i] = (int16_t)(12000 * sinf(2 * PI * hz * n / SAMPLE_RATE));
    pcm(buf, 160, volume);
  }
}
}  // namespace play
