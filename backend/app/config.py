"""All configuration comes from environment variables, read in one place.

Why one module: when something misbehaves in production the first question is
"what config was it running with?" — one file answers that.
"""
import os
from dataclasses import dataclass, field
from pathlib import Path

from dotenv import load_dotenv

BACKEND_DIR = Path(__file__).resolve().parent.parent
load_dotenv(BACKEND_DIR / ".env")
# Hugging Face model downloads over plain HTTPS (must be set before huggingface_hub imports).
os.environ.setdefault("HF_HUB_DISABLE_XET", "1")


def _env(name: str, default: str = "") -> str:
    return os.environ.get(name, default).strip()


@dataclass(frozen=True)
class Settings:
    device_token: str = field(default_factory=lambda: _env("DEVICE_TOKEN"))
    brain: str = field(default_factory=lambda: _env("BRAIN", "claude"))  # claude | echo (pipe test)
    model: str = field(default_factory=lambda: _env("JARVIS_MODEL", "claude-sonnet-5-5"))
    effort: str = field(default_factory=lambda: _env("JARVIS_EFFORT", "low"))
    stt_model: str = field(default_factory=lambda: _env("STT_MODEL", "small.en"))
    tts_engine: str = field(default_factory=lambda: _env("TTS_ENGINE", "kokoro"))
    timezone: str = field(default_factory=lambda: _env("JARVIS_TZ", "UTC"))
    calendar_backend: str = field(default_factory=lambda: _env("CALENDAR_BACKEND", "google"))
    calendar_fixture: Path = field(
        default_factory=lambda: BACKEND_DIR / _env("CALENDAR_FIXTURE", "tests/fixtures/test_calendar.json")
    )
    google_client_id: str = field(default_factory=lambda: _env("GOOGLE_CLIENT_ID"))
    google_client_secret: str = field(default_factory=lambda: _env("GOOGLE_CLIENT_SECRET"))
    google_refresh_token: str = field(default_factory=lambda: _env("GOOGLE_REFRESH_TOKEN"))
    google_calendar_id: str = field(default_factory=lambda: _env("GOOGLE_CALENDAR_ID", "primary"))
    memory_path: Path = field(default_factory=lambda: BACKEND_DIR / _env("MEMORY_PATH", "data/memory.json"))


def get_settings() -> Settings:
    return Settings()
