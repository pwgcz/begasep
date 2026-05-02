# BEGASEP — Betting Game Server Protocol

A TCP betting game server implementing the BEGASEP binary protocol.

---

## Overview

Clients connect and receive an allowed number range. Each client places one bet
by picking a number within that range. Every 15 seconds the server draws a
random winning number, notifies all clients that have placed a bet whether they
won or lost, then closes those connections.


## Defines

```c
#define BEGASEP_NUM_CLIENTS  40          /* max simultaneous clients        */
#define BEGASEP_NUM_MIN      0xe0ffff00  /* inclusive lower bound of range  */
#define BEGASEP_NUM_MAX      0xe0ffffaa  /* inclusive upper bound of range  */
```

`BEGASEP_NUM_CLIENTS` must support any value in the range **1 – 64 500**.


## Server requirements

| # | Requirement |
|---|-------------|
| 1 | Listen on TCP **port 2222**, accepting both **IPv4 and IPv6** connections. |
| 2 | Handle up to `BEGASEP_NUM_CLIENTS` simultaneous clients. |
| 3 | If the client limit is reached, **tear down the incoming TCP connection** immediately. |
| 4 | Assign each client a **unique client ID** in `0 .. BEGASEP_NUM_CLIENTS-1`; IDs may be reused after a client disconnects. |
| 5 | Any **protocol breach** (wrong message order, out-of-range bet, bad header) must result in an **immediate connection teardown**. |
| 6 | A client may send `BEGASEP_BET` **only once** and only after receiving `BEGASEP_ACCEPT`. |
| 7 | A betting run fires **every 15 seconds**, but **only when at least one client is connected**. |
| 8 | The betting run picks a random number in `[NUM_MIN, NUM_MAX]`, sends `BEGASEP_RESULT` to every client that placed a bet, **prints each winner** to stdout/syslog, then closes those connections. |
| 9 | The program must run **forever without operator interaction**. |


## Protocol specification

All multi-byte fields are in **network byte order (big-endian)**.

### Common header — 4 bytes, present in every message

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Ver |  Len    |     Type      |          Client Id            |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field | Bits | Description |
|-------|------|-------------|
| `Ver` | 7–5 of byte 0 | Protocol version — always **1** |
| `Len` | 4–0 of byte 0 | Total message length **in bytes**, including the header |
| `Type` | byte 1 | Message type (see below) |
| `Client Id` | bytes 2–3 | Assigned by the server in `BEGASEP_ACCEPT`; **must be 0** in `BEGASEP_OPEN`; must match the assigned ID in all subsequent messages |

---

### BEGASEP_OPEN — Type 1 (client → server)

**Total length: 4 bytes** (header only, no payload)


### BEGASEP_ACCEPT — Type 2 (server → client)

**Total length: 12 bytes**

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|            [common header — Client Id set to assigned id]     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                   Lower end of number range                   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                   Upper end of number range                   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field | Value |
|-------|-------|
| `Client Id` | Unique ID assigned by the server, `0 .. BEGASEP_NUM_CLIENTS-1` |
| Lower end | `BEGASEP_NUM_MIN` (`0xe0ffff00`) |
| Upper end | `BEGASEP_NUM_MAX` (`0xe0ffffaa`) |


### BEGASEP_BET — Type 3 (client → server)

**Total length: 8 bytes**

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|            [common header — Client Id set to assigned id]     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Betting number                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```



### BEGASEP_RESULT — Type 4 (server → client)

**Total length: 9 bytes** *(non-word-aligned)*

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|            [common header — Client Id set to assigned id]     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|    Status     |                Winning number ...             |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| ...cont.      |
+-+-+-+-+-+-+-+-+
```

## Wire format cheat-sheet

| Message | Dir | Len | byte 0 | byte 1 | bytes 2–3 | payload |
|---------|-----|-----|--------|--------|-----------|---------|
| OPEN    | C→S | 4   | `0x24` | `0x01` | `0x0000`  | — |
| ACCEPT  | S→C | 12  | `0x2C` | `0x02` | client id | `uint32` NUM_MIN + `uint32` NUM_MAX |
| BET     | C→S | 8   | `0x28` | `0x03` | client id | `uint32` betting number |
| RESULT  | S→C | 9   | `0x29` | `0x04` | client id | `uint8` status + `uint32` winning number |

