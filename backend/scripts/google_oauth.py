"""One-time Google Calendar consent flow. Run on your LAPTOP (it opens a browser).

Prints a refresh token to paste into backend/.env as GOOGLE_REFRESH_TOKEN.
Scope is calendar.readonly: v1 cannot create, edit, or delete anything.

Setup (free, ~5 min, no billing account needed for the Calendar API):
  1. https://console.cloud.google.com -> new project "jarvis"
  2. APIs & Services -> Library -> enable "Google Calendar API"
  3. OAuth consent screen -> External -> add yourself as a Test user
  4. Credentials -> Create credentials -> OAuth client ID -> "Desktop app"
  5. put the client ID/secret into backend/.env, then:
        .venv/bin/python scripts/google_oauth.py

Why a loopback redirect: Desktop-app OAuth sends the browser back to
http://127.0.0.1:<port>, so a tiny local server can catch the code. No
library needed — it is three HTTP exchanges.

Note: while the consent screen is in "Testing" status, Google expires refresh
tokens after 7 days. Publishing the app (no review needed for your own
account's readonly use) removes that limit.
"""
import http.server
import secrets
import sys
import urllib.parse
import webbrowser
from pathlib import Path

import httpx

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from app.config import get_settings  # noqa: E402

SCOPE = "https://www.googleapis.com/auth/calendar.readonly"
PORT = 8765


def main():
    s = get_settings()
    if not (s.google_client_id and s.google_client_secret):
        sys.exit("Set GOOGLE_CLIENT_ID and GOOGLE_CLIENT_SECRET in backend/.env first.")
    redirect = f"http://127.0.0.1:{PORT}"
    state = secrets.token_urlsafe(16)  # CSRF guard: the reply must echo it back
    url = "https://accounts.google.com/o/oauth2/v2/auth?" + urllib.parse.urlencode({
        "client_id": s.google_client_id, "redirect_uri": redirect, "response_type": "code",
        "scope": SCOPE, "access_type": "offline", "prompt": "consent", "state": state,
    })
    got = {}

    class H(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            q = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
            got.update({k: v[0] for k, v in q.items()})
            self.send_response(200); self.end_headers()
            self.wfile.write(b"JARVIS: you can close this tab.")

        def log_message(self, *a):
            pass

    print("Opening browser for consent...\n", url)
    webbrowser.open(url)
    http.server.HTTPServer(("127.0.0.1", PORT), H).handle_request()
    if got.get("state") != state or "code" not in got:
        sys.exit(f"OAuth failed: {got}")
    r = httpx.post("https://oauth2.googleapis.com/token", data={
        "code": got["code"], "client_id": s.google_client_id, "client_secret": s.google_client_secret,
        "redirect_uri": redirect, "grant_type": "authorization_code",
    })
    r.raise_for_status()
    tok = r.json()
    if "refresh_token" not in tok:
        sys.exit("No refresh_token returned (revoke the app at myaccount.google.com/permissions and retry).")
    print("\nAdd this line to backend/.env:\n\nGOOGLE_REFRESH_TOKEN=" + tok["refresh_token"])


if __name__ == "__main__":
    main()
