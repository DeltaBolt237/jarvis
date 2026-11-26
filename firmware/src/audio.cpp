// PDM microphone capture (Arduino core 3.x ESP_I2S API).
//
// Mic is PDM, not standard I2S: one clock + one data line, the I2S peripheral's
// PDM-to-PCM filter does the decimation. Init pattern follows Seeed's core-3.x
// example (setPinsPdmRx + I2S_MODE_PDM_RX). PDM RX exists only on I2S port 0
// on the S3, so the port is requested explicitly.
#include "audio.h"

#include <ESP_I2S.h>

#include "config.h"
#include "pins.h"

namespace audio {
static I2SClass i2s(I2S_NUM_0);
static int gain_shift = 0;
// One-pole DC blocker: y[n] = x[n] - x[n-1] + R*y[n-1]. PDM mics carry a DC
// offset that would otherwise inflate every energy measurement.
static float dc_x1 = 0, dc_y1 = 0;
static constexpr float DC_R = 0.995f;  // ~13 Hz corner at 16 kHz

void set_gain_shift(int s) { gain_shift = s < 0 ? 0 : (s > 6 ? 6 : s); }

bool begin() {
  i2s.setPinsPdmRx(PIN_MIC_CLK, PIN_MIC_DATA);
  if (!i2s.begin(I2S_MODE_PDM_RX, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.printf("[MIC] i2s.begin FAILED (err=%d)\n", i2s.lastError());
    return false;
  }
  // Discard ~300 ms: PDM filters and the mic itself need to settle after power-up.
  int16_t junk[160];
  for (int i = 0; i < 30; ++i) i2s.readBytes((char*)junk, sizeof(junk));
  Serial.println("[MIC] PDM RX started: 16 kHz mono 16-bit, CLK=42 DATA=41");
  return true;
}

size_t read(int16_t* out, size_t n) {
  size_t got = i2s.readBytes((char*)out, n * sizeof(int16_t)) / sizeof(int16_t);
  for (size_t i = 0; i < got; ++i) {
    float x = out[i];
    float y = x - dc_x1 + DC_R * dc_y1;
    dc_x1 = x;
    dc_y1 = y;
    float g = y * (float)(1 << gain_shift);
    out[i] = (int16_t)(g > 32767.f ? 32767.f : (g < -32768.f ? -32768.f : g));
  }
  return got;
}
}  // namespace audio
