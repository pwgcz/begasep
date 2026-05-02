from __future__ import annotations
import random
import socket
from src.protocol import (
    BEGASEP_NUM_MIN,
    BEGASEP_NUM_MAX,
    MSG_ACCEPT_LEN,
    MSG_RESULT_LEN,
    build_open,
    build_bet,
    AcceptMsg,
    ResultMsg,
)


class ProtocolError(Exception):
    pass


class BegasepClient:
    def __init__(self, host: str, port: int, timeout: float = 30.0) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self._sock: socket.socket | None = None
        self._client_id: int | None = None

    def connect(self) -> None:
        af, socktype, proto, _, sockaddr = socket.getaddrinfo(
            self.host, self.port, type=socket.SOCK_STREAM
        )[0]
        self._sock = socket.socket(af, socktype, proto)
        self._sock.settimeout(self.timeout)
        self._sock.connect(sockaddr)

    def close(self) -> None:
        if self._sock is not None:
            self._sock.close()
            self._sock = None

    # Context manager

    def __enter__(self) -> BegasepClient:
        self.connect()
        return self

    def __exit__(self, exc_type, exc_value, exc_traceback) -> None:
        self.close()

    def _send(self, data: bytes) -> None:
        assert self._sock is not None
        self._sock.sendall(data)

    def _recv_exact(self, n: int) -> bytes:
        assert self._sock is not None
        buf = bytearray()
        while len(buf) < n:
            chunk = self._sock.recv(n - len(buf))
            if not chunk:
                raise ConnectionError("Server closed connection")
            buf.extend(chunk)
        return bytes(buf)

    #
    # Protocol methods
    #
    def open(self) -> AcceptMsg:
        """
        Send BEGASEP_OPEN, receive and return BEGASEP_ACCEPT.
        """
        self._send(build_open())
        data = self._recv_exact(MSG_ACCEPT_LEN)
        accept = AcceptMsg.decode(data)
        self._client_id = accept.client_id
        return accept

    def bet(self, number: int) -> ResultMsg:
        """
        Send BEGASEP_BET and wait for BEGASEP_RESULT.
        """
        self.send_bet(number)
        return self.recv_result()

    def send_bet(self, number: int) -> None:
        """
        Send BEGASEP_BET without waiting for the result.
        """
        if self._client_id is None:
            raise ProtocolError("Must call open() before bet()")
        self._send(build_bet(self._client_id, number))

    def recv_result(self) -> ResultMsg:
        """
        Wait for BEGASEP_RESULT. Call after send_bet().
        """
        data = self._recv_exact(MSG_RESULT_LEN)
        return ResultMsg.decode(data)

    def send_raw(self, data: bytes) -> None:
        self._send(data)

    def recv_raw(self, n: int) -> bytes:
        try:
            return self._recv_exact(n)
        except ConnectionError:
            return b""

    def is_closed(self) -> bool:
        assert self._sock is not None
        try:
            self._sock.settimeout(0.5)
            data = self._sock.recv(1)
            return data == b""
        except TimeoutError:
            return False
        except OSError:
            return True
        finally:
            self._sock.settimeout(self.timeout)

    @staticmethod
    def random_bet(
        num_min: int = BEGASEP_NUM_MIN, num_max: int = BEGASEP_NUM_MAX
    ) -> int:
        return random.randint(num_min, num_max)

    @staticmethod
    def format_number(n: int) -> str:
        return f" (0x{n:08x})"
