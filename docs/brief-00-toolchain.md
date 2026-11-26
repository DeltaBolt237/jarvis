# Brief 00: toolchain and firmware structure (pre-hardware)

*Status: everything compiles. **The M0 gate, a mic that responds to your voice, is not observed.**
This brief covers only what the toolchain work taught. The microphone half comes after the board is on the desk.*

## 1. Lexicon

**Toolchain / cross-compilation.** The compiler runs on the laptop (x86/ARM) but produces machine
code for the ESP32-S3's Xtensa CPU. PlatformIO downloads that cross-compiler plus the
Arduino core. *Where:* `platformio.ini`.

**Arduino core version.** The ESP32 "Arduino" layer is Espressif's library on top of ESP-IDF.
**Core 2.x and 3.x have different I2S APIs**: 2.x `I2S.h`, 3.x `ESP_I2S.h` with
`setPinsPdmRx`. *Breaks if wrong:* the build can succeed and still record silence.
*Where:* the pinned `platform = platformio/espressif32@8.0.0` (core 3.3.12, printed in every boot banner).

**PDM vs PCM; I2S vs I2C.** The mic outputs **PDM**, a 1-bit stream at MHz rates. The I2S
peripheral's filter converts it to **PCM**: 16-bit samples at 16 kHz, what WAV files hold.
**I2S** is the audio bus (the mic and the amp); **I2C** is the slow control bus (the
accelerometer). One letter apart, unrelated jobs. That's the canonical interview trap.

**SRAM vs PSRAM.** About 320 KB of fast internal RAM usable by our code (the build prints it) vs 8 MB of slower external PSRAM. Audio buffers
(256 KB recording, 960 KB reply) only fit in PSRAM, so they come from `ps_malloc`, allocated
once at boot, never in the audio path.

**HAL (hardware abstraction layer).** `I2SClass`, `Wire`, `ledcWrite`: library calls that hide
registers. The accelerometer deliberately skips its HAL library, and that's where register maps get learned (M5).

## 2. Decision record

**Pinned an exact platform version** instead of "latest". Constraint: the I2S API differs between
cores and the failure is silent. Re-run M0 before ever bumping it.

**Mic on I2S port 0, amp on port 1, chosen explicitly.** On the ESP32-S3 only port 0 can do PDM
receive. With auto-allocation, whichever started first would take port 0. If that's the amp, the
mic fails at boot. *Found by:* reading the installed `ESP_I2S.h` instead of trusting memory.

**One firmware app per milestone** (`m0_mic` … `m9_play`, then `jarvis`). When a gate fails, the
newest thing is the only suspect.

**`lib_ldf_mode = chain`, with network libs listed explicitly.** `deep+` failed to find `Network.h`
(the library's registered name is `Networking`). Tried three modes and kept the one that builds.
*Lesson:* when a build tool "can't find" something that exists, check its *name* as the tool sees it.

**Haptic moved D8 → D7.** D8 (GPIO7) is the microSD card's SPI clock on the Sense board, found
by reading the installed `pins_arduino.h`. D6 was rejected because the bootloader drives UART0 TX at
power-on, which would buzz the motor every boot.

## 3. Interview answers

**"Your mic records silence. Where do you start?"**
"Run the vendor's unmodified example first. That splits my code from the hardware in five minutes.
If theirs works, I diff our init against theirs, starting with the core version, because the 2.x
and 3.x I2S APIs differ and a mismatch fails silently."

## 4. What I can now debug

- **Read the installed source, not the internet.** Core version, `ESP_I2S.h`, and the variant pin file
  are on disk under `~/.platformio/packages/`. They're the ground truth for *your* build.
- **Pin conflicts are found by listing every user of a pin** (LED vs SD chip-select on GPIO21,
  haptic vs SD clock on GPIO7), not by noticing them later.

## Honest edges

Nothing here has touched hardware. Pins marked `VERIFY` in `include/pins.h` must be checked against
Seeed's published pinout before wiring.
