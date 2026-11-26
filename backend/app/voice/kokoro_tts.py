"""Kokoro-82M TTS (Apache-2.0, runs locally via ONNX). Best quality of the free options."""
import os
from functools import lru_cache
from pathlib import Path

import numpy as np
from kokoro_onnx import Kokoro

from ..audio import pcm16_to_wav, resample_pcm16

MODELS = Path(__file__).resolve().parents[2] / "models"


@lru_cache(maxsize=1)
def _kokoro() -> Kokoro:
    return Kokoro(str(MODELS / "kokoro-v1.0.onnx"), str(MODELS / "voices-v1.0.bin"))


def synthesize(text: str) -> bytes:
    voice = os.environ.get("KOKORO_VOICE", "am_michael")
    samples, rate = _kokoro().create(text, voice=voice, speed=1.05, lang="en-us")
    pcm = (np.clip(samples, -1.0, 1.0) * 32767).astype("<i2").tobytes()
    return pcm16_to_wav(resample_pcm16(pcm, rate))  # 24 kHz -> 16 kHz contract
