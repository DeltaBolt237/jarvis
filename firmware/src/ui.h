#pragma once
#include <stdint.h>

// LED (PWM brightness), potentiometer (ADC), haptic motor. Non-blocking.
namespace ui {
bool begin();
void update();                       // call every loop: ends haptic pulses / LED flashes
void led(float level);               // 0..1 steady brightness
void flash(uint32_t ms);             // full brightness for ms, then back to steady level
void buzz(uint32_t ms);              // haptic pulse
float knob();                        // 0..1, smoothed
}  // namespace ui
