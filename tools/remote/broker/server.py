#!/usr/bin/env python3
"""Ephemeral in-memory WebSocket relay for GDOX remote drive testing."""

from __future__ import annotations

import asyncio
import hmac
import logging
import os
import re
import secrets
import struct
import time
from dataclasses import dataclass, field

from aiohttp import WSMsgType, web

ALPHABET = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"
INVITE_PATTERN = re.compile(r"^[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{4}-?[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{4}$")
LEGACY_SESSION_PATTERN = re.compile(r"^[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{26}$")

MAX_MESSAGE_BYTES = 264_000
MAX_SESSIONS = 64
MAX_INVITES = 64
MAX_PER_IP = 4
INVITE_TTL_SECONDS = 15 * 60
WAITING_TIMEOUT_SECONDS = 15 * 60
IDLE_TIMEOUT_SECONDS = 30 * 60
TOMBSTONE_SECONDS = 10 * 60
AGENT_TICK_SECONDS = 1.0

HEADER = struct.Struct(">4sBBHIII")
AGENT_TICK = HEADER.pack(b"GDXT", 1, 3, 0, 0, 0, 0)
EVENT_OPERATOR_ATTACHED = HEADER.pack(b"GDXT", 1, 5, 0, 0, 1, 0)
EVENT_OPERATOR_DETACHED = HEADER.pack(b"GDXT", 1, 5, 0, 0, 2, 0)


def normalize_code(raw: str) -> str:
    return raw.strip().upper().replace("-", "")


def generate_invite_code() -> str:
    chars = "".join(secrets.choice(ALPHABET) for _ in range(8))
    return f"{chars[:4]}-{chars[4:]}"


@dataclass
class RelaySession:
    code: str
    client_ip: str
    agent: web.WebSocketResponse
    legacy: bool = False
    created: float = field(default_factory=time.monotonic)
    last_activity: float = field(default_factory=time.monotonic)
    operator: web.WebSocketResponse | None = None
    done: asyncio.Event = field(default_factory=asyncio.Event)
    agent_send_lock: asyncio.Lock = field(default_factory=asyncio.Lock)


