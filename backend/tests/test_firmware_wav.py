"""Cross-boundary check: the exact WAV bytes the FIRMWARE writes (produced by
firmware/test/test_wav, compiled natively) must pass the BACKEND's validator.
Skipped if the firmware native tests haven't been run."""
from pathlib import Path

import pytest

from app.audio import validate_wav

FW_WAV = Path(__file__).resolve().parents[2] / "firmware" / ".pio" / "firmware_format.wav"


@pytest.mark.skipif(not FW_WAV.exists(), reason="run `pio test -e native` in firmware/ first")
def test_firmware_wav_passes_backend_contract():
    assert abs(validate_wav(FW_WAV.read_bytes()) - 1.0) < 1e-6
