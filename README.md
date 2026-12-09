# MOAB Battleship Server

A multiplayer asynchronous Battleship server written in C. Players share a
10x10 board, register a five-cell ship, and attack any cell. Ships may overlap,
and each cell can only take damage once.

The server uses TCP sockets and `select()` to handle multiple clients. It
supports fragmented messages, multiple commands per read, and safe cleanup of
disconnected or unresponsive clients.

## Build and run

Requires Linux or WSL, GCC, and Make. No third-party libraries are needed.

```bash
make
./server 12345
```

Connect with a TCP client such as `nc`:

```bash
nc 127.0.0.1 12345
```

Each command ends with a newline:

```text
REG Alice 5 5 |
BOMB 5 3
```

`REG <name> <x> <y> <direction>` places a ship around its center. `|` varies
the y coordinate and `-` varies the x coordinate. Names contain 1-20 letters,
digits, or hyphens. `BOMB <x> <y>` attacks a cell; coordinates outside the
board count as a miss.

Replies and broadcasts include `WELCOME`, `JOIN`, `HIT`, `MISS`, `GG`,
`INVALID`, and `TAKEN`.

## Tests

Python 3 is required for the network tests; no extra Python packages are needed.

```bash
make test
```

The tests cover registration, message framing, overlapping ships, disconnects,
message length limits, and failed or blocked sends. Use `make clean` to remove
build artifacts.
