"""Safety net for missed hook events.

Claude Code's Stop hook is what normally returns the display to idle. If it
never fires for some reason (a crashed session, a hook mis-registration, a
one-off manual test poke that never got its matching Stop), the display would
otherwise show "working" forever even though nothing is actually happening.
This periodically reverts to idle if no hook activity has been seen in a
while.
"""
from __future__ import annotations

import asyncio
import logging
import time

from state import SharedState

log = logging.getLogger("watchdog")

CHECK_INTERVAL_SECONDS = 30
STALE_AFTER_SECONDS = 300


async def run_stale_state_watchdog(state: SharedState) -> None:
    while True:
        await asyncio.sleep(CHECK_INTERVAL_SECONDS)
        idle_for = time.monotonic() - state.last_update_monotonic
        if state.claude_state != "idle" and idle_for > STALE_AFTER_SECONDS:
            log.info(
                "No hook activity for %.0fs while in '%s' - reverting to idle",
                idle_for,
                state.claude_state,
            )
            await state.set_claude_state("idle", "")
