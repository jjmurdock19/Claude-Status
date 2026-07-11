"""Broadcasts a small UDP beacon so the ESP32 can find this daemon's
WebSocket server without relying on mDNS (unreliable on stock Windows) or a
hardcoded IP that breaks whenever DHCP hands out a new address.
"""
from __future__ import annotations

import asyncio
import logging
import socket

log = logging.getLogger("discovery_beacon")

DISCOVERY_UDP_PORT = 42424
BEACON_INTERVAL_SECONDS = 3


async def run_discovery_beacon(ws_port: int) -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    message = f"CLAUDESTATUS:{ws_port}".encode("utf-8")

    log.info(
        "Broadcasting discovery beacon on UDP port %s every %ss",
        DISCOVERY_UDP_PORT,
        BEACON_INTERVAL_SECONDS,
    )
    try:
        while True:
            try:
                sock.sendto(message, ("255.255.255.255", DISCOVERY_UDP_PORT))
            except OSError as exc:
                log.warning("Beacon send failed: %s", exc)
            await asyncio.sleep(BEACON_INTERVAL_SECONDS)
    finally:
        sock.close()
