"""Automated tests for the hardened GDOX remote relay and operator proxy."""

from __future__ import annotations

import asyncio
from pathlib import Path
import sys
import unittest

try:
    from aiohttp.test_utils import AioHTTPTestCase
except ImportError:
    AioHTTPTestCase = None  # type: ignore[assignment,misc]

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/remote/broker"))
sys.path.insert(0, str(ROOT / "tools/remote/operator"))

import protocol  # noqa: E402
if AioHTTPTestCase is not None:
    import server  # noqa: E402
    _TestBase = AioHTTPTestCase
else:
    _TestBase = unittest.TestCase

TOKEN = "test-operator-token-0123456789abcdef"


@unittest.skipIf(AioHTTPTestCase is None, "aiohttp is not installed")
class RemoteRelayTest(_TestBase):
    async def get_application(self):
        return server.build_app(
            TOKEN,
            allow_legacy_sessions=False,
            waiting_timeout=2.0,
            idle_timeout=2.0,
            invite_ttl=60.0,
        )

    async def _mint_invite(self) -> str:
        resp = await self.client.post(
            "/testing/v1/invites",
            headers={"Authorization": f"Bearer {TOKEN}"},
        )
        self.assertEqual(resp.status, 201)
        data = await resp.json()
        return data["code"]

    async def test_rejects_unauthenticated_and_non_ascii_operator_auth(self) -> None:
        resp = await self.client.post("/testing/v1/invites")
        self.assertEqual(resp.status, 401)
        resp = await self.client.post(
            "/testing/v1/invites",
            headers={"Authorization": "Bearer café-invalid"},
        )
        self.assertEqual(resp.status, 401)

    async def test_agent_requires_valid_invite_code(self) -> None:
        ws = await self.client.ws_connect(
            "/testing/v1/agent",
            headers={"X-GDOX-Session": "K7M9-P4QX"},
        )
        msg = await ws.receive(timeout=2.0)
        self.assertEqual(msg.type.name, "CLOSE")
        self.assertEqual(ws.close_code, 1008)

    async def test_invite_pairing_sends_attach_detach_and_relays_frames(self) -> None:
        code = await self._mint_invite()
        agent = await self.client.ws_connect(
            "/testing/v1/agent",
            headers={"X-GDOX-Session": code},
        )
        operator = await self.client.ws_connect(
            "/testing/v1/operator",
            headers={
                "Authorization": f"Bearer {TOKEN}",
                "X-GDOX-Session": code,
            },
        )
        attached = await agent.receive_bytes(timeout=2.0)
        event = protocol.decode_frame(attached)
        self.assertEqual(event.frame_type, protocol.FRAME_EVENT)
        self.assertEqual(event.status, protocol.EVENT_OPERATOR_ATTACHED)

        cmd = protocol.encode_frame(
            protocol.FRAME_COMMAND, 0, 7, 0, protocol.encode_info_command()
        )
        await operator.send_bytes(cmd)
        received = await agent.receive_bytes(timeout=2.0)
        self.assertEqual(received, cmd)

        reply = protocol.encode_frame(protocol.FRAME_RESPONSE, 0, 7, 0, b"ok")
        await agent.send_bytes(reply)
        op_reply = await operator.receive_bytes(timeout=2.0)
        self.assertEqual(op_reply, reply)

        await operator.close()
        detached = await agent.receive_bytes(timeout=2.0)
        det_frame = protocol.decode_frame(detached)
        self.assertEqual(det_frame.frame_type, protocol.FRAME_EVENT)
        self.assertEqual(det_frame.status, protocol.EVENT_OPERATOR_DETACHED)
        await agent.close()

    async def test_concurrent_invited_sessions_do_not_collide(self) -> None:
        code_a = await self._mint_invite()
        code_b = await self._mint_invite()
        agent_a = await self.client.ws_connect(
            "/testing/v1/agent", headers={"X-GDOX-Session": code_a}
        )
        agent_b = await self.client.ws_connect(
            "/testing/v1/agent", headers={"X-GDOX-Session": code_b}
        )
        op_a = await self.client.ws_connect(
            "/testing/v1/operator",
            headers={"Authorization": f"Bearer {TOKEN}", "X-GDOX-Session": code_a},
        )
        op_b = await self.client.ws_connect(
            "/testing/v1/operator",
            headers={"Authorization": f"Bearer {TOKEN}", "X-GDOX-Session": code_b},
        )
        self.assertEqual(
            protocol.decode_frame(await agent_a.receive_bytes(timeout=2.0)).status,
            protocol.EVENT_OPERATOR_ATTACHED,
        )
        self.assertEqual(
            protocol.decode_frame(await agent_b.receive_bytes(timeout=2.0)).status,
            protocol.EVENT_OPERATOR_ATTACHED,
        )
        await op_a.close()
        await op_b.close()
        await agent_a.close()
        await agent_b.close()

    async def test_invite_is_single_use(self) -> None:
        code = await self._mint_invite()
        first = await self.client.ws_connect(
            "/testing/v1/agent", headers={"X-GDOX-Session": code}
        )
        second = await self.client.ws_connect(
            "/testing/v1/agent", headers={"X-GDOX-Session": code}
        )
        msg = await second.receive(timeout=2.0)
        self.assertEqual(msg.type.name, "CLOSE")
        self.assertEqual(second.close_code, 1008)
        await first.close()


if __name__ == "__main__":
    unittest.main()
