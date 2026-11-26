# Running JARVIS

Everything runs on your laptop for free, except Claude. Claude is the one paid
service, and the only secret besides the device token.

## 1. Backend (laptop)

```bash
cd backend
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
scripts/fetch_models.sh               # Kokoro + Piper, ~420 MB; Whisper downloads itself on first start
cp .env.example .env                  # then edit .env:
                                      #   DEVICE_TOKEN  -> python -c "import secrets; print(secrets.token_urlsafe(32))"
                                      #   ANTHROPIC_API_KEY
                                      #   JARVIS_TZ     -> e.g. America/Los_Angeles
.venv/bin/uvicorn app.main:app --port 8000
```

Startup loads Whisper and Kokoro (a few seconds) so the first question isn't slow.

### Free pipe test (no Claude, no cost)

`BRAIN=echo .venv/bin/uvicorn app.main:app --port 8000` makes the backend repeat what it heard.
This proves audio in, speech-to-text, text-to-speech, and audio out. It is not the M6 gate.

### The M6 gate (the handoff's curl)

Record a question at 16 kHz mono, for example with `sox -d -r 16000 -c 1 -b 16 test_question.wav`, then:

```bash
curl -X POST http://localhost:8000/v1/ask \
  -H "Authorization: Bearer $DEVICE_TOKEN" \
  -H "Content-Type: audio/wav" \
  -H "X-Device-Id: dev-laptop" \
  --data-binary @test_question.wav \
  --output reply.wav -D headers.txt
```

`headers.txt` contains `X-Transcript`, `X-Reply-Text`, and a `Server-Timing` line that splits the time into stt/brain/tts.
Play `reply.wav`. If it answers sensibly, the whole brain works.

### The M7 gate (roughly 5–15¢ per run on Sonnet 5.5)

```bash
CALENDAR_BACKEND=fixture .venv/bin/python scripts/eval_calendar.py          # text in
CALENDAR_BACKEND=fixture .venv/bin/python scripts/eval_calendar.py --audio  # through local TTS -> STT first
```

If Sonnet scores 10/10, run it again with `JARVIS_MODEL=claude-haiku-5-5` (about 20× cheaper, and faster).
Choose by the score, not by the price alone.

### Real Google Calendar

Follow the steps in `scripts/google_oauth.py`'s docstring. They are free and need no billing account.
Run it on the laptop; it opens a browser.

### Reaching the backend from the wristband (free)

The ESP32 needs HTTPS with a real certificate. A Cloudflare quick tunnel gives you one with no account:

```bash
brew install cloudflared          # or see Cloudflare's docs for your OS
cloudflared tunnel --url http://localhost:8000
```

Put the printed `https://….trycloudflare.com` URL into `firmware/include/secrets.h`.
Quick-tunnel URLs change every restart; a named tunnel (free account) keeps a fixed URL.

## 2. Firmware

```bash
pip install platformio
cd firmware
cp include/secrets.h.example include/secrets.h    # hotspot SSID/password, DEVICE_TOKEN, tunnel URL
pio run -e m0_blink -t upload && pio device monitor
```

Climb the ladder one env at a time: `m0_blink`, `m0_mic`, `m1_record`, `m2_knob`, `m3_gate`,
`m4_collect`, `m5_pattern`, `m8_net`, `m9_play`, `jarvis`. **Before wiring anything, check every
`VERIFY` line in `include/pins.h` against Seeed's pinout.**

## 3. Tests (free, no hardware)

```bash
cd backend && .venv/bin/python -m pytest -q
cd firmware && pio test -e native
```
