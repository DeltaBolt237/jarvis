// M0 step 1 — prove the toolchain: build, flash, blink, and print board facts.
// Gate: LED blinks once a second and the monitor shows PSRAM size > 0.
#include <Arduino.h>

#include "pins.h"

void setup() {
  Serial.begin(115200);
  delay(1500);  // USB-CDC: give the host a moment to open the port
  pinMode(PIN_LED, OUTPUT);
  Serial.printf("[BOOT] JARVIS m0_blink  core=%s  chip=%s rev%d  cpu=%lu MHz\n", ESP_ARDUINO_VERSION_STR,
                ESP.getChipModel(), ESP.getChipRevision(), (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("[BOOT] flash=%lu MB  psram=%lu bytes  free_heap=%lu\n", (unsigned long)(ESP.getFlashChipSize() >> 20),
                (unsigned long)ESP.getPsramSize(), (unsigned long)ESP.getFreeHeap());
  if (ESP.getPsramSize() == 0) Serial.println("[BOOT] !! PSRAM NOT DETECTED — audio buffers will fail");
}

void loop() {
  static bool on = false;
  on = !on;
  digitalWrite(PIN_LED, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW);
  Serial.printf("[LED] %s\n", on ? "on" : "off");
  delay(500);
}
