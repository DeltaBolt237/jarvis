// M2 — knob and LED. Gate: turning the knob visibly changes the LED.
// A deliberately easy win that proves the edit-build-flash loop.
#include <Arduino.h>

#include "board.h"
#include "pins.h"
#include "ui.h"

void setup() {
  board_boot("m2_knob");
  ui::begin();
}

void loop() {
  float k = ui::knob();
  ui::led(k);
  static uint32_t last = 0;
  if (millis() - last > 200) {
    last = millis();
    Serial.printf("[UI] knob=%.3f (%lu mV)\n", k, (unsigned long)analogReadMilliVolts(PIN_KNOB));
  }
  ui::update();
  delay(5);
}