class RelayBroker:
    def __init__(
        self,
        operator_token: str,
        *,
        allow_legacy_sessions: bool = False,
        waiting_timeout: float = WAITING_TIMEOUT_SECONDS,
        idle_timeout: float = IDLE_TIMEOUT_SECONDS,
        invite_ttl: float = INVITE_TTL_SECONDS,
    ) -> None:
        self.operator_token = operator_token
        self.allow_legacy_sessions = allow_legacy_sessions
        self.waiting_timeout = waiting_timeout
        self.idle_timeout = idle_timeout
        self.invite_ttl = invite_ttl
        self.invites: dict[str, float] = {}
        self.sessions: dict[str, RelaySession] = {}
        self.used: dict[str, float] = {}
        self.lock = asyncio.Lock()

    def _operator_allowed(self, request: web.Request) -> bool:
        supplied = request.headers.get("Authorization", "")
        expected = f"Bearer {self.operator_token}"
        return hmac.compare_digest(
            supplied.encode("utf-8", "surrogateescape"),
            expected.encode("utf-8"),
        )

    def _client_ip(self, request: web.Request) -> str:
        forwarded = request.headers.get("X-Real-IP") or request.headers.get(
            "X-Forwarded-For", ""
        )
        if forwarded:
            return forwarded.split(",")[0].strip()
        return request.remote or "unknown"

    def _prune_locked(self) -> None:
        now = time.monotonic()
        self.invites = {
            code: exp for code, exp in self.invites.items() if exp > now
        }
        cutoff = now - TOMBSTONE_SECONDS
        self.used = {
            code: used_at
            for code, used_at in self.used.items()
            if used_at >= cutoff
        }

    def _parse_agent_code(self, raw: str) -> tuple[str | None, bool]:
        text = raw.strip().upper()
        if INVITE_PATTERN.fullmatch(text):
            return normalize_code(text), False
        if self.allow_legacy_sessions and LEGACY_SESSION_PATTERN.fullmatch(text):
            return text, True
        return None, False

    async def health(self, _request: web.Request) -> web.Response:
        async with self.lock:
            self._prune_locked()
            waiting = sum(s.operator is None for s in self.sessions.values())
            paired = len(self.sessions) - waiting
            invites = len(self.invites)
        return web.json_response(
            {
                "status": "ok",
                "active_invites": invites,
                "waiting_agents": waiting,
                "paired_sessions": paired,
            }
        )

    async def create_invite(self, request: web.Request) -> web.Response:
        if not self._operator_allowed(request):
            raise web.HTTPUnauthorized()
        async with self.lock:
            self._prune_locked()
            if len(self.invites) >= MAX_INVITES:
                raise web.HTTPServiceUnavailable()
            for _ in range(16):
                display = generate_invite_code()
                key = normalize_code(display)
                if key not in self.invites and key not in self.sessions and key not in self.used:
                    self.invites[key] = time.monotonic() + self.invite_ttl
                    return web.json_response(
                        {
                            "code": display,
                            "expires_in_seconds": int(self.invite_ttl),
                        },
                        status=201,
                    )
        raise web.HTTPServiceUnavailable()

    async def _send_agent(self, session: RelaySession, payload: bytes) -> None:
        async with session.agent_send_lock:
            if not session.agent.closed:
                await session.agent.send_bytes(payload)

    async def _tick_agent(self, session: RelaySession) -> None:
        try:
            while not session.done.is_set():
                await asyncio.sleep(AGENT_TICK_SECONDS)
                now = time.monotonic()
                if session.operator is None:
                    if now - session.created >= self.waiting_timeout:
                        session.done.set()
                        break
                elif now - session.last_activity >= self.idle_timeout:
                    session.done.set()
                    break
                await self._send_agent(session, AGENT_TICK)
        except (ConnectionError, RuntimeError):
            session.done.set()

    async def agent(self, request: web.Request) -> web.StreamResponse:
        raw_code = request.headers.get("X-GDOX-Session", "")
        code, is_legacy = self._parse_agent_code(raw_code)
        if code is None:
            raise web.HTTPUnauthorized()

        ip = self._client_ip(request)
        socket = web.WebSocketResponse(
            autoping=True,
            heartbeat=20.0,
            max_msg_size=MAX_MESSAGE_BYTES,
        )
        await socket.prepare(request)

        reject_code: int | None = None
        reject_reason = b""
        session: RelaySession | None = None
        async with self.lock:
            self._prune_locked()
            ip_count = sum(1 for s in self.sessions.values() if s.client_ip == ip)
            if not is_legacy:
                if code not in self.invites:
                    reject_code, reject_reason = 1008, b"invalid or expired invite"
            if reject_code is None and (code in self.sessions or code in self.used):
                reject_code, reject_reason = 1008, b"session already active"
            elif reject_code is None and (
                len(self.sessions) >= MAX_SESSIONS or ip_count >= MAX_PER_IP
            ):
                reject_code, reject_reason = 1013, b"relay busy"
            elif reject_code is None:
                if not is_legacy:
                    self.invites.pop(code, None)
                session = RelaySession(code=code, client_ip=ip, agent=socket, legacy=is_legacy)
                self.sessions[code] = session

        if reject_code is not None or session is None:
            await socket.close(code=reject_code or 1008, message=reject_reason)
            return socket

        tick_task = asyncio.create_task(self._tick_agent(session))
        try:
            async for message in socket:
                if session.done.is_set():
                    break
                if message.type == WSMsgType.BINARY:
                    session.last_activity = time.monotonic()
                    operator = session.operator
                    if operator is not None and not operator.closed:
                        await operator.send_bytes(message.data)
                elif message.type in (WSMsgType.CLOSE, WSMsgType.ERROR):
                    break
        except (ConnectionError, RuntimeError):
            pass
        finally:
            session.done.set()
            tick_task.cancel()
            try:
                await tick_task
            except asyncio.CancelledError:
                pass
            operator: web.WebSocketResponse | None = None
            async with self.lock:
                if self.sessions.get(code) is session:
                    del self.sessions[code]
                self.used[code] = time.monotonic()
                operator = session.operator
                session.operator = None
            if operator is not None and not operator.closed:
                await operator.close(code=1000, message=b"agent disconnected")
            if not socket.closed:
                await socket.close(code=1000, message=b"session ended")
        return socket

    async def operator(self, request: web.Request) -> web.StreamResponse:
        if not self._operator_allowed(request):
            raise web.HTTPUnauthorized()
        requested = request.headers.get("X-GDOX-Session", "").strip().upper()
        if requested != "AUTO":
            if INVITE_PATTERN.fullmatch(requested):
                requested = normalize_code(requested)
            elif not LEGACY_SESSION_PATTERN.fullmatch(requested):
                raise web.HTTPBadRequest()

        session: RelaySession | None = None
        async with self.lock:
            self._prune_locked()
            if requested == "AUTO":
                waiting = [s for s in self.sessions.values() if s.operator is None]
                if not waiting:
                    raise web.HTTPNotFound()
                if len(waiting) > 1:
                    raise web.HTTPConflict()
                session = waiting[0]
            else:
                session = self.sessions.get(requested)
                if session is None:
                    raise web.HTTPNotFound()
                if session.operator is not None:
                    raise web.HTTPConflict()

        socket = web.WebSocketResponse(
            autoping=True,
            heartbeat=20.0,
            max_msg_size=MAX_MESSAGE_BYTES,
        )
        await socket.prepare(request)

        attached = False
        async with self.lock:
            if (
                self.sessions.get(session.code) is session
                and session.operator is None
                and not session.done.is_set()
            ):
                session.operator = socket
                session.last_activity = time.monotonic()
                attached = True

        if not attached:
            await socket.close(code=1008, message=b"session unavailable")
            return socket

        try:
            await self._send_agent(session, EVENT_OPERATOR_ATTACHED)
            async for message in socket:
                if session.done.is_set():
                    break
                if message.type == WSMsgType.BINARY:
                    session.last_activity = time.monotonic()
                    await self._send_agent(session, message.data)
                elif message.type in (WSMsgType.CLOSE, WSMsgType.ERROR):
                    break
        except (ConnectionError, RuntimeError):
            pass
        finally:
            async with self.lock:
                if session.operator is socket:
                    session.operator = None
            if not session.done.is_set():
                try:
                    await self._send_agent(session, EVENT_OPERATOR_DETACHED)
                except (ConnectionError, RuntimeError):
                    session.done.set()
            if not socket.closed:
                await socket.close(code=1000, message=b"operator disconnected")
        return socket


