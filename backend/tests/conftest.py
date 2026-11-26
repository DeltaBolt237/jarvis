import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

FIXTURES = Path(__file__).parent / "fixtures"


@pytest.fixture(autouse=True)
def _env(monkeypatch, tmp_path):
    monkeypatch.setenv("DEVICE_TOKEN", "test-token")
    monkeypatch.setenv("JARVIS_TZ", "America/Los_Angeles")
    monkeypatch.setenv("CALENDAR_BACKEND", "fixture")
    monkeypatch.setenv("CALENDAR_FIXTURE", str(FIXTURES / "test_calendar.json"))
    monkeypatch.setenv("MEMORY_PATH", str(tmp_path / "memory.json"))
