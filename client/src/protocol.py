from __future__ import annotations
from dataclasses import dataclass
import struct

BEGASEP_VER = 1
BEGASEP_NUM_MIN = 0xE0FFFF00
BEGASEP_NUM_MAX = 0xE0FFFFAA

MSG_OPEN = 1
MSG_ACCEPT = 2
MSG_BET = 3
MSG_RESULT = 4

MSG_OPEN_LEN = 4
MSG_ACCEPT_LEN = 12
MSG_BET_LEN = 8
MSG_RESULT_LEN = 9

NUM_CLIENTS = 40
PORT = 2222


def encode_header(msg_type: int, total_len: int, client_id: int) -> bytes:
    byte0 = ((BEGASEP_VER & 0x07) << 5) | (total_len & 0x1F)
    return struct.pack(">BBH", byte0, msg_type, client_id)


@dataclass
class Header:
    ver: int
    length: int
    msg_type: int
    client_id: int

    @staticmethod
    def decode(data: bytes) -> Header:
        byte0, msg_type, client_id = struct.unpack(">BBH", data[:4])
        ver = (byte0 >> 5) & 0x07
        length = byte0 & 0x1F
        if ver != BEGASEP_VER:
            raise ValueError(f"Bad version: {ver}, expected {BEGASEP_VER}")
        return Header(ver, length, msg_type, client_id)


# client -> server


def build_open() -> bytes:
    return encode_header(MSG_OPEN, MSG_OPEN_LEN, client_id=0)


def build_bet(client_id: int, number: int) -> bytes:
    header = encode_header(MSG_BET, MSG_BET_LEN, client_id)
    payload = struct.pack(">I", number)  # big-endian uint32
    return header + payload


# server -> client


@dataclass
class AcceptMsg:
    client_id: int
    num_min: int
    num_max: int

    @staticmethod
    def decode(data: bytes) -> AcceptMsg:
        hdr = Header.decode(data)
        if hdr.msg_type != MSG_ACCEPT:
            raise ValueError(f"Expected ACCEPT(2), got {hdr.msg_type}")
        if hdr.length != MSG_ACCEPT_LEN:
            raise ValueError(f"Bad ACCEPT length: {hdr.length}")
        num_min, num_max = struct.unpack(">II", data[4:12])
        return AcceptMsg(hdr.client_id, num_min, num_max)


@dataclass
class ResultMsg:
    client_id: int
    status: int  # 1 = won, 0 = lost
    winning_number: int

    @property
    def won(self) -> bool:
        return self.status == 1

    @staticmethod
    def decode(data: bytes) -> ResultMsg:
        hdr = Header.decode(data)
        if hdr.msg_type != MSG_RESULT:
            raise ValueError(f"Expected RESULT(4), got {hdr.msg_type}")
        if hdr.length != MSG_RESULT_LEN:
            raise ValueError(f"Bad RESULT length: {hdr.length}")
        status = data[4]
        (winning,) = struct.unpack(">I", data[5:9])
        return ResultMsg(hdr.client_id, status, winning)