def build_app(
    operator_token: str,
    *,
    allow_legacy_sessions: bool = False,
    waiting_timeout: float = WAITING_TIMEOUT_SECONDS,
    idle_timeout: float = IDLE_TIMEOUT_SECONDS,
    invite_ttl: float = INVITE_TTL_SECONDS,
) -> web.Application:
    broker = RelayBroker(
        operator_token,
        allow_legacy_sessions=allow_legacy_sessions,
        waiting_timeout=waiting_timeout,
        idle_timeout=idle_timeout,
        invite_ttl=invite_ttl,
    )
    app = web.Application()
    app["broker"] = broker
    app.router.add_get("/health", broker.health)
    app.router.add_post("/testing/v1/invites", broker.create_invite)
    app.router.add_get("/testing/v1/agent", broker.agent)
    app.router.add_get("/testing/v1/operator", broker.operator)
    return app


def main() -> None:
    token = os.environ.get("GDOX_OPERATOR_TOKEN", "").strip()
    if len(token) < 24:
        raise SystemExit("GDOX_OPERATOR_TOKEN must be at least 24 characters")
    host = os.environ.get("GDOX_RELAY_HOST", "127.0.0.1")
    port = int(os.environ.get("GDOX_RELAY_PORT", "8765"))
    allow_legacy = os.environ.get("GDOX_RELAY_ALLOW_LEGACY", "0") == "1"
    logging.basicConfig(level=logging.WARNING)
    web.run_app(
        build_app(token, allow_legacy_sessions=allow_legacy),
        host=host,
        port=port,
        access_log=None,
    )


if __name__ == "__main__":
    main()
