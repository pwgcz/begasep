import pytest
from src.client import BegasepClient
from src.protocol import BEGASEP_NUM_MAX, BEGASEP_NUM_MIN, PORT, NUM_CLIENTS


@pytest.mark.parametrize("host", ["::1", "127.0.0.1"])
def test_max_clients_all_bet(host: str) -> None:
    clients: list[BegasepClient] = []
    bet_numbers: list[int] = []
    try:
        for _ in range(NUM_CLIENTS):
            c = BegasepClient(host, PORT)
            c.connect()
            accept = c.open()
            assert accept.client_id >= 0
            bet_num = c.random_bet()
            c.send_bet(bet_num)
            clients.append(c)
            bet_numbers.append(bet_num)

        for c, bet_num in zip(clients, bet_numbers):
            result = c.recv_result()
            assert BEGASEP_NUM_MIN <= result.winning_number <= BEGASEP_NUM_MAX
            assert result.status in (0, 1)
    finally:
        for c in clients:
            c.close()
