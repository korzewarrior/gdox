#!/usr/bin/env python3
"""Operator CLI for GDOX remote drive testing sessions."""

from __future__ import annotations

import argparse
import asyncio
import json
import os
from pathlib import Path
import struct
import time

import aiohttp

import protocol

DEFAULT_RELAY_URL = "https://signalspike.games/tools/gdox/testing/v1"
DEFAULT_SOCKET = Path.home() / ".cache/gdox/remote.sock"


def load_token(token_arg: str | None, token_file: Path | None) -> str:
    if token_arg:
        return token_arg.strip()
    env_token = os.environ.get("GDOX_OPERATOR_TOKEN", "").strip()
    if env_token:
        return env_token
    candidates = [token_file] if token_file else []
    env_file = os.environ.get("GDOX_OPERATOR_TOKEN_FILE")
    if env_file:
        candidates.append(Path(env_file))
    candidates.append(Path.home() / ".config/gdox/operator-token")
    for path in candidates:
        if path and path.is_file():
            value = path.read_text(encoding="utf-8").strip()
            if value:
                return value
    raise SystemExit("Operator token required (--token, --token-file, or GDOX_OPERATOR_TOKEN)")


def to_ws_url(base_url: str, leaf: str) -> str:
    base = base_url.rstrip("/")
    if base.startswith("https://"):
        return "wss://" + base[len("https://") :] + "/" + leaf
    if base.startswith("http://"):
        return "ws://" + base[len("http://") :] + "/" + leaf
    return base + "/" + leaf


async def cmd_invite(base_url: str, token: str) -> int:
    url = base_url.rstrip("/") + "/invites"
    async with aiohttp.ClientSession() as http:
        async with http.post(url, headers={"Authorization": f"Bearer {token}"}) as resp:
            if resp.status != 201:
                raise SystemExit(f"Invite creation failed (HTTP {resp.status})")
            body = await resp.json()
    print(f"Invite code: {body['code']} (valid {body['expires_in_seconds']}s)")
    return 0


