"""Linux-only test tooling; Python is not a dependency of the C++ programs.

Runs the real binaries and independently checks their TCP bytes and login state.
Uses Python's standard library only. Keep stdin pipes open to model live consoles.
"""

import contextlib
import os
from pathlib import Path
import select
import socket
import subprocess
import sys
import time
import traceback


BUILD = Path(sys.argv[1] if len(sys.argv) > 1 else "build/milestone3").resolve()
KEY = b"Milestone3Key"
CASES = []
TRANSCRIPTS = []


def encode(text):
    data = text.encode("utf-8")
    cipher = bytes(byte ^ KEY[i % len(KEY)] for i, byte in enumerate(data))
    return cipher.hex().upper().encode("ascii") + b"\0"


def decode(frame):
    assert frame.endswith(b"\0"), "Missing frame terminator"
    assert all(byte in b"0123456789ABCDEF" for byte in frame[:-1]), frame
    cipher = bytes.fromhex(frame[:-1].decode("ascii"))
    return bytes(byte ^ KEY[i % len(KEY)] for i, byte in enumerate(cipher)).decode("utf-8")


def receive(peer):
    frame = bytearray()
    while not frame.endswith(b"\0"):
        byte = peer.recv(1)
        assert byte, "Connection closed before the complete response"
        frame.extend(byte)
        assert len(frame) <= 2047, "Oversized response"
    TRANSCRIPTS.append("WIRE server -> client: " + repr(bytes(frame)))
    return decode(bytes(frame))


def send(peer, text):
    frame = encode(text)
    TRANSCRIPTS.append("WIRE client -> server: " + repr(frame))
    peer.sendall(frame)


