"""Local HTTP endpoint that the Claude Code hook script (hooks/status_handler.py)
POSTs raw hook-event JSON to. Derives a claude_state (and, for permission
prompts, a short status_text) and pushes it into SharedState, which fans it
out to connected devices.

The "working" state itself carries no status_text from here - the firmware
rotates through its own local list of Claude Code's real spinner verbs and
draws its own animated spinner glyph, independent of daemon hook timing, to
mimic how the actual CLI spinner keeps changing words mid-operation.
"""
from __future__ import annotations

import asyncio
import logging
import random

from aiohttp import web

from state import SharedState

log = logging.getLogger("hook_server")

# Kept to <=16 chars so the 16x2 LCD's permission screen never has to scroll.
PERMISSION_PHRASES = ["Needs your OK", "Seeking blessing", "Wants permission", "Checking in"]


async def handle_event(request: web.Request) -> web.Response:
    state: SharedState = request.app["state"]
    try:
        payload = await request.json()
    except Exception:
        return web.json_response({"ok": False, "error": "bad json"}, status=400)

    event = payload.get("hook_event_name", "")
    tool_name = payload.get("tool_name", "")
    notification_type = payload.get("notification_type", "")

    log.info("event=%s tool=%s notification_type=%s", event, tool_name, notification_type)

    if event in ("UserPromptSubmit", "PreToolUse", "PostToolUse"):
        await state.set_claude_state("working")
    elif event == "PermissionRequest":
        await state.set_claude_state("permission", random.choice(PERMISSION_PHRASES))
    elif event == "Notification" and notification_type == "permission_prompt":
        await state.set_claude_state("permission")
    elif event in ("Stop", "SessionEnd"):
        await state.set_claude_state("idle", "")

    return web.json_response({"ok": True})


def build_app(state: SharedState) -> web.Application:
    app = web.Application()
    app["state"] = state
    app.router.add_post("/event", handle_event)
    return app


async def run_hook_server(state: SharedState, host: str, port: int) -> None:
    app = build_app(state)
    runner = web.AppRunner(app)
    await runner.setup()
    site = web.TCPSite(runner, host, port)
    await site.start()
    log.info("Hook receiver listening on http://%s:%s/event", host, port)
    await asyncio.Future()  # run forever - aiohttp serves in the background via the runner
