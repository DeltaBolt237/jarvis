#include "ui.h"

#include <Arduino.h>

#include "pins.h"

namespace ui {
static float steady = 0;
static uint32_t flash_until = 0, buzz_until = 0;
static float knob_s = -1;

static void led_raw(float level) {
  if (level < 0) level = 0;
  if (level > 1) level = 1;
  // Perceived brightness is ~logarithmic, so square the level (cheap gamma).
  uint32_t duty = (uint32_t)(level * level * 1023.f);
  if (LED_ACTIVE_LOW) duty = 1023 - duty;
  ledcWrite(PIN_LED, duty);
}

bool begin() {
  // Core 3.x LEDC API: attach by pin (no channel numbers anymore).
  if (!ledcAttach(PIN_LED, 5000, 10)) {  // 5 kHz, 10-bit
    Serial.println("[UI] ledcAttach failed");
    return false;
  }
  led_raw(0);
  pinMode(PIN_HAPTIC, OUTPUT);
  digitalWrite(PIN_HAPTIC, LOW);
  analogReadResolution(12);
  pinMode(PIN_KNOB, INPUT);
  Serial.println("[UI] LED/knob/haptic ready");
  return true;
}

void update() {
  uint32_t now = millis();
  if (flash_until && (int32_t)(now - flash_until) >= 0) { flash_until = 0; led_raw(steady); }
  if (buzz_until && (int32_t)(now - buzz_until) >= 0) { buzz_until = 0; digitalWrite(PIN_HAPTIC, LOW); }
}

void led(float level) {
  steady = level;
  if (!flash_until) led_raw(level);
}

void flash(uint32_t ms) { flash_until = millis() + ms; led_raw(1); }

void buzz(uint32_t ms) { buzz_until = millis() + ms; digitalWrite(PIN_HAPTIC, HIGH); }

float knob() {
  // analogReadMilliVolts uses the chip's factory ADC calibration — raw counts
  // on the ESP32 are notably non-linear near the rails.
  float v = analogReadMilliVolts(PIN_KNOB) / 3300.f;
  if (v > 1) v = 1;
  knob_s = knob_s < 0 ? v : knob_s + 0.2f * (v - knob_s);  // smooth out ADC jitter
  return knob_s;
}
}  // namespace ui
