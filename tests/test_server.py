"""Protocol regressions; run with python3 tests/test_server.py ./server."""

import os
import select
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest


SERVER = os.path.abspath(sys.argv.pop(1)) if len(sys.argv) > 1 else "./server"


class Client:
    def __init__(self, sock):
        self.sock = sock
        self.buffer = b""

    def send(self, data):
        self.sock.sendall(data.encode() if isinstance(data, str) else data)

    def line(self):
        deadline = time.monotonic() + 3
        while b"\n" not in self.buffer:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([self.sock], [], [], remaining)[0]:
                raise AssertionError("Timed out waiting for a server message")
            data = self.sock.recv(4096)
            if not data:
                raise AssertionError("Unexpected disconnect")
            self.buffer += data
        line, self.buffer = self.buffer.split(b"\n", 1)
        return line.decode()

    def expect(self, *lines):
        for expected in lines:
            actual = self.line()
            if actual != expected:
                raise AssertionError(f"Expected {expected!r}, got {actual!r}")

    def silence(self):
        if self.buffer or select.select([self.sock], [], [], 0.05)[0]:
            raise AssertionError("Unexpected server output or disconnect")

    def eof(self):
        if self.buffer:
            raise AssertionError(f"Unread messages at disconnect: {self.buffer!r}")
        self.sock.settimeout(3)
        if self.sock.recv(1) != b"":
            raise AssertionError("Expected disconnect")


