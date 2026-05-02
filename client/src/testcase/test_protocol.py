import struct
from src.client import BegasepClient
from src.protocol import (
    BEGASEP_NUM_MIN,
    BEGASEP_NUM_MAX,
    MSG_OPEN,
    MSG_OPEN_LEN,
    build_bet,
    PORT,
)


def _build_open_bad_ver(version: int) -> bytes:
    byte0 = ((version & 0x07) << 5) | (MSG_OPEN_LEN & 0x1F)
    return struct.pack(">BBH", byte0, MSG_OPEN, 0)


def test_bad_version(accepted_client: BegasepClient) -> None:
    bad = _build_open_bad_ver(version=7)
    # Re-connect a fresh client so we can send the bad header as first message
    c = BegasepClient(accepted_client.host, PORT)
    c.connect()
    try:
        c.send_raw(bad)
        assert c.is_closed(), "server should close on bad protocol version"
    finally:
        c.close()


def test_wrong_first_message_type(accepted_client: BegasepClient) -> None:
    c = BegasepClient(accepted_client.host, PORT)
    c.connect()
    try:
        c.send_raw(build_bet(0, BEGASEP_NUM_MIN))
        assert c.is_closed(), "server should close when first message is not OPEN"
    finally:
        c.close()


def test_bet_below_min(accepted_client: BegasepClient) -> None:
    assert accepted_client._client_id is not None
    accepted_client.send_raw(build_bet(accepted_client._client_id, BEGASEP_NUM_MIN - 1))
    assert accepted_client.is_closed(), "server should close on out-of-range bet"


def test_bet_above_max(accepted_client: BegasepClient) -> None:
    assert accepted_client._client_id is not None
    accepted_client.send_raw(build_bet(accepted_client._client_id, BEGASEP_NUM_MAX + 1))
    assert accepted_client.is_closed(), "server should close on out-of-range bet"


def test_wrong_client_id_in_bet(accepted_client: BegasepClient) -> None:
    assert accepted_client._client_id is not None
    wrong_id = (accepted_client._client_id + 1) % 40
    accepted_client.send_raw(build_bet(wrong_id, BEGASEP_NUM_MIN))
    assert accepted_client.is_closed(), "server should close on client_id mismatch"


def test_data_after_bet(accepted_client: BegasepClient) -> None:
    assert accepted_client._client_id is not None
    accepted_client.send_bet(BEGASEP_NUM_MIN)
    # send another BET while already in BETTING state
    accepted_client.send_raw(build_bet(accepted_client._client_id, BEGASEP_NUM_MIN))
    assert accepted_client.is_closed(), (
        "server should close on unexpected data in BETTING state"
    )
