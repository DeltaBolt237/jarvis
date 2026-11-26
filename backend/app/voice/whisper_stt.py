"""Local Whisper (OpenAI's open-weight model) via faster-whisper / CTranslate2.

Free: the weights are MIT-licensed and run on this machine. No API, no key, no bill.
"""
import io
import wave

import numpy as np
from faster_whisper import WhisperModel


class WhisperSTT:
    def __init__(self, model_size: str = "small.en", threads: int = 0):
        # int8 quantization: ~4x less memory and ~2x faster on CPU than float32,
        # with negligible accuracy loss for short English commands.
        self.model = WhisperModel(model_size, device="cpu", compute_type="int8", cpu_threads=threads)

    def transcribe(self, wav: bytes) -> str:
        with wave.open(io.BytesIO(wav), "rb") as w:
            pcm = w.readframes(w.getnframes())
        # faster-whisper wants float32 in [-1, 1] at 16 kHz — exactly our contract rate.
        x = np.frombuffer(pcm, dtype="<i2").astype(np.float32) / 32768.0
        segments, _ = self.model.transcribe(
            x,
            language="en",
            beam_size=1,               # greedy: much faster, fine for one short question
            vad_filter=True,           # drop leading/trailing silence before decoding
            condition_on_previous_text=False,
        )
        return " ".join(s.text.strip() for s in segments).strip()
