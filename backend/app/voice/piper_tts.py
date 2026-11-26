"""Piper TTS (MIT/GPL, runs locally). Fastest option; less natural than Kokoro."""
import io
import wave
from functools import lru_cache
from pathlib import Path

from piper import PiperVoice

from ..audio import pcm16_to_wav, resample_pcm16

MODELS = Path(__file__).resolve().parents[2] / "models"


@lru_cache(maxsize=1)
def _voice(name: str = "en_US-lessac-medium") -> PiperVoice:
    return PiperVoice.load(str(MODELS / f"{name}.onnx"))


def synthesize(text: str) -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        _voice().synthesize_wav(text, w)
    with wave.open(io.BytesIO(buf.getvalue()), "rb") as r:
        rate, pcm = r.getframerate(), r.readframes(r.getnframes())
    return pcm16_to_wav(resample_pcm16(pcm, rate))  # 22.05 kHz -> 16 kHz contract