class SessionProxy:
    def __init__(
        self,
        ws_url: str,
        token: str,
        session_code: str,
        log_file: Path | None = None,
    ) -> None:
        self.ws_url = ws_url
        self.token = token
        self.session_code = session_code
        self.log_file = log_file
        self.ws: aiohttp.ClientWebSocketResponse | None = None
        self.pending: dict[int, asyncio.Future[bytes]] = {}
        self.next_id = 1
        self.stopping = asyncio.Event()
        self.send_lock = asyncio.Lock()

    def _log(self, event: dict[str, object]) -> None:
        if self.log_file is None:
            return
        self.log_file.parent.mkdir(parents=True, exist_ok=True)
        with self.log_file.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps({"ts": round(time.time(), 3), **event}) + "\n")

    def _fail_all(self, exc: Exception) -> None:
        for future in list(self.pending.values()):
            if not future.done():
                future.set_exception(exc)
        self.pending.clear()

    async def _reader(self) -> None:
        assert self.ws is not None
        try:
            async for msg in self.ws:
                if msg.type == aiohttp.WSMsgType.BINARY:
                    try:
                        frame = protocol.decode_frame(msg.data)
                    except ValueError as exc:
                        self._log({"event": "malformed_frame", "error": str(exc)})
                        self._fail_all(exc)
                        self.stopping.set()
                        return
                    if frame.frame_type in (protocol.FRAME_RESPONSE, protocol.FRAME_PONG):
                        future = self.pending.pop(frame.request_id, None)
                        if future is not None and not future.done():
                            future.set_result(msg.data)
                elif msg.type in (aiohttp.WSMsgType.CLOSE, aiohttp.WSMsgType.ERROR):
                    break
        except Exception as exc:
            self._fail_all(exc)
        finally:
            self._fail_all(ConnectionError("remote session closed"))
            self.stopping.set()

    async def _heartbeat(self) -> None:
        while not self.stopping.is_set():
            await asyncio.sleep(5.0)
            if self.ws is None or self.ws.closed:
                break
            try:
                async with self.send_lock:
                    await self.ws.send_bytes(
                        protocol.encode_frame(protocol.FRAME_PING, 1, 0, 0)
                    )
            except Exception:
                self.stopping.set()
                break

    async def forward_frame(self, raw_frame: bytes, timeout: float = 35.0) -> bytes:
        assert self.ws is not None
        frame = protocol.decode_frame(raw_frame)
        req_id = self.next_id
        self.next_id = (self.next_id + 1) & 0xFFFFFFFF or 1
        rewritten = protocol.encode_frame(
            frame.frame_type, frame.flags, req_id, frame.status, frame.payload
        )
        loop = asyncio.get_running_loop()
        future: asyncio.Future[bytes] = loop.create_future()
        self.pending[req_id] = future
        self._log({"dir": "out", "type": frame.frame_type, "len": len(frame.payload)})
        try:
            async with self.send_lock:
                await self.ws.send_bytes(rewritten)
            reply = await asyncio.wait_for(future, timeout=timeout)
            parsed = protocol.decode_frame(reply)
            self._log({"dir": "in", "status": parsed.status, "len": len(parsed.payload)})
            return protocol.encode_frame(
                parsed.frame_type, parsed.flags, frame.request_id, parsed.status, parsed.payload
            )
        finally:
            self.pending.pop(req_id, None)

    async def _handle_client(
        self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter
    ) -> None:
        try:
            while not self.stopping.is_set():
                try:
                    header = await reader.readexactly(protocol.HEADER.size)
                except asyncio.IncompleteReadError:
                    break
                _, _, _, _, _, _, payload_len = protocol.HEADER.unpack(header)
                if payload_len > protocol.MAX_FRAME_BYTES:
                    break
                payload = await reader.readexactly(payload_len)
                reply = await self.forward_frame(header + payload)
                writer.write(reply)
                await writer.drain()
        except Exception:
            pass
        finally:
            writer.close()
            try:
                await writer.wait_closed()
            except Exception:
                pass

    async def run(self, socket_path: Path | None, tcp_port: int | None) -> int:
        headers = {
            "Authorization": f"Bearer {self.token}",
            "X-GDOX-Session": self.session_code,
        }
        async with aiohttp.ClientSession() as http:
            async with http.ws_connect(
                self.ws_url, headers=headers, max_msg_size=protocol.MAX_FRAME_BYTES + 4096
            ) as ws:
                self.ws = ws
                reader_task = asyncio.create_task(self._reader())
                hb_task = asyncio.create_task(self._heartbeat())
                server: asyncio.AbstractServer
                if tcp_port is not None:
                    server = await asyncio.start_server(
                        self._handle_client, "127.0.0.1", tcp_port
                    )
                    print(f"Proxy listening on 127.0.0.1:{tcp_port}", flush=True)
                else:
                    assert socket_path is not None
                    socket_path.parent.mkdir(parents=True, exist_ok=True)
                    if socket_path.exists():
                        socket_path.unlink()
                    server = await asyncio.start_unix_server(
                        self._handle_client, path=str(socket_path)
                    )
                    os.chmod(socket_path, 0o600)
                    print(f"Proxy listening on {socket_path}", flush=True)
                try:
                    await self.stopping.wait()
                finally:
                    server.close()
                    await server.wait_closed()
                    if socket_path is not None and socket_path.exists():
                        socket_path.unlink()
                    reader_task.cancel()
                    hb_task.cancel()
        return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="GDOX remote drive testing operator tool")
    parser.add_argument(
        "--url",
        default=os.environ.get("GDOX_RELAY_URL", DEFAULT_RELAY_URL),
        help="Relay base URL (default: %(default)s)",
    )
    parser.add_argument("--token", help="Operator bearer token")
    parser.add_argument("--token-file", type=Path, help="Path to operator token file")
    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("invite", help="Mint a single-use invite code for a user")

    proxy_cmd = sub.add_parser("proxy", help="Attach to a session and expose a local proxy")
    proxy_cmd.add_argument("session", help="Invite/session code or AUTO")
    proxy_cmd.add_argument("--socket", type=Path, default=DEFAULT_SOCKET)
    proxy_cmd.add_argument("--tcp", type=int, default=None, help="Listen on 127.0.0.1:PORT instead of Unix socket")
    proxy_cmd.add_argument("--log-file", type=Path, default=None, help="Append JSONL metadata log")

    args = parser.parse_args()
    token = load_token(args.token, args.token_file)
    if args.command == "invite":
        return asyncio.run(cmd_invite(args.url, token))
    if args.command == "proxy":
        ws_url = to_ws_url(args.url, "operator")
        proxy = SessionProxy(ws_url, token, args.session, args.log_file)
        return asyncio.run(proxy.run(None if args.tcp else args.socket, args.tcp))
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
