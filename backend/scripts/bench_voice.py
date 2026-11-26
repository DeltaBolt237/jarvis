"""Benchmark the free local voice stack: TTS speaks, STT listens, compare.

Round-trip design: text -> TTS -> WAV -> STT -> text. If the words survive,
both halves work; the timings say what each costs on *this* CPU.
Run:  .venv/bin/python scripts/bench_voice.py
"""
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

SENTENCES = [
    "What's on my calendar tomorrow afternoon?",
    "You have a dentist appointment at two thirty, then a call with Dana at four.",
]


def timed(fn, *a, n=3):
    fn(*a)  # warm-up: first call pays model-load / JIT costs; real requests won't
    t = time.perf_counter()
    for _ in range(n):
        out = fn(*a)
    return out, (time.perf_counter() - t) / n


def main():
    from app import audio
    from app.voice import kokoro_tts, piper_tts, whisper_stt

    print("== TTS (seconds to synthesize; audio length in brackets) ==")
    wavs = {}
    for name, fn in [("piper", piper_tts.synthesize), ("kokoro", kokoro_tts.synthesize)]:
        for s in SENTENCES:
            wav, dt = timed(fn, s)
            dur = audio.validate_wav(wav)
            print(f"{name:7s} {dt:5.2f}s  [{dur:4.1f}s audio]  RTF={dt/dur:.2f}  {s[:40]}")
            wavs[(name, s)] = wav

    print("\n== STT (seconds to transcribe the kokoro audio) ==")
    for size in ["base.en", "small.en", "distil-large-v3.5", "large-v3-turbo"]:
        stt = whisper_stt.WhisperSTT(size)
        for s in SENTENCES:
            text, dt = timed(stt.transcribe, wavs[("kokoro", s)], n=2)
            print(f"{size:18s} {dt:5.2f}s  -> {text}")


if __name__ == "__main__":
    main()