class Program:
    def __init__(self, name, port):
        self.name = name
        self.output = bytearray()
        self.process = subprocess.Popen(
            [str(BUILD / (name + ".out")), str(port)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            bufsize=0,
        )

    def drain(self, timeout=0):
        if select.select([self.process.stdout], [], [], timeout)[0]:
            data = os.read(self.process.stdout.fileno(), 65536)
            self.output.extend(data)
            return bool(data)
        return True

    def expect(self, text, since=0):
        target = text.encode("utf-8")
        deadline = time.monotonic() + 4
        while target not in self.output[since:]:
            assert time.monotonic() < deadline, (text, self.output.decode(errors="replace"))
            assert self.drain(0.05), (text, self.output.decode(errors="replace"))
        return len(self.output)

    def type(self, text):
        self.process.stdin.write(text.encode("utf-8") + b"\n")
        self.process.stdin.flush()

    def closed(self):
        assert self.process.wait(timeout=4) == 0
        while self.drain():
            pass
        assert b"Chat closed." in self.output

    def cleanup(self):
        if self.process.poll() is None:
            self.process.terminate()
        try:
            self.process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait(timeout=2)
        while self.drain():
            pass
        TRANSCRIPTS.append(self.name.upper() + " TERMINAL:\n" + self.output.decode(errors="replace"))
        self.process.stdin.close()
        self.process.stdout.close()


def unused_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


@contextlib.contextmanager
def session(real_client=False):
    port = unused_port()
    server = Program("server", port)
    client = None
    peer = None
    try:
        server.expect("Waiting for client")
        if real_client:
            client = Program("client", port)
            client.expect("Type LOGIN to begin.")
            yield server, client
        else:
            peer = socket.create_connection(("127.0.0.1", port), timeout=4)
            server.expect("Client connected.")
            yield server, peer
    finally:
        if peer is not None:
            peer.close()
        if client is not None:
            client.cleanup()
        server.cleanup()


def login(peer):
    send(peer, "LOGIN")
    assert receive(peer) == "Password:"
    send(peer, "pass")
    assert receive(peer) == "Correct Password"


def test(test_id, description, expected):
    def register(function):
        CASES.append((test_id, description, expected, function))
        return function
    return register


@test("T1", "Incorrect password", "Wrong Password is encrypted; connection closes")
def wrong_password():
    with session() as (server, peer):
        send(peer, "LOGIN")
        assert receive(peer) == "Password:"
        send(peer, "wrong")
        assert receive(peer) == "Wrong Password"
        assert peer.recv(1) == b""
        server.closed()
    return "Received encrypted Wrong Password, then EOF; server exited normally."


@test("T2", "LOGOUT before the first LOGIN", "You must LOGIN first; same connection remains usable")
def initial_logout():
    with session() as (server, peer):
        send(peer, "LOGOUT")
        assert receive(peer) == "You must LOGIN first"
        login(peer)
    return "Received You must LOGIN first; LOGIN/pass succeeded on the same socket."


@test("T3", "Hello after LOGIN and a server reply", "Ciphertext and plaintext printed; both directions encrypted")
def conversation():
    with session() as (server, peer):
        login(peer)
        frame = encode("Hello")
        assert frame == b"050C00091C\0" and b"Hello" not in frame
        send(peer, "Hello")
        server.expect("[RX encrypted] 050C00091C")
        server.expect("[RX decrypted] Hello")
        server.expect("Client: Hello")
        server.type("Welcome")
        assert receive(peer) == "Welcome"
        server.expect("[TX decrypted] Welcome")
    return "Hello arrived as 050C00091C; server printed Hello and sent encrypted Welcome."


@test("T4", "LOGOUT, blocked message, then LOGIN again", "Logged out; message rejected; correct login restores chat")
def relogin():
    with session() as (server, peer):
        login(peer)
        send(peer, "LOGOUT")
        assert receive(peer) == "Logged out"
        send(peer, "Blocked")
        assert receive(peer) == "You must LOGIN first"
        assert b"Client: Blocked" not in server.output
        login(peer)
        send(peer, "Restored")
        server.expect("Client: Restored")
    return "Logout blocked Blocked; LOGIN/pass restored chat without reconnecting."


@test("T5", "Client and server attempt chat before LOGIN", "Both chat directions blocked")
def before_login():
    with session() as (server, peer):
        send(peer, "Hello")
        assert receive(peer) == "You must LOGIN first"
        assert b"Client: Hello" not in server.output
        server.type("BlockedServerMessage")
        server.expect("Client must LOGIN first.")
        peer.settimeout(0.15)
        try:
            data = peer.recv(1)
        except socket.timeout:
            data = None
        assert data is None, data
    return "Client got LOGIN requirement; server console rejected its message; no chat was delivered."


@test("T6", "Duplicate LOGIN while authenticated", "Already logged in; chat remains available")
def duplicate_login():
    with session() as (server, peer):
        login(peer)
        send(peer, "LOGIN")
        assert receive(peer) == "Already logged in"
        send(peer, "StillLoggedIn")
        server.expect("Client: StillLoggedIn")
    return "Received Already logged in; the next chat message was accepted."


def closing_case(party, command, state):
    with session() as (server, peer):
        if state in ("logged in", "after logout"):
            login(peer)
        if state == "after logout":
            send(peer, "LOGOUT")
            assert receive(peer) == "Logged out"
        if state == "password prompt":
            send(peer, "LOGIN")
            assert receive(peer) == "Password:"
        if party == "client":
            send(peer, command)
        else:
            server.type(command)
            assert receive(peer) == command
        assert peer.recv(1) == b""
        server.closed()
    return f"{party} {command} closed the connection while {state}; server exited normally."


for _party in ("client", "server"):
    for _command in ("bye", "exit"):
        for _state in ("logged out", "password prompt", "logged in", "after logout"):
            test(
                "T" + str(len(CASES) + 1), f"{_party} sends {_command}: {_state}",
                "Immediate closure without waiting for the other operator",
            )(lambda party=_party, command=_command, state=_state: closing_case(party, command, state))


@test("T23", "Actual client and server conversation", "LOGIN, Hello and Welcome work; server exit closes idle client")
def real_programs():
    with session(real_client=True) as (server, client):
        client.type("LOGIN")
        client.expect("Server: Password:")
        client.type("pass")
        client.expect("Server: Correct Password")
        client.type("Hello")
        server.expect("Client: Hello")
        server.type("Welcome")
        client.expect("Server: Welcome")
        client.expect("[RX encrypted] " + encode("Welcome")[:-1].decode())
        server.type("exit")
        client.closed()
        server.closed()
    return "Both compiled programs logged in and exchanged encrypted messages; exit closed the idle client."


@test("T24", "Fragmented and coalesced TCP frames", "Partial frames reassembled; consecutive frames decoded individually")
def framing():
    with session() as (server, peer):
        for byte in encode("LOGIN"):
            peer.sendall(bytes([byte]))
        assert receive(peer) == "Password:"
        peer.sendall(encode("pass") + encode("First") + encode("Second"))
        assert receive(peer) == "Correct Password"
        server.expect("Client: First")
        server.expect("Client: Second")
    return "Byte-by-byte LOGIN succeeded; combined pass/First/Second frames were processed separately."


@test("T25", "1023-byte message in each direction", "Full buffer boundary works without truncation")
def maximum_size():
    with session() as (server, peer):
        login(peer)
        text = "X" * 1023
        send(peer, text)
        server.expect("Client: " + text)
        server.type(text)
        assert receive(peer) == text
    return "Exactly 1023 plaintext bytes / 2046 hex digits were accepted in each direction."


def invalid_case(frame, diagnostic):
    with session() as (server, peer):
        peer.sendall(frame)
        assert peer.recv(1) == b""
        server.expect(diagnostic)
        server.closed()
    return f"Server printed {diagnostic} and closed without accepting a chat message."


for _description, _frame, _diagnostic in (
    ("Odd-length encrypted frame", b"A\0", "Invalid encrypted frame."),
    ("Non-hex encrypted frame", b"GG\0", "Invalid encrypted frame."),
    ("Unencrypted LOGIN attempt", b"LOGIN\0", "Invalid encrypted frame."),
    ("Oversized encrypted frame", b"A" * 2047, "Encrypted frame is too long."),
    ("Decrypted embedded null", b"4D\0", "Invalid encrypted frame."),
):
    test("T" + str(len(CASES) + 1), _description, "Malformed frame rejected; connection closes")(
        lambda frame=_frame, diagnostic=_diagnostic: invalid_case(frame, diagnostic)
    )


@test("T31", "Server exit during an incomplete incoming frame", "Keyboard remains responsive; encrypted exit closes connection")
def incomplete_frame():
    with session() as (server, peer):
        peer.sendall(b"0126")  # No terminator: the network message is unfinished.
        server.type("exit")
        assert receive(peer) == "exit"
        server.closed()
    return "Server sent encrypted exit and terminated while the incoming frame was incomplete."


@test("T32", "Client and server reject oversized console lines", "1024-byte lines discarded; following valid input still works")
def oversized_console():
    with session(real_client=True) as (server, client):
        client.type("X" * 1024)
        client.expect("Message too long.")
        client.type("LOGIN")
        client.expect("Server: Password:")
        client.type("pass")
        client.expect("Server: Correct Password")
        server.type("X" * 1024)
        server.expect("Message too long.")
        server.type("Recovered")
        client.expect("Server: Recovered")
        client.type("bye")
        client.closed()
        server.closed()
    return "Both consoles rejected 1024-byte input; subsequent login, reply and bye worked."


@test("T33", "Port argument validation", "Missing, empty, malformed and out-of-range ports rejected")
def ports():
    for name in ("client", "server"):
        for arguments in ([], [""], ["0"], ["65536"], ["abc"], ["8080x"], ["-1"]):
            result = subprocess.run(
                [str(BUILD / (name + ".out")), *arguments],
                capture_output=True, text=True, timeout=4,
            )
            assert result.returncode == 1, (name, arguments, result)
            assert "Usage:" in result.stderr or "Enter a port" in result.stderr
    return "All 14 invalid argument combinations returned status 1 with a diagnostic."


@test("T34", "Abrupt disconnect in a partial frame", "Server closes cleanly without processing incomplete plaintext")
def abrupt_disconnect():
    with session() as (server, peer):
        peer.sendall(b"0126")
        peer.shutdown(socket.SHUT_RDWR)
        server.closed()
        assert b"Client: " not in server.output
    return "EOF in an unfinished frame closed the server cleanly; no partial message was accepted."


@test("T35", "C++ cipher unit checks", "Known vectors, byte values, buffer limits and invalid inputs pass")
def cipher_checks():
    result = subprocess.run([str(BUILD / "cipher_tests.out")], capture_output=True, text=True, timeout=4)
    assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
    TRANSCRIPTS.append(result.stdout)
    return result.stdout.strip()


def main():
    rows = []
    for test_id, description, expected, function in CASES:
        TRANSCRIPTS.append(f"\n=== {test_id}: {description} ===")
        try:
            actual = function()
            passed = True
        except Exception:
            actual = traceback.format_exc()
            TRANSCRIPTS.append(actual)
            passed = False
        print(f"{test_id} {'PASS' if passed else 'FAIL'}: {description}", flush=True)
        rows.append((test_id, description, expected, actual, "PASS" if passed else "FAIL"))
    header = "# Milestone 3 actual Linux test results\n\n"
    header += "Generated by tests/test_chat.py against the compiled C++ programs.\n\n"
    header += "| Test ID | Test description | Expected output | Actual output | Pass? |\n"
    header += "| --- | --- | --- | --- | --- |\n"
    table = "\n".join("| " + " | ".join(cell.replace("|", "\\|").replace("\n", "<br>") for cell in row) + " |" for row in rows)
    (BUILD / "test-results.md").write_text(header + table + "\n", encoding="utf-8")
    (BUILD / "test-transcript.txt").write_text("\n".join(TRANSCRIPTS), encoding="utf-8")
    failures = sum(row[-1] == "FAIL" for row in rows)
    print(f"{len(rows) - failures}/{len(rows)} tests passed.", flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
