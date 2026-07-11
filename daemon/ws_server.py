"""WebSocket server the ESP32 connects to for live status pushes."""
from __future__ import annotations

import asyncio
import json
import logging

import websockets

from state import SharedState

log = logging.getLogger("ws_server")


async def _forward(ws, queue: asyncio.Queue) -> None:
    while True:
        message = await queue.get()
        await ws.send(json.dumps(message))


async def _handle_connection(ws, state: SharedState) -> None:
    peer = ws.remote_address
    log.info("Device connected: %s", peer)

    for message in state.snapshot():
        await ws.send(json.dumps(message))

    queue = state.subscribe()
    sender = asyncio.create_task(_forward(ws, queue))
    try:
        await ws.wait_closed()
    finally:
        state.unsubscribe(queue)
        sender.cancel()
        log.info("Device disconnected: %s", peer)


async def run_ws_server(state: SharedState, host: str, port: int) -> None:
    async def handler(ws):
        await _handle_connection(ws, state)

    async with websockets.serve(handler, host, port):
        log.info("WebSocket server listening on ws://%s:%s/", host, port)
        await asyncio.Future()  # run forever
