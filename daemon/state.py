"""In-memory Claude status shared between the hook receiver, usage poller,
and WebSocket server, plus a simple pub/sub so the WS server can push every
update to connected devices in real time.
"""
from __future__ import annotations

import asyncio
import time
from dataclasses import dataclass


@dataclass
class UsageInfo:
    session_pct: float = 0.0
    weekly_pct: float = 0.0
    session_reset_epoch: int = 0
    weekly_reset_epoch: int = 0
    valid: bool = False


class SharedState:
    def __init__(self) -> None:
        self.claude_state: str = "idle"  # "idle" | "working" | "permission"
        self.status_text: str = ""
        self.usage = UsageInfo()
        self.last_update_monotonic: float = time.monotonic()
        self._subscribers: set[asyncio.Queue] = set()

    def subscribe(self) -> asyncio.Queue:
        queue: asyncio.Queue = asyncio.Queue()
        self._subscribers.add(queue)
        return queue

    def unsubscribe(self, queue: asyncio.Queue) -> None:
        self._subscribers.discard(queue)

    async def _broadcast(self, message: dict) -> None:
        for queue in list(self._subscribers):
            await queue.put(message)

    async def set_claude_state(self, state: str, status_text: str | None = None) -> None:
        self.claude_state = state
        self.last_update_monotonic = time.monotonic()
        await self._broadcast({"type": "state", "value": state})
        if status_text is not None:
            self.status_text = status_text
            await self._broadcast({"type": "status_text", "value": status_text})

    async def set_usage(
        self,
        session_pct: float,
        session_reset_epoch: int,
        weekly_pct: float,
        weekly_reset_epoch: int,
    ) -> None:
        self.usage = UsageInfo(session_pct, weekly_pct, session_reset_epoch, weekly_reset_epoch, True)
        await self._broadcast(
            {
                "type": "usage",
                "session_pct": session_pct,
                "session_reset_epoch": session_reset_epoch,
                "weekly_pct": weekly_pct,
                "weekly_reset_epoch": weekly_reset_epoch,
            }
        )

    def snapshot(self) -> list[dict]:
        """Messages replayed to a newly connected device so it isn't blank
        until the next event happens to fire."""
        messages = [
            {"type": "state", "value": self.claude_state},
            {"type": "status_text", "value": self.status_text},
        ]
        if self.usage.valid:
            messages.append(
                {
                    "type": "usage",
                    "session_pct": self.usage.session_pct,
                    "session_reset_epoch": self.usage.session_reset_epoch,
                    "weekly_pct": self.usage.weekly_pct,
                    "weekly_reset_epoch": self.usage.weekly_reset_epoch,
                }
            )
        return messages
