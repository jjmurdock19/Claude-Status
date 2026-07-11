"""Polls Anthropic's rate-limit headers to get session (5h) and weekly (7d)
usage percentages.

Approach mirrors HermannBjorgvin/Clawdmeter's claude_usage_daemon_windows.py:
makes a 1-token ping to the Messages API using the OAuth token Claude Code
already has on disk, and reads utilization straight out of the response
headers rather than tracking usage independently.
"""
from __future__ import annotations

import asyncio
import json
import logging
import os
from pathlib import Path

import httpx

from state import SharedState

log = logging.getLogger("usage_poller")

API_URL = "https://api.anthropic.com/v1/messages"
POLL_INTERVAL_SECONDS = 60


def _credentials_paths() -> list[Path]:
    override = os.environ.get("CLAUDE_CREDENTIALS_PATH")
    if override:
        return [Path(override)]

    candidates: list[Path] = []
    config_dir = os.environ.get("CLAUDE_CONFIG_DIR")
    if config_dir:
        candidates.append(Path(config_dir) / ".credentials.json")
    candidates.append(Path.home() / ".claude" / ".credentials.json")

    local_appdata = os.environ.get("LOCALAPPDATA")
    if local_appdata:
        candidates.append(Path(local_appdata) / "Claude" / ".credentials.json")
    appdata = os.environ.get("APPDATA")
    if appdata:
        candidates.append(Path(appdata) / "Claude" / ".credentials.json")
    return candidates


def _read_access_token() -> str | None:
    for path in _credentials_paths():
        if not path.exists():
            continue
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        token = data.get("accessToken") or data.get("claudeAiOauth", {}).get("accessToken")
        if token:
            return token
    return None


async def _poll_once(client: httpx.AsyncClient, state: SharedState) -> None:
    token = _read_access_token()
    if not token:
        log.warning("No Claude Code OAuth credentials found - is `claude login` complete?")
        return

    headers = {
        "anthropic-version": "2023-06-01",
        "anthropic-beta": "oauth-2025-04-20",
        "content-type": "application/json",
        "authorization": f"Bearer {token}",
    }
    body = {
        "model": "claude-haiku-4-5-20251001",
        "max_tokens": 1,
        "messages": [{"role": "user", "content": "hi"}],
    }

    try:
        resp = await client.post(API_URL, headers=headers, json=body, timeout=15)
    except httpx.HTTPError as exc:
        log.warning("Usage poll network error: %s", exc)
        return

    if resp.status_code in (401, 403):
        log.error("Claude Code token rejected (%s) - try running `claude login` again", resp.status_code)
        return
    if resp.status_code >= 400:
        log.warning("Usage poll got HTTP %s", resp.status_code)
        return

    h = resp.headers
    try:
        # These headers are fractions (0.0-1.0), not percentages - scale to 0-100.
        session_pct = float(h.get("anthropic-ratelimit-unified-5h-utilization", "0")) * 100
        session_reset = int(float(h.get("anthropic-ratelimit-unified-5h-reset", "0")))
        weekly_pct = float(h.get("anthropic-ratelimit-unified-7d-utilization", "0")) * 100
        weekly_reset = int(float(h.get("anthropic-ratelimit-unified-7d-reset", "0")))
    except (TypeError, ValueError):
        log.warning("Unexpected rate-limit header format: %s", dict(h))
        return

    await state.set_usage(session_pct, session_reset, weekly_pct, weekly_reset)
    log.info("Usage: session=%.0f%% weekly=%.0f%%", session_pct, weekly_pct)


async def run_usage_poller(state: SharedState) -> None:
    async with httpx.AsyncClient() as client:
        while True:
            await _poll_once(client, state)
            await asyncio.sleep(POLL_INTERVAL_SECONDS)
