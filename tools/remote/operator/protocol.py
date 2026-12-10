"""Binary wire framing shared by GDOX remote testing tools."""

from __future__ import annotations

import dataclasses
import re
import struct

MAGIC = b"GDXT"
VERSION = 1
FRAME_COMMAND = 1
FRAME_RESPONSE = 2
FRAME_PING = 3
FRAME_PONG = 4
FRAME_EVENT = 5

EVENT_OPERATOR_ATTACHED = 1
EVENT_OPERATOR_DETACHED = 2

OP_INFO = 1
OP_SCSI = 2

SCSI_NONE = 0
SCSI_IN = 1
SCSI_OUT = 2

STATUS_OK = 0
MAX_DATA_BYTES = 128 * 2048
MAX_DETAIL_BYTES = 512
MAX_FRAME_BYTES = 20 + 32 + MAX_DETAIL_BYTES + MAX_DATA_BYTES

INVITE_PATTERN = re.compile(r"^[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{4}-?[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{4}$")
LEGACY_SESSION_PATTERN = re.compile(r"^[23456789ABCDEFGHJKLMNPQRSTUVWXYZ]{26}$")

HEADER = struct.Struct(">4sBBHIII")
RESPONSE_HEADER = struct.Struct(">BBBBBBHIIQII")


@dataclasses.dataclass(frozen=True)
class Frame:
    frame_type: int
    flags: int
    request_id: int
    status: int
    payload: bytes


@dataclasses.dataclass(frozen=True)
class Response:
    operation: int
    scsi_status: int
    sense_valid: bool
    sense_key: int
    asc: int
    ascq: int
    os_error: int
    transferred: int
    duration_ms: int
    detail: str
    data: bytes


def valid_session_code(code: str) -> bool:
    text = code.strip().upper()
    return bool(INVITE_PATTERN.fullmatch(text) or LEGACY_SESSION_PATTERN.fullmatch(text))


def encode_frame(
    frame_type: int,
    flags: int,
    request_id: int,
    status: int,
    payload: bytes = b"",
) -> bytes:
    if len(payload) > MAX_FRAME_BYTES:
        raise ValueError("payload too large")
    return (
        HEADER.pack(MAGIC, VERSION, frame_type, flags, request_id, status, len(payload))
        + payload
    )


def decode_frame(data: bytes) -> Frame:
    if len(data) < HEADER.size:
        raise ValueError("truncated frame")
    magic, version, kind, flags, request_id, status, payload_size = HEADER.unpack_from(data)
    if magic != MAGIC or version != VERSION:
        raise ValueError("invalid frame header")
    if payload_size != len(data) - HEADER.size:
        raise ValueError("invalid payload length")
    return Frame(kind, flags, request_id, status, data[HEADER.size:])


def encode_info_command() -> bytes:
    return struct.pack(">BBBB", OP_INFO, 0, 0, 0)


def encode_scsi_command(
    cdb: bytes,
    direction: int,
    data_length: int,
    timeout_ms: int = 10_000,
    data: bytes = b"",
) -> bytes:
    if not 1 <= len(cdb) <= 16:
        raise ValueError("CDB must be 1..16 bytes")
    if direction not in (SCSI_NONE, SCSI_IN, SCSI_OUT):
        raise ValueError("invalid SCSI direction")
    if data_length > MAX_DATA_BYTES:
        raise ValueError("SCSI transfer exceeds 256 KiB limit")
    if direction == SCSI_OUT and len(data) != data_length:
        raise ValueError("data-out payload length mismatch")
    if direction != SCSI_OUT and data:
        raise ValueError("unexpected payload for non-write SCSI command")
    padded = cdb + bytes(16 - len(cdb))
    return (
        struct.pack(">BBBBIII", OP_SCSI, direction, len(cdb), 0, data_length, timeout_ms, 0)
        + padded
        + data
    )


def decode_response(payload: bytes) -> Response:
    if len(payload) < RESPONSE_HEADER.size:
        raise ValueError("truncated response payload")
    (
        operation,
        scsi_status,
        sense_valid,
        sense_key,
        asc,
        ascq,
        _reserved,
        os_error,
        transferred,
        duration_ms,
        detail_size,
        data_size,
    ) = RESPONSE_HEADER.unpack_from(payload)
    expected = RESPONSE_HEADER.size + detail_size + data_size
    if detail_size > MAX_DETAIL_BYTES or data_size > MAX_DATA_BYTES or len(payload) != expected:
        raise ValueError("malformed response sizes")
    offset = RESPONSE_HEADER.size
    detail = payload[offset : offset + detail_size].decode("utf-8", "replace")
    data = payload[offset + detail_size :]
    return Response(
        operation=operation,
        scsi_status=scsi_status,
        sense_valid=bool(sense_valid),
        sense_key=sense_key,
        asc=asc,
        ascq=ascq,
        os_error=os_error,
        transferred=transferred,
        duration_ms=duration_ms,
        detail=detail,
        data=data,
    )
