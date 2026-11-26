"""The tool definitions handed to Claude, and the dispatcher that runs them.

A tool is (schema, handler). Adding a tool = one entry here + one module.
Nothing else in the backend — and nothing in the firmware — changes.
"""
import json
from typing import Callable
from zoneinfo import ZoneInfo

from ..config import Settings
from .calendar import CALENDAR_TOOL, FixtureCalendar, GoogleCalendar
from .memory import REMEMBER_TOOL, MemoryStore


class ToolRegistry:
    def __init__(self, settings: Settings, calendar=None, memory: MemoryStore | None = None):
        tz = ZoneInfo(settings.timezone)
        if calendar is None:
            if settings.calendar_backend == "fixture":
                calendar = FixtureCalendar(settings.calendar_fixture, tz)
            elif settings.google_refresh_token:
                calendar = GoogleCalendar(
                    settings.google_client_id, settings.google_client_secret,
                    settings.google_refresh_token, settings.google_calendar_id, tz,
                )
        self.calendar = calendar
        self.memory = memory or MemoryStore(settings.memory_path)

        self._handlers: dict[str, Callable[[dict], str]] = {"remember": self._remember}
        self.schemas: list[dict] = [REMEMBER_TOOL]
        if self.calendar is not None:  # don't offer Claude a tool that can't work
            self._handlers["get_calendar_events"] = self._calendar
            self.schemas.insert(0, CALENDAR_TOOL)

    def _calendar(self, args: dict) -> str:
        events = self.calendar.events(args["start_date"], args["end_date"])
        return json.dumps({"events": events}) if events else "No events in that range."

    def _remember(self, args: dict) -> str:
        return self.memory.remember(args["fact"])

    def run(self, name: str, args: dict) -> tuple[str, bool]:
        """Returns (result_text, is_error). Never raises: a failing tool becomes an
        error result Claude can talk about ("I couldn't reach your calendar")."""
        handler = self._handlers.get(name)
        if handler is None:
            return f"Unknown tool: {name}", True
        try:
            return handler(args), False
        except Exception as e:  # noqa: BLE001 — surfaced to the model, logged by caller
            return f"Tool {name} failed: {type(e).__name__}: {e}", True
