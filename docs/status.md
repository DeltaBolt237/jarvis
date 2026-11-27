# Status ledger: what is proven, and how

Rule from the handoff: **do not declare a milestone done without observing its gate.**
This file separates three kinds of claims:

- **Verified here**: observed in the cloud dev box with a command you can re-run.
- **Needs your Claude key**: the code exists; the gate needs a real Claude call (costs money).
- **Needs hardware**: the code compiles; the gate is physical and has not been observed.

Last updated: end of the first overnight session.

## Milestones

| # | Milestone | State | Evidence / what's left |
|---|---|---|---|
| M0 | Toolchain + mic proven | **Needs hardware** | Toolchain verified: all 10 device envs build on `espressif32@8.0.0` / core 3.3.12. Mic unproven. Run `m0_blink`, then **Seeed's own example**, then `m0_mic`. See [m0-mic-diagnostics.md](m0-mic-diagnostics.md). |
| M1 | Record and listen | Needs hardware | `m1_record` + `tools/serial_wav.py`. The WAV format is verified both ways (see below). |
| M2 | Knob and LED | Needs hardware | `m2_knob` builds. |
| M3 | Stage 1 gate | **Logic verified**, gate needs hardware | 32 native tests (detector, endpointer, WAV); every Stage 1 rule is mutation-checked. `tools/sweep`: 99.5–100% trigger rate across snap loudness, decay ≤ 12 ms and room noise ≤ 1500. Speech false-positive replay: 0 candidates on 24 held-out TTS files. The real gate is a day of wear. |
| M4 | Classifier | Needs data | `m4_collect` saves on-wrist clips to SD. Plan: [m4-classifier.md](m4-classifier.md). Build it only if M3's false-positive count says so. |
| M5 | Motion veto + pattern | **Logic verified**, gate needs hardware | Native tests: knock-with-impact vetoed, far impact ignored, 3 snaps trigger, 2 or slow ones don't, trigger < 500 ms after 3rd snap. `m5_pattern` builds. |
| M6 | Backend full chain | **PASSED** (on the owner's laptop) | Spoken "What day of the week is it today?" was transcribed exactly; Claude (Sonnet 5.5) answered "Today is Thursday, November 26th." (correct, so the date and timezone injection works). Laptop timings: STT 1.14 s, Claude 2.55 s, TTS 0.93 s, **server total 4.62 s**. Free voice-only run: 2.15 s. |
| M7 | Calendar tool | **Logic verified**, gate needs key | Fixture calendar + tool loop tested with a scripted fake Claude. `scripts/eval_calendar.py` is the gate (10 questions, about $0.10–0.30 per run on Opus 5.5). Real Google Calendar needs `scripts/google_oauth.py` on your laptop. |
| M8 | Device talks to backend | Needs hardware | `m8_net` builds. TLS validates against ISRG and GTS roots (covers Cloudflare Tunnel and ngrok). WAV bytes cross-checked in tests. |
| M9 | Audio out | Needs hardware + amp | `m9_play`: chime, then a real spoken error from the backend (no speech needed). |
| M10 | Full chain = **v1** | Needs all of the above | `jarvis` env (`src/main.cpp`). |
| M11 | Memory | Logic verified, gate needs key | `remember` tool + JSON store; a test shows a remembered fact reaches the next request's system prompt. |
| M12 | Wearable + battery | Needs hardware | Nothing to build in software yet. |

## End-to-end simulation (everything except mic, speaker and Claude)

`backend/scripts/make_scenario.py` builds a 9 s scenario: room noise, nearby chatter, three snaps,
a spoken question. `firmware/tools/replay --simulate` runs the **firmware's** detector and
endpointer over it and writes the WAV the device would upload. Result: chatter ignored (11
onsets rejected), trigger 90 ms after the 3rd snap, 2.4 s recording of exactly the question. The
backend (echo brain) transcribed it word for word: *"What's on my calendar tomorrow?"*, 1.6 s for STT + TTS.

## v1 success conditions

| Condition | Where it stands |
|---|---|
| 3 snaps trigger at least 9 in 10 | Needs hardware. Pattern logic tested; thresholds are starting guesses. |
| ≤ 1 false trigger per 8 h | Needs a day of wear. Speech replay: 0 per 2.7 min of plosive-heavy TTS (weak evidence; synthetic). |
| Trigger within 500 ms of 3rd snap | Logic: **90 ms** measured on synthetic snaps (decay ~30 ms + 60 ms post-quiet; the 50 ms veto window overlaps). Asserted < 500 in tests. Measure on device from serial timestamps. |
| Model + buffers fit | Full firmware: 7.6% of internal RAM, 10% of flash. Record buffer 256 KB and reply buffer 960 KB, both in PSRAM. No TinyML model yet. |
| First audible word ≤ 6 s | Laptop, measured: **4.62 s server-side** (STT 1.14 + Claude 2.55 + TTS 0.93). That leaves ~1.4 s for WiFi, the tunnel and the start of playback. Tight but inside. Levers if needed: `STT_MODEL=base.en` and `TTS_ENGINE=piper` (each about −0.8 s). Confirm on device with a stopwatch at M10. |
| 10 scripted calendar Qs correct | `scripts/eval_calendar.py`, needs the key. |
| No audio leaves before trigger | By construction: `net::ask()` is reachable only from `handle_trigger()` (src/main.cpp). Still to do: code review + idle network capture. |
| ≥ 8 h on battery | Needs hardware (M12). |

## Recording endpointing

`lib/snapcore/endpoint.*`, 7 native tests. TTS replay: a 0.9 s thinking pause after a short lead-in is kept; the cost is that short questions end 0.6 s later.

## Re-run everything that can run without hardware or money

```bash
cd backend && .venv/bin/python -m pytest -q          # contract, brain loop, tools, audio
cd firmware && pio test -e native                    # detector + WAV format
cd firmware && make -C tools replay sweep && tools/sweep
tools/replay --gate-only your_recordings/*.wav      # false positives on real audio
tools/replay --endpoint your_questions/*.wav       # where recording would stop
```
