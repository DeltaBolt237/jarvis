#pragma once
#include <stdint.h>

// LSM303AGR accelerometer over I2C, read straight from its registers.
namespace motion {
bool begin();
// Drain the sensor FIFO; calls fn(ax, ay, az [mg], t_ms) for each sample with a
// reconstructed timestamp. Returns samples drained.
typedef void (*SampleFn)(float ax, float ay, float az, uint32_t t_ms, void* ctx);
int poll(SampleFn fn, void* ctx);
bool ok();
}  // namespace motion