class ServerTests(unittest.TestCase):
    def setUp(self):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            self.port = probe.getsockname()[1]
        self.log = tempfile.TemporaryFile()
        self.server = subprocess.Popen(
            [SERVER, str(self.port)], stdout=subprocess.DEVNULL, stderr=self.log
        )
        self.clients = []
        deadline = time.monotonic() + 5
        while True:
            try:
                self.pending = self.connect()
                break
            except ConnectionRefusedError:
                if self.server.poll() is not None or time.monotonic() > deadline:
                    self.log.seek(0)
                    raise AssertionError(self.log.read().decode(errors="replace"))
                time.sleep(0.01)

    def tearDown(self):
        for client in self.clients:
            client.sock.close()
        self.server.terminate()
        try:
            self.server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.server.kill()
            self.server.wait()
        self.log.seek(0)
        errors = self.log.read().decode(errors="replace")
        self.log.close()
        self.assertNotIn("AddressSanitizer", errors)
        self.assertNotIn("runtime error:", errors)

    def connect(self):
        client = Client(socket.create_connection(("127.0.0.1", self.port), timeout=3))
        self.clients.append(client)
        return client

    def register(self, name, x=5, y=5, direction="|"):
        client = self.connect()
        client.send(f"REG {name} {x} {y} {direction}\n")
        client.expect("WELCOME", f"JOIN {name}")
        return client

    def test_registration_broadcast_and_name_rules(self):
        first = self.register("Alice-1")
        self.pending.send("REG Alice-1 5 5 |\n")
        self.pending.expect("TAKEN")
        for invalid in ["REG Alice-1 0 0 -", "REG bad! 5 5 |",
                        "REG " + "a" * 21 + " 5 5 |", "REG Bob 5 5 x"]:
            self.pending.send(invalid + "\n")
            self.pending.expect("INVALID")
        self.pending.send("REG Bob 5 5 -\n")
        self.pending.expect("WELCOME", "JOIN Bob")
        first.expect("JOIN Bob")

    def test_fragmented_registration_and_attack(self):
        self.pending.send("REG Al")
        self.pending.silence()
        self.pending.send("ice 5 5 |")
        self.pending.silence()
        self.pending.send("\nBOMB 0")
        self.pending.expect("WELCOME", "JOIN Alice")
        self.pending.silence()
        self.pending.send(" 0\n")
        self.pending.expect("MISS Alice 0 0")

    def test_coalesced_messages_over_1024_bytes(self):
        client = self.register("Alice")
        client.send("BOMB 0 0\n" * 150)
        client.expect(*(["MISS Alice 0 0"] * 150))

    def test_registration_and_attacks_in_one_write(self):
        self.pending.send("REG Alice 5 5 |\nBOMB 5 3\nBOMB 5 4\n")
        self.pending.expect("WELCOME", "JOIN Alice", "HIT Alice 5 3 Alice",
                            "HIT Alice 5 4 Alice")

    def test_out_of_bounds_bombs_are_broadcast_misses(self):
        first = self.register("Alice")
        second = self.register("Bob")
        first.expect("JOIN Bob")
        for x, y in [(-1, 42), (10, 10), (-2147483648, 2147483647)]:
            first.send(f"BOMB {x} {y}\n")
            first.expect(f"MISS Alice {x} {y}")
            second.expect(f"MISS Alice {x} {y}")
        self.pending.silence()

    def test_directions_match_assignment_examples(self):
        first = self.register("Horizontal", 3, 4, "-")
        first.send("BOMB 1 4\nBOMB 3 2\n")
        first.expect("HIT Horizontal 1 4 Horizontal", "MISS Horizontal 3 2")
        second = self.register("Vertical", 3, 4, "|")
        first.expect("JOIN Vertical")
        second.send("BOMB 3 2\n")
        first.expect("HIT Vertical 3 2 Vertical")
        second.expect("HIT Vertical 3 2 Vertical")

    def test_repeated_damage_and_self_destruction(self):
        client = self.register("Alice")
        client.send("BOMB 5 3\nBOMB 5 3\n")
        client.expect("HIT Alice 5 3 Alice", "MISS Alice 5 3")
        for y in range(4, 8):
            client.send(f"BOMB 5 {y}\n")
            client.expect(f"HIT Alice 5 {y} Alice")
        client.expect("GG Alice")
        client.eof()
        self.pending.send("REG Alice 5 5 |\n")
        self.pending.expect("WELCOME", "JOIN Alice")

    def test_overlapping_ships_and_attacker_die_together(self):
        first = self.register("Victim")
        attacker = self.register("Attacker")
        first.expect("JOIN Attacker")
        observer = self.register("Observer", 0, 5, "|")
        first.expect("JOIN Observer")
        attacker.expect("JOIN Observer")
        for y in range(3, 8):
            attacker.send(f"BOMB 5 {y}\n")
            expected = {f"HIT Attacker 5 {y} Victim",
                        f"HIT Attacker 5 {y} Attacker"}
            for client in [first, attacker, observer]:
                self.assertEqual({client.line(), client.line()}, expected)
        self.assertEqual({observer.line(), observer.line()}, {"GG Victim", "GG Attacker"})
        attacker.expect("GG Attacker")
        attacker.eof()
        first.expect("GG Attacker", "GG Victim")
        first.eof()
        observer.send("BOMB 5 7\n")
        observer.expect("MISS Observer 5 7")

    def test_invalid_messages_and_integer_overflow(self):
        client = self.register("Alice")
        invalid = [b"", b"BOMB 0", b"BOMB 0 0 junk", b"BOMB 0 0\0junk",
                   b"BOMB 9999999999999999999999999999 0", b"BOMB 1x 2",
                   b"REG Alice 5 5 |", b"BOMB 2147483648 0"]
        for message in invalid:
            client.send(message + b"\n")
            client.expect("INVALID")
        client.send("BOMB +0 0\r\n")
        client.expect("MISS Alice 0 0")

    def test_100_byte_boundary_and_recovery(self):
        self.pending.send("x" * 100)
        self.pending.silence()
        self.pending.send("\nREG Alice 5 5 |\n")
        self.pending.expect("INVALID", "WELCOME", "JOIN Alice")

    def test_101_bytes_without_newline_disconnect(self):
        self.pending.send("x" * 70)
        self.pending.silence()
        self.pending.send("x" * 31)
        self.pending.eof()
        client = self.register("StillAlive")
        client.send("BOMB 0 0\n")
        client.expect("MISS StillAlive 0 0")

    def test_registered_overlong_message_broadcasts_gg(self):
        first = self.register("Alice")
        second = self.register("Bob")
        first.expect("JOIN Bob")
        first.send("x" * 101)
        first.expect("GG Alice")
        first.eof()
        second.expect("GG Alice")

    def test_exact_1024_byte_read_does_not_overflow(self):
        self.pending.send(b"x" * 1024)
        try:
            self.pending.eof()
        except ConnectionResetError:
            pass  # Closing with unread inbound data may reset TCP.
        self.assertIsNone(self.server.poll())
        self.register("Survivor")

    def test_disconnect_clears_ship_and_releases_name(self):
        first = self.register("Alice")
        second = self.register("Bob", 0, 5, "|")
        first.expect("JOIN Bob")
        first.sock.close()
        second.expect("GG Alice")
        second.send("BOMB 5 5\n")
        second.expect("MISS Bob 5 5")
        self.pending.send("REG Alice 5 5 |\n")
        self.pending.expect("WELCOME", "JOIN Alice")
        second.expect("JOIN Alice")

    def test_unregistered_disconnect_does_not_leak_descriptors(self):
        baseline = len(os.listdir(f"/proc/{self.server.pid}/fd"))
        for _ in range(150):
            sock = socket.create_connection(("127.0.0.1", self.port), timeout=3)
            sock.sendall(b"REG unfinished")
            sock.close()
        deadline = time.monotonic() + 3
        while len(os.listdir(f"/proc/{self.server.pid}/fd")) > baseline:
            self.assertLess(time.monotonic(), deadline, "Leaked connection descriptors")
            time.sleep(0.01)
        self.register("AfterChurn")

    def test_reset_during_broadcast_keeps_server_alive(self):
        first = self.register("Alice")
        second = self.register("Bob")
        first.expect("JOIN Bob")
        second.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        second.sock.close()
        first.send("BOMB 0 0\n")
        self.assertEqual({first.line(), first.line()}, {"GG Bob", "MISS Alice 0 0"})
        first.send("BOMB 0 0\n")
        first.expect("MISS Alice 0 0")


if __name__ == "__main__":
    unittest.main(verbosity=2)
