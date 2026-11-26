"""Build a full 'day in the life' WAV to simulate the device end to end.

    .venv/bin/python scripts/make_scenario.py scenario.wav
    ../firmware/tools/replay --simulate upload.wav scenario.wav    # firmware detector + endpointer
    curl ... --data-binary @upload.wav ...                         # the contract curl (docs/running.md)

Timeline: room noise; nearby chatter (must NOT trigger); three snaps 350 ms
apart; a spoken question. Snaps use the same shape as firmware/test/synth.h.
Swap in real recordings (M1/M4) as soon as you have them — synthetic audio flatters.
"""
import io
import sys
import wave
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from app.voice import kokoro_tts  # noqa: E402

SR = 16000


def tts(text: str) -> np.ndarray:
    with wave.open(io.BytesIO(kokoro_tts.synthesize(text))) as r:
        return np.frombuffer(r.readframes(r.getnframes()), "<i2").astype(np.float64)


def snap(seed: int, amp: float = 14000) -> np.ndarray:
    r = np.random.default_rng(seed)
    t = np.arange(640) / SR
    env = np.where(t < 0.001, t / 0.001, np.exp(-(t - 0.001) / 0.008))
    return amp * env * r.uniform(-1, 1, 640)


def main(out: str, question: str = "What's on my calendar tomorrow?"):
    rng = np.random.default_rng(7)
    x = rng.uniform(-150, 150, SR * 9)
    chat = tts("Okay, so I'll pick it up at two, then we can talk.") * 0.6
    x[8000:8000 + len(chat)] += chat
    for k, at in enumerate([4.0, 4.35, 4.7]):
        i = int(at * SR)
        x[i:i + 640] += snap(k)
    q = tts(question)
    i = int(5.3 * SR)
    x[i:i + len(q)] += q
    x = np.clip(x, -32768, 32767).astype("<i2")
    with wave.open(out, "wb") as o:
        o.setnchannels(1); o.setsampwidth(2); o.setframerate(SR); o.writeframes(x.tobytes())
    print(f"wrote {out}: chatter 0.5-{0.5 + len(chat) / SR:.1f}s, snaps 4.0/4.35/4.7s, question at 5.3s")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "scenario.wav", *sys.argv[2:3])
