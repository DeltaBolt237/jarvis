# JARVIS: a snap-activated voice assistant

Snap three times near a wrist-worn ESP32-S3, feel a buzz, ask a question, and hear the answer.
The snap is detected on the device; all language understanding happens in the cloud.

```
 Wristband (XIAO ESP32S3 Sense)          Phone              Backend (your laptop, for free)
 ┌───────────────────────────┐                             ┌────────────────────────────────┐
 │ mic ─► snap cascade        │                             │ Whisper small.en  (local, free)│
 │       (gate, veto, 3 snaps)│  WAV ─► hotspot ─► HTTPS ─► │ Claude + tools    (the only    │
 │ buzz ─► record 16 kHz WAV  │                             │   calendar, memory  paid part) │
 │ play ◄──────────────────── │ ◄── spoken answer (WAV) ─── │ Kokoro-82M TTS    (local, free)│
 └───────────────────────────┘                             └────────────────────────────────┘
```

**Where to start:** [`docs/status.md`](docs/status.md) shows what's proven, what needs your
Claude key, and what needs the hardware. [`docs/running.md`](docs/running.md) has every command.

## Layout

```
backend/     FastAPI, one endpoint: POST /v1/ask (WAV in, WAV out)
  app/         main (HTTP) · pipeline (stt→brain→tts) · brain (Claude tool loop)
               stt/tts → voice/ (local Whisper, Kokoro, Piper) · tools/ (calendar, memory)
  scripts/     fetch_models · bench_voice · eval_calendar (M7 gate) · google_oauth
  tests/       contract, brain loop, tools, audio. No models, no API calls, no cost
firmware/    PlatformIO, Arduino core 3.3.12 (pinned)
  lib/snapcore/  the snap cascade as pure C++: runs on the ESP32 AND the laptop
  src/           audio · recorder · motion · net · play · ui · main (v1 state machine)
  src/apps/      one tiny app per milestone gate (m0_blink … m9_play)
  test/          native unit tests (detector, WAV format)
  tools/         replay (run the detector over WAV files) · serial_wav · gen_certs
docs/        contract · status ledger · run guide · learning briefs (brief-NN-*.md)
```

## Principles (from the handoff)

- **The device is expensive to change, so it stays dumb.** It knows one endpoint: send bytes,
  receive bytes, play bytes. Every backend error is also playable audio.
- **Cascade detectors from cheap to expensive.** The always-on stage must cost almost nothing.
- **Don't advance past a failing gate.** Every milestone has an observation that proves it.
- **Secrets live only in the backend.** The device holds `DEVICE_TOKEN` and nothing else.

JARVIS is separate from CIVIL: no shared code, build config or state.
