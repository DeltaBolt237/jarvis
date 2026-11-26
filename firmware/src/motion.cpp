// LSM303AGR accelerometer, register-level (no library).
//
// Why no library: it's ~6 registers. Rejected: Adafruit_LSM303_Accel — fine,
// but it hides the FIFO, and the FIFO is what makes the veto reliable: polling
// once per 10 ms loop could miss a 5 ms impact spike entirely. In stream mode
// the sensor buffers up to 32 samples at 400 Hz (80 ms) and we drain them all.
//
// Register map (LSM303AGR datasheet, accelerometer section, I2C addr 0x19):
#include "motion.h"

#include <Arduino.h>
#include <Wire.h>

#include "pins.h"

namespace motion {
static constexpr uint8_t ADDR = 0x19;
static constexpr uint8_t WHO_AM_I_A = 0x0F;   // reads 0x33
static constexpr uint8_t CTRL_REG1_A = 0x20;  // ODR + axis enable
static constexpr uint8_t CTRL_REG4_A = 0x23;  // BDU, full-scale, high-resolution
static constexpr uint8_t CTRL_REG5_A = 0x24;  // FIFO enable
static constexpr uint8_t OUT_X_L_A = 0x28;
static constexpr uint8_t FIFO_CTRL_REG_A = 0x2E;
static constexpr uint8_t FIFO_SRC_REG_A = 0x2F;
static constexpr uint8_t AUTO_INC = 0x80;     // MSB of sub-address = auto-increment
static constexpr float MG_PER_LSB = 4.0f;     // ±8 g, high-res (12-bit): 4 mg/digit
static constexpr float SAMPLE_MS = 2.5f;      // 400 Hz
static bool ok_ = false;

static bool wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

static int rd(uint8_t reg, uint8_t* buf, size_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(n > 1 ? (reg | AUTO_INC) : reg);
  if (Wire.endTransmission(false) != 0) return -1;  // repeated start
  size_t got = Wire.requestFrom((int)ADDR, (int)n);
  for (size_t i = 0; i < got; ++i) buf[i] = Wire.read();
  return (int)got;
}

bool ok() { return ok_; }

bool begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  uint8_t who = 0;
  if (rd(WHO_AM_I_A, &who, 1) != 1 || who != 0x33) {
    Serial.printf("[MOT] LSM303AGR not found at 0x19 (WHO_AM_I=0x%02X). Motion veto disabled.\n", who);
    return ok_ = false;
  }
  ok_ = wr(CTRL_REG1_A, 0x77)        // ODR=400 Hz, normal power, X/Y/Z enabled
     && wr(CTRL_REG4_A, 0xA8)        // BDU=1 | FS=±8 g | HR=1 (12-bit)
     && wr(CTRL_REG5_A, 0x40)        // FIFO_EN
     && wr(FIFO_CTRL_REG_A, 0x80);   // stream mode: oldest samples overwritten when full
  Serial.printf("[MOT] LSM303AGR %s: 400 Hz, ±8 g, FIFO stream\n", ok_ ? "ready" : "config FAILED");
  return ok_;
}

int poll(SampleFn fn, void* ctx) {
  if (!ok_) return 0;
  uint8_t src = 0;
  if (rd(FIFO_SRC_REG_A, &src, 1) != 1) return 0;
  int n = src & 0x1F;  // FSS: unread samples (0..31; OVRN bit means we fell behind)
  if (src & 0x40) n = 32;
  const uint32_t now = millis();
  for (int i = 0; i < n; ++i) {
    uint8_t b[6];
    if (rd(OUT_X_L_A, b, 6) != 6) return i;
    // 12-bit left-justified in 16 bits -> arithmetic shift right by 4.
    float ax = (int16_t)(b[0] | (b[1] << 8)) / 16 * MG_PER_LSB;
    float ay = (int16_t)(b[2] | (b[3] << 8)) / 16 * MG_PER_LSB;
    float az = (int16_t)(b[4] | (b[5] << 8)) / 16 * MG_PER_LSB;
    // Oldest sample first: reconstruct its time from the sample period.
    uint32_t t = now - (uint32_t)((n - 1 - i) * SAMPLE_MS);
    fn(ax, ay, az, t, ctx);
  }
  return n;
}
}  // namespace motion
