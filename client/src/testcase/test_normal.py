from src.client import BegasepClient
from src.protocol import BEGASEP_NUM_MIN, BEGASEP_NUM_MAX


def test_full_flow(accepted_client: BegasepClient) -> None:
    result = accepted_client.bet(accepted_client.random_bet())
    assert result.winning_number >= BEGASEP_NUM_MIN
    assert result.winning_number <= BEGASEP_NUM_MAX
    assert result.status in (0, 1)


def test_accept_range(connected_client: BegasepClient) -> None:
    accept = connected_client.open()
    assert accept.num_min == BEGASEP_NUM_MIN
    assert accept.num_max == BEGASEP_NUM_MAX
    assert accept.num_min < accept.num_max
