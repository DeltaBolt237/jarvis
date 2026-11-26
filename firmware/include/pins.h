// Every pin in one place. Uses the XIAO variant's D-names (D0..D10), which the
// core maps to GPIOs, rather than raw GPIO numbers.
//
// RULE (handoff): before wiring ANYTHING, check each line marked VERIFY against
// Seeed's published XIAO ESP32S3 (Sense) pinout + schematic. Do not trust this
// file, or memory, over the vendor document.
#pragma once
#include <Arduino.h>

// --- Onboard PDM microphone (Sense expansion board) — confirmed by Seeed ---
constexpr int PIN_MIC_CLK  = 42;  // GPIO42 = PDM CLK
constexpr int PIN_MIC_DATA = 41;  // GPIO41 = PDM DATA

// --- Built-in user LED (GPIO21, ACTIVE LOW) ---
// Known conflict: on the Sense board GPIO21 is also the SD card chip-select.
// Don't use the SD card and the LED in the same build.
constexpr int PIN_LED = LED_BUILTIN;
constexpr bool LED_ACTIVE_LOW = true;

// --- Potentiometer wiper (ends to 3V3 and GND) ---  VERIFY: D0 is an ADC1 pin
// (ADC1, not ADC2: ADC2 is unusable while WiFi is on).
constexpr int PIN_KNOB = D0;

// --- LSM303AGR accelerometer, I2C (STEMMA QT) ---  VERIFY: board's default SDA/SCL
constexpr int PIN_I2C_SDA = SDA;  // D4
constexpr int PIN_I2C_SCL = SCL;  // D5

// --- MAX98357A I2S amplifier ---  VERIFY all three; avoid D4/D5 (I2C) and D0 (knob)
constexpr int PIN_AMP_BCLK = D1;
constexpr int PIN_AMP_LRC  = D2;  // a.k.a. WS / LRCLK
constexpr int PIN_AMP_DIN  = D3;
constexpr int PIN_AMP_SD   = -1;  // optional shutdown pin; -1 = tied high (always on)

// --- Haptic: coin motor through an NPN/MOSFET driver (never drive it from the pin directly) ---  VERIFY
// D7 (GPIO44, UART0 RX). Not D8-D10: those are the Sense board's microSD SPI
// lines (SCK=7 MISO=8 MOSI=9, CS=21). Not D6 (UART0 TX): the ROM bootloader
// prints on it at power-on, which would buzz the motor on every boot.
constexpr int PIN_HAPTIC = D7;

// --- microSD on the Sense board (SPI) — used only by the M4 data-collection app ---
constexpr int PIN_SD_CS = 21;  // shared with the LED! (the known conflict)
