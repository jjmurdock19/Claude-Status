#!/usr/bin/env python3
"""Registered as a Claude Code hook (see the repo root's settings.json
snippet in SETUP.md). Forwards the hook's JSON payload, read from stdin, to
the local Claude Status daemon so it can drive the ESP32 display.

Must never block Claude Code or fail loudly - always exits 0, and any
failure to reach the daemon (not running, etc.) is silently ignored.
"""
from __future__ import annotations

import datetime
import json
import sys
import urllib.request
from pathlib import Path

DAEMON_URL = "http://127.0.0.1:8765/event"
TIMEOUT_SECONDS = 2
INVOCATION_LOG = Path(__file__).with_name("invocations.log")


def _log_invocation(note: str) -> None:
    # Standalone proof this script actually got run by Claude Code, kept
    # independent of whether the daemon POST below succeeds - lets us tell
    # "hook never fired" apart from "hook fired but couldn't reach daemon".
    try:
        with INVOCATION_LOG.open("a", encoding="utf-8") as f:
            f.write(f"{datetime.datetime.now().isoformat()} {note}\n")
    except Exception:
        pass


def main() -> int:
    try:
        raw = sys.stdin.read()
        payload = json.loads(raw) if raw else {}
    except json.JSONDecodeError:
        payload = {}

    _log_invocation(f"event={payload.get('hook_event_name', '?')} tool={payload.get('tool_name', '')}")

    try:
        req = urllib.request.Request(
            DAEMON_URL,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        urllib.request.urlopen(req, timeout=TIMEOUT_SECONDS)
        _log_invocation("  -> POST ok")
    except Exception as exc:
        _log_invocation(f"  -> POST failed: {exc!r}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
