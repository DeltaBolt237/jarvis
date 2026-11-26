# M0: the microphone returns silence or garbage. Now what?

**Method first:** run Seeed's own *unmodified* microphone example for core 3.x
before debugging any of our code. If Seeed's example also fails, the problem is
hardware or setup. If Seeed's works and ours doesn't, the bug is in our code.
That one step turns a big search into a 5-minute split.

Work through the list below **in order**. It's ordered by likelihood, not by effort.

| # | Suspect | How to check | Fix |
|---|---|---|---|
| 1 | **I2S API ≠ core version** | Boot banner prints `core=3.3.12`. Our code uses the 3.x `ESP_I2S.h` API. Seeed's *2.x* example (`I2S.h`, `I2S.setAllPins`) won't compile here, and a mismatch in the other direction compiles but records silence. | Use the 3.x example. Keep `platform = platformio/espressif32@8.0.0` pinned. |
| 2 | **PSRAM off** | Boot banner `psram=` must be about 8 MB (8388608). | The board JSON sets `qio_opi`; if it reads 0, check you're on `seeed_xiao_esp32s3`. |
| 3 | **Sense board not seated** | Everything else works but the mic doesn't. | Align the B2B connector and press until it clicks. |
| 4 | **Mic-disable pads cut** | Look at the expansion board under magnification: Seeed's docs say cutting the thin traces disables the mic (and frees D11/D12). | Bridge them with solder. |
| 5 | **Wrong mode or pins** | Must be PDM RX (not standard I2S) on CLK=GPIO42, DATA=GPIO41, on I2S port 0. | `src/audio.cpp` / `include/pins.h`. |
| 6 | Dead hardware | Least likely. | INMP441 I2S mic ($4) from the shopping list. |

## What the m0_mic output tells you

- **Exact zeros for 3 s**: the app prints a warning. PDM isn't clocking. Suspect 1, 3, 4 or 5.
- **A constant non-zero value**: DC with no signal. The DC blocker removes it, so `level_db` stays near 0. Same suspects.
- **Noise that doesn't respond to your voice**: suspect pins (5) or a damaged mic.
- **`level_db` about 20–35 quiet, 50–70 talking**: **M0 gate passed.** If it's quiet but clearly
  tracking your voice, raise `audio::set_gain_shift()` and re-check the detector thresholds against
  M1 recordings.
