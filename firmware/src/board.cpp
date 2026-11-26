#include <Arduino.h>

#include "board.h"

bool board_boot(const char* app) {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);  // USB-CDC: wait briefly for the host
  Serial.printf("\n[BOOT] JARVIS %s  core=%s  %s rev%d  %lu MHz\n", app, ESP_ARDUINO_VERSION_STR,
                ESP.getChipModel(), ESP.getChipRevision(), (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("[BOOT] flash=%lu MB  psram=%lu bytes  free_psram=%lu  free_heap=%lu\n",
                (unsigned long)(ESP.getFlashChipSize() >> 20), (unsigned long)ESP.getPsramSize(),
                (unsigned long)ESP.getFreePsram(), (unsigned long)ESP.getFreeHeap());
  if (ESP.getPsramSize() == 0) {
    Serial.println("[BOOT] !! PSRAM NOT DETECTED. Check board_build.arduino.memory_type=qio_opi. Audio disabled.");
    return false;
  }
  return true;
}

void* psram_alloc(size_t bytes, const char* what) {
  void* p = ps_malloc(bytes);
  Serial.printf("[MEM] %s: %u bytes %s (free_psram=%lu)\n", what, (unsigned)bytes, p ? "ok" : "FAILED",
                (unsigned long)ESP.getFreePsram());
  return p;
}
