from collections.abc import Generator
import pytest
from src.client import BegasepClient
from src.protocol import PORT


@pytest.fixture(params=["::1", "127.0.0.1"], ids=["ipv6", "ipv4"])
def connected_client(
    request: pytest.FixtureRequest,
) -> Generator[BegasepClient, None, None]:
    c = BegasepClient(request.param, PORT)
    c.connect()
    yield c
    c.close()


@pytest.fixture(params=["::1", "127.0.0.1"], ids=["ipv6", "ipv4"])
def accepted_client(
    request: pytest.FixtureRequest,
) -> Generator[BegasepClient, None, None]:
    c = BegasepClient(request.param, PORT)
    c.connect()
    c.open()
    yield c
    c.close()
