"""Google Calendar, read-only (scope: calendar.readonly).

Hand-written against the REST API instead of using an MCP server or the
google-api-python-client: for one data source it's ~40 lines with no extra
moving parts. Reach for MCP when adding the third source (per the handoff).

Two backends share one interface:
  GoogleCalendar  — the real thing
  FixtureCalendar — a "known test calendar" from JSON, for the M7 gate tests,
                    so a calendar-answer bug can be told apart from an OAuth bug.
"""
import json
import time
from datetime import date, datetime, timedelta
from pathlib import Path
from zoneinfo import ZoneInfo

import httpx

TOKEN_URL = "https://oauth2.googleapis.com/token"
EVENTS_URL = "https://www.googleapis.com/calendar/v3/calendars/{cal}/events"


def _day_bounds(start_date: str, end_date: str, tz: ZoneInfo) -> tuple[datetime, datetime]:
    """Inclusive local-date range -> [start 00:00, day-after-end 00:00) in the user's zone."""
    s = date.fromisoformat(start_date)
    e = date.fromisoformat(end_date)
    if e < s:
        s, e = e, s
    return (
        datetime.combine(s, datetime.min.time(), tz),
        datetime.combine(e + timedelta(days=1), datetime.min.time(), tz),
    )


def _fmt_event(ev: dict) -> dict:
    start, end = ev.get("start", {}), ev.get("end", {})
    out = {
        "title": ev.get("summary", "(no title)"),
        "start": start.get("dateTime") or start.get("date"),
        "end": end.get("dateTime") or end.get("date"),
        "all_day": "date" in start,
    }
    if ev.get("location"):
        out["location"] = ev["location"]
    return out


class GoogleCalendar:
    def __init__(self, client_id: str, client_secret: str, refresh_token: str, calendar_id: str, tz: ZoneInfo):
        self.client_id, self.client_secret, self.refresh_token = client_id, client_secret, refresh_token
        self.calendar_id, self.tz = calendar_id, tz
        self._access_token, self._expires_at = "", 0.0

    def _token(self) -> str:
        # Access tokens last ~1 h; the refresh token is the long-lived secret.
        if self._access_token and time.time() < self._expires_at - 60:
            return self._access_token
        r = httpx.post(TOKEN_URL, data={
            "client_id": self.client_id,
            "client_secret": self.client_secret,
            "refresh_token": self.refresh_token,
            "grant_type": "refresh_token",
        }, timeout=10)
        r.raise_for_status()
        body = r.json()
        self._access_token = body["access_token"]
        self._expires_at = time.time() + body.get("expires_in", 3600)
        return self._access_token

    def events(self, start_date: str, end_date: str) -> list[dict]:
        lo, hi = _day_bounds(start_date, end_date, self.tz)
        r = httpx.get(
            EVENTS_URL.format(cal=self.calendar_id),
            headers={"Authorization": f"Bearer {self._token()}"},
            params={
                "timeMin": lo.isoformat(),
                "timeMax": hi.isoformat(),
                "singleEvents": "true",  # expand recurring events into instances
                "orderBy": "startTime",
                "timeZone": str(self.tz),
                "maxResults": 100,
            },
            timeout=10,
        )
        r.raise_for_status()
        return [_fmt_event(ev) for ev in r.json().get("items", []) if ev.get("status") != "cancelled"]


class FixtureCalendar:
    """Events from a JSON file shaped like Google's API items."""

    def __init__(self, path: Path, tz: ZoneInfo):
        self.path, self.tz = path, tz

    def events(self, start_date: str, end_date: str) -> list[dict]:
        lo, hi = _day_bounds(start_date, end_date, self.tz)
        items = json.loads(self.path.read_text())["items"]
        out = []
        for ev in items:
            st = ev["start"]
            if "dateTime" in st:
                ev_start = datetime.fromisoformat(st["dateTime"]).astimezone(self.tz)
                ev_end = datetime.fromisoformat(ev["end"]["dateTime"]).astimezone(self.tz)
            else:
                ev_start = datetime.combine(date.fromisoformat(st["date"]), datetime.min.time(), self.tz)
                ev_end = datetime.combine(date.fromisoformat(ev["end"]["date"]), datetime.min.time(), self.tz)
            if ev_start < hi and ev_end > lo:  # overlap test, same semantics as Google's timeMin/timeMax
                out.append((ev_start, _fmt_event(ev)))
        return [e for _, e in sorted(out, key=lambda p: p[0])]


CALENDAR_TOOL = {
    "name": "get_calendar_events",
    "description": (
        "List the user's calendar events between two local dates (inclusive). "
        "Use for any question about schedule, meetings, availability, or what's coming up. "
        "For 'today' pass the same date twice. Times in results are in the user's timezone."
    ),
    "input_schema": {
        "type": "object",
        "properties": {
            "start_date": {"type": "string", "description": "First day, YYYY-MM-DD"},
            "end_date": {"type": "string", "description": "Last day (inclusive), YYYY-MM-DD"},
        },
        "required": ["start_date", "end_date"],
        "additionalProperties": False,
    },
    "strict": True,
}
