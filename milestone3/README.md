# Milestone 3: encrypted TCP chat

This milestone extends Milestone 2. The original [client](../client.cpp) and [server](../server.cpp) remain at the repository root; this directory contains the new version.

## Files to submit

- [client.cpp](client.cpp): client connection, console input and encrypted messages.
- [server.cpp](server.cpp): server connection, authentication and chat permissions.
- [security.h](security.h): manually implemented cipher and shared socket/input helpers. Keep it beside both source files when compiling.
- [REPORT.md](REPORT.md): design, encryption explanation, discussion notes and test evidence.

No encryption library or third-party C++ library is used. The only standard/system headers included are from the coursework's accepted list. The [tests](tests/) and [GitHub workflow](../.github/workflows/milestone3.yml) are development tools, not dependencies of the submitted programs.

## Compile on Linux

Use a Linux terminal or an installed WSL Linux distribution with `g++`. Windows PowerShell alone cannot compile these POSIX socket programs.

From the repository root:

```bash
mkdir -p build/milestone3
g++ -std=c++11 -Wall -Wextra -Wpedantic -Werror milestone3/server.cpp -o build/milestone3/server.out
g++ -std=c++11 -Wall -Wextra -Wpedantic -Werror milestone3/client.cpp -o build/milestone3/client.out
```

Alternatively, inside this directory:

```bash
g++ -std=c++11 server.cpp -o server.out
g++ -std=c++11 client.cpp -o client.out
```

## Run in two Linux terminals

Start the server from the repository root:

```bash
./build/milestone3/server.out 8080
```

Start the client in a second terminal:

```bash
./build/milestone3/client.out 8080
```

1. At the client, enter `LOGIN` and press Enter.
2. At `Password:`, enter `pass`. The server replies `Correct Password`. A wrong password produces `Wrong Password` and closes the connection.
3. Type `Hello` at the client. The server prints the encrypted value `050C00091C` and the decrypted `Hello`.
4. Type a reply in the server terminal. The client also prints its encrypted and decrypted forms. Either side may type a message without waiting for a turn.
5. Enter `LOGOUT` at the client. The connection stays open, but chat is blocked until `LOGIN` and `pass` succeed again.
6. Enter `bye` or `exit` at either terminal to close, including before login and at the password prompt.

Commands are case sensitive. The maximum input is 1023 bytes per line; spaces are supported. The server accepts one connection per run; restart it after a disconnect. Keep both terminals open: end of console input also closes that endpoint. Both programs retain Milestone 2's localhost address (`127.0.0.1`).

The hardcoded shared key is `Milestone3Key`, and the password stored only in the server source is `pass`. The cipher is **repeating-key XOR**, implemented by hand. This is an educational classical cipher; it does not provide modern protection against an active man-in-the-middle. Full limitations are in the report. Plaintext, including the demonstration password, is printed locally as required by the brief.

## Repeat the tests on Linux

After compiling the two programs above:

```bash
g++ -std=c++11 -Wall -Wextra -Wpedantic -Werror milestone3/tests/cipher_tests.cpp -o build/milestone3/cipher_tests.out
python3 milestone3/tests/test_chat.py build/milestone3
```

Python 3 is used only to test the real Linux executables and examine their TCP frames. It is not needed to run the client or server. The harness writes an expected/actual/pass table and terminal transcripts into `build/milestone3/`. GitHub Actions runs the same commands and uploads these files as the `milestone3-test-evidence` artifact.

**Verified: 35/35 tests passed on Linux**, with all three C++ targets compiling under the strict flags above. See the [successful workflow](https://github.com/omarahmedhal-collab/os-code/actions/runs/47458267216), [actual test table](evidence/test-results.md), and [recorded terminal/TCP evidence](evidence/test-transcript.txt).
