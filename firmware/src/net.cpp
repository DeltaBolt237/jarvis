// WiFi + the single HTTPS POST to the backend.
//
// The firmware knows exactly one endpoint and one behaviour: send bytes,
// receive bytes, play bytes. Every server-side failure is ALSO audio, so there
// is no error-branching here beyond "did any audio arrive".
#include "net.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

#include "board.h"
#include "certs.h"
#include "config.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h missing — copy secrets.h.example. Building with placeholders."
#include "secrets.h.example"
#endif

namespace net {
static uint8_t* reply_buf = nullptr;

bool begin() {
  WiFi.mode(WIFI_STA);
  // Modem sleep between beacons: cuts idle radio current a lot, costs a little
  // latency on the first packet. Right trade for an always-on wearable.
  WiFi.setSleep(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("[NET] joining '%s'...\n", WIFI_SSID);
  return true;
}

int rssi() { return WiFi.RSSI(); }

bool ensure() {
  if (WiFi.status() == WL_CONNECTED) return true;
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_CONNECT_MS) delay(50);
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[NET] WiFi connect FAILED (status=%d)\n", WiFi.status());
    WiFi.reconnect();
    return false;
  }
  // RSSI: ~-50 great, -70 usable, -80 marginal. Measure this in the WORN
  // position before blaming the backend for timeouts (body attenuates 2.4 GHz).
  Serial.printf("[NET] connected ip=%s rssi=%d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

bool ask(const uint8_t* wav, size_t len, Reply* out) {
  *out = Reply();
  if (!reply_buf) reply_buf = (uint8_t*)psram_alloc(REPLY_MAX_BYTES, "reply buffer");
  if (!reply_buf) { out->status = -10; return false; }
  if (!ensure()) { out->status = -1; return false; }

  NetworkClientSecure tls;
  tls.setCACert(ROOT_CA_PEM);  // real certificate validation — never setInsecure()
  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setConnectTimeout(8000);
  String url = String(BACKEND_URL) + "/v1/ask";
  if (!http.begin(tls, url)) { out->status = -2; return false; }
  http.addHeader("Authorization", String("Bearer ") + DEVICE_TOKEN);
  http.addHeader("Content-Type", "audio/wav");
  http.addHeader("X-Device-Id", DEVICE_ID);
  const char* keep[] = {"X-Error", "X-Transcript", "X-Reply-Text"};
  http.collectHeaders(keep, 3);

  uint32_t t0 = millis();
  Serial.printf("[NET] POST %s (%u bytes)\n", url.c_str(), (unsigned)len);
  int code = http.POST((uint8_t*)wav, len);
  out->status = code;
  if (code <= 0) {
    Serial.printf("[NET] request failed: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }
  out->error = http.header("X-Error");
  out->transcript = http.header("X-Transcript");
  out->reply_text = http.header("X-Reply-Text");

  // Read the body into PSRAM. Content-Length is set by the backend.
  int expected = http.getSize();
  NetworkClient* s = http.getStreamPtr();
  size_t got = 0;
  uint32_t last = millis();
  // Keep reading while bytes are buffered even if the server already closed the
  // connection — otherwise a fast close truncates the end of the answer.
  while ((http.connected() || s->available()) && (expected < 0 || got < (size_t)expected) &&
         got < REPLY_MAX_BYTES) {
    size_t avail = s->available();
    if (avail) {
      got += s->readBytes(reply_buf + got, min(avail, (size_t)(REPLY_MAX_BYTES - got)));
      last = millis();
    } else if (millis() - last > 5000) {
      Serial.println("[NET] body read stalled");
      break;
    } else {
      delay(1);
    }
  }
  http.end();
  out->wav = reply_buf;
  out->len = got;
  out->ms = millis() - t0;
  Serial.printf("[NET] %d  %u/%d bytes in %u ms  err='%s'\n", code, (unsigned)got, expected, (unsigned)out->ms,
                out->error.c_str());
  Serial.printf("[NET] heard: %s\n[NET] said:  %s\n", out->transcript.c_str(), out->reply_text.c_str());
  return got > 44;
}
}  // namespace net
