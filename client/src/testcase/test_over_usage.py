import pytest
from src.client import BegasepClient
from src.protocol import NUM_CLIENTS, BEGASEP_NUM_MAX, BEGASEP_NUM_MIN, PORT


@pytest.mark.parametrize("host", ["::1", "127.0.0.1"])
def test_over_usage(host: str) -> None:
    clients: list[BegasepClient] = []
    bet_numbers: list[int] = []
    try:
        for _ in range(NUM_CLIENTS):
            c = BegasepClient(host, PORT)
            c.connect()
            c.open()
            bet_num = c.random_bet()
            c.send_bet(bet_num)
            clients.append(c)
            bet_numbers.append(bet_num)

        extra = BegasepClient(host, PORT)
        extra.connect()
        try:
            data = extra.recv_raw(1024)
            assert data == b"", f"expected EOF, got {data.hex()!r}"
        except (ConnectionResetError, OSError):
            pass
        finally:
            extra.close()

        for c, bet_num in zip(clients, bet_numbers):
            result = c.recv_result()
            assert BEGASEP_NUM_MIN <= result.winning_number <= BEGASEP_NUM_MAX
            assert result.status in (0, 1)
            print(
                f"client {c._client_id}: "
                f"bet {c.format_number(bet_num)}  "
                f"winning {c.format_number(result.winning_number)}  "
                f"{'WON' if result.won else 'lost'}"
            )

    finally:
        for c in clients:
            c.close()
