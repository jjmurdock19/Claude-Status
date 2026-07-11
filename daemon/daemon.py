"""Claude Status daemon entry point.

Runs the hook receiver, Anthropic usage poller, WebSocket server, UDP
discovery beacon, and stale-state watchdog concurrently.

Usage:
    python daemon.py
"""
from __future__ import annotations

import asyncio
import logging

from discovery_beacon import run_discovery_beacon
from hook_server import run_hook_server
from state import SharedState
from usage_poller import run_usage_poller
from watchdog import run_stale_state_watchdog
from ws_server import run_ws_server

HOOK_HOST = "127.0.0.1"
HOOK_PORT = 8765
WS_HOST = "0.0.0.0"
WS_PORT = 8766


async def main() -> None:
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(levelname)s %(message)s")
    state = SharedState()

    await asyncio.gather(
        run_hook_server(state, HOOK_HOST, HOOK_PORT),
        run_usage_poller(state),
        run_ws_server(state, WS_HOST, WS_PORT),
        run_discovery_beacon(WS_PORT),
        run_stale_state_watchdog(state),
    )


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
