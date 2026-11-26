#pragma once
#include <Arduino.h>

// WiFi join (phone hotspot) + the ONE request the device ever makes: POST /v1/ask.
namespace net {
bool begin();          // start WiFi (non-blocking connect)
bool ensure();         // block until connected or WIFI_CONNECT_MS; logs RSSI
int rssi();

struct Reply {
  int status = 0;          // HTTP status, or <0 for transport errors
  uint8_t* wav = nullptr;  // PSRAM buffer owned by net (reused across calls)
  size_t len = 0;
  String error, transcript, reply_text;
  uint32_t ms = 0;         // round-trip time
};
// wav must be a complete WAV file (header + PCM). Returns true if any audio
// came back (including spoken errors, which are playable by design).
bool ask(const uint8_t* wav, size_t len, Reply* out);
}  // namespace net
