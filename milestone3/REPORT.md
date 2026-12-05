# Milestone 3 report: encrypted client/server communication

## 1. Aim and deliverables

Milestone 3 extends the existing Linux TCP chat with symmetric encryption, explicit login/logout, and chat permissions enforced by the server. The original Milestone 2 [client](../client.cpp) and [server](../server.cpp) remain unchanged. The new [client.cpp](client.cpp), [server.cpp](server.cpp), and [security.h](security.h) form the Milestone 3 application.

The [run instructions](README.md) show compilation and a two-terminal demonstration. This implementation retains the previous milestone's single-client, localhost design. Both endpoints use `127.0.0.1`; the port is supplied on the command line.

## 2. Code design

### Client and server setup

Each `main` checks that exactly one port argument exists and uses `strtol` to validate it. The allowed range is 1–65535. Empty arguments and trailing non-numeric characters are rejected. A socket is created with `AF_INET` (IPv4) and `SOCK_STREAM` (TCP).

The server sets `SO_REUSEADDR`, fills a zero-initialized `sockaddr_in`, calls `bind`, then `listen` and `accept`. The listener is closed once a single connection is accepted. The connected socket stays open across `LOGOUT` and another successful `LOGIN`. Restart the server after the connection closes to accept a new client.

The client fills a matching address and calls `connect`. `htons` and `htonl` convert port/address values into network byte order. Every setup failure reports an error and closes any opened socket before returning.

### Shared security and transport module

[security.h](security.h) provides these small functions to both programs:

| Function | Purpose and reason |
| --- | --- |
| `encrypt` | XOR plaintext with the repeated shared key, then encode the resulting bytes as uppercase hexadecimal. |
| `hexValue` | Convert a hexadecimal digit to 0–15; return -1 for an invalid character. |
| `decrypt` | Validate hexadecimal length/digits, reconstruct the cipher bytes and XOR with the same key. Reject embedded plaintext nulls. |
| `sendMessage` | Encrypt every outgoing application message, print encrypted/plain forms, and loop until all frame bytes have been sent. |
| `receiveMessage` | Read one ready byte, retain an incomplete frame, and decrypt only after its terminator arrives. Print both forms of a valid frame. |
| `readConsoleLine` | Read console input without buffered read-ahead; retain partial lines and discard an entire oversized line safely. |
| `waitForInput` | Use `select` to wait for either the socket or standard input so either endpoint can speak or close without waiting for a turn. |
| `isExit` | Recognize the exact strings `bye` and `exit`. |
| `parsePort` | Validate the command-line argument before attempting to use a socket. |

The shared header is project source, not an imported encryption library. Header guards avoid duplicate definitions within one translation unit. Functions are `inline` so including their definitions from more than one source file is valid. Each program is compiled separately and needs the shared header alongside its source.

### Authentication state machine

Only the server stores and checks `STORED_PASSWORD`, whose demonstration value is `pass`. The client sends commands and displays responses; no client-side flag can bypass the server's checks.

| Current state | Received plaintext | Action and next state |
| --- | --- | --- |
| Any connected state | `bye` or `exit` | Close the connection immediately. This check happens before checking a password. |
| `LOGGED_OUT` | `LOGIN` | Send encrypted `Password:`; enter `WAITING_FOR_PASSWORD`. |
| `LOGGED_OUT` | Any other line, including `LOGOUT` or chat | Send encrypted `You must LOGIN first`; remain logged out. |
| `WAITING_FOR_PASSWORD` | `pass` | Send encrypted `Correct Password`; enter `LOGGED_IN`. |
| `WAITING_FOR_PASSWORD` | Any other non-closing line | Send encrypted `Wrong Password`; close the connection. |
| `LOGGED_IN` | `LOGIN` | Send encrypted `Already logged in`; stay logged in. |
| `LOGGED_IN` | `LOGOUT` | Send encrypted `Logged out`; enter `LOGGED_OUT` without closing the socket. |
| `LOGGED_IN` | Any other line | Accept and display the chat message; stay logged in. |

At the password prompt, the next non-closing line is treated as a password, even if it says `LOGIN` or `LOGOUT`. A wrong password closes the connection, matching the coursework's sample expectation. After logging out, another `LOGIN` and the correct password are required. Server console chat is also rejected while the client is unauthenticated; the local closing commands remain available.

## 3. Encryption methodology

**Chosen algorithm: repeating-key XOR, a manually implemented symmetric classical cipher.** Both programs use the same hardcoded key `Milestone3Key`. No cryptography library, hashing library or external package is used.

For plaintext byte `P[i]` and key `K` of length `L`:

```text
C[i] = P[i] XOR K[i % L]
P[i] = C[i] XOR K[i % L]
```

XOR is its own inverse: `(a XOR b) XOR b = a`. The modulo operator wraps the key index back to zero after its last byte. Each message starts with key index zero.

Example for `Hello`:

| Position | Plain character | Plain byte (hex) | Key character | Key byte (hex) | XOR result (hex) |
| --- | --- | --- | --- | --- | --- |
| 0 | H | 48 | M | 4D | 05 |
| 1 | e | 65 | i | 69 | 0C |
| 2 | l | 6C | l | 6C | 00 |
| 3 | l | 6C | e | 65 | 09 |
| 4 | o | 6F | s | 73 | 1C |

Thus the encrypted bytes are `05 0C 00 09 1C`, transmitted as the text `050C00091C`. Hexadecimal encoding represents encrypted bytes with printable characters; it is not itself encryption. An encrypted zero byte becomes the characters `00`, so it cannot accidentally terminate the frame.

`LOGIN` becomes `01262B2C3D`, and `pass` becomes `3D081F16`. Login commands, password challenges, supplied passwords, authentication results, logout commands/results, normal chat, and closing commands all pass through the same encryption function before reaching `send`.

### Framing and buffer sizes

TCP is a byte stream and does not preserve message boundaries. Milestone 2's null-terminated framing is retained, but the frame body is now hexadecimal ciphertext:

```text
uppercase hexadecimal ciphertext | one null terminator
```

The final null byte is transport framing metadata; it does not contain application plaintext. `SIZE` is 1024, allowing at most 1023 plaintext bytes and one local string terminator. `WIRE_SIZE` is 2047, allowing 2046 hexadecimal characters and the frame terminator.

`sendMessage` handles partial sends by advancing the pointer and reducing the remaining byte count. `MSG_NOSIGNAL` prevents a disconnected peer from terminating the process with `SIGPIPE`. The receive helper retains one incomplete frame per connection and consumes bytes only when `select` reports readiness. Fragmented frames are reassembled, and frames arriving together are decoded individually. Odd-length frames, non-hex characters, embedded plaintext nulls, and oversized ciphertext are rejected by closing the connection.

Console input is also assembled incrementally. This avoids blocking the socket while a line is incomplete and avoids buffered `cin` hiding piped input from `select`. Spaces work. A line longer than 1023 bytes is discarded through its newline and produces a local error; its valid-looking prefix is never sent as a separate message. End of console input closes that endpoint.

### Permitted libraries

The application includes only `<iostream>`, `<cstring>`, `<stdlib.h>`, `<unistd.h>`, `<arpa/inet.h>`, and `<sys/socket.h>`, all from the accepted list. It does not use `std::string`, containers, threading packages, or external cryptography. On the tested Linux/glibc environment, the allowed socket headers also expose the declarations for `select`, `fd_set` and their macros; other platforms may require different headers and are outside this Linux assignment target.

Python's standard library is used exclusively by the separate automated test runner. Neither application links to Python or requires it to run. The C++ cipher unit tests also use only the shared header and its permitted includes.

## 4. Security scope and limitations

This meets the brief's permission to implement a classical symmetric cipher: application plaintext is encrypted at the sending endpoint and decrypted at the receiving endpoint. A basic packet viewer sees hexadecimal ciphertext and framing rather than readable messages.

Repeating-key XOR is an educational algorithm. Repeated keys and predictable commands make it vulnerable to known-plaintext analysis; there is no nonce, message authentication tag, replay protection or authenticated key exchange. An active man-in-the-middle can modify ciphertext, and this implementation does not detect all such changes. It must not be described as modern, production-grade secure messaging or protection against a capable active attacker.

The password and key are hardcoded for coursework. The endpoint logs intentionally print decrypted data, including the demonstration password, because the brief requests encrypted and decrypted text. These logs are evidence of endpoint behavior, not password secrecy on the local machine. Modern deployment would require authenticated encryption and secure credential/key management, outside this assignment's no-cryptography-library implementation.

## 5. Validation and evidence

The [GitHub Actions workflow](../.github/workflows/milestone3.yml) builds the client, server and C++ cipher tests on Ubuntu with C++11, `-Wall -Wextra -Wpedantic -Werror`. The [integration runner](tests/test_chat.py) launches the real executables, sends independently encrypted TCP frames, inspects received bytes, and checks terminal output and disconnect behavior. It also runs a real compiled client against a real compiled server.

The suite contains 35 cases. Its generated expected/actual/pass table and terminal transcripts are uploaded as `milestone3-test-evidence`. The Linux run and actual results will be recorded here after execution; local syntax/vector checks alone are not treated as proof that the applications compile or communicate.

## 6. Discussion preparation

| Construct | Meaning in this implementation |
| --- | --- |
| `const char*` | A pointer to characters that this function must not modify; used for input text. |
| `char buffer[]` | An output buffer passed as a pointer to its first element; the caller provides the required capacity. |
| `NetworkInput&` / `ConsoleInput&` | References let a helper retain the caller's partial input across loop iterations. |
| `unsigned char` | Treats data as byte values rather than signed characters during encryption. |
| `^` | Bitwise XOR, used for both encryption and decryption. |
| `%` | Modulo, used to repeat the key without reading beyond it. |
| `>> 4` and `& 15` | Extract the high and low four-bit halves for hexadecimal encoding. |
| `(high << 4) \| low` | Combine two hexadecimal digits into the original encrypted byte. |
| `strlen` | Count bytes before a text string's final null; raw ciphertext is hex-encoded before this is used on it. |
| `strcmp(a, b) == 0` | Test whether two null-terminated strings are exactly equal, including letter case. |
| `static_cast` | Make a numeric conversion explicit, such as length to `int` or cipher value to a byte. |
| `reinterpret_cast<sockaddr*>` | Pass the IPv4 address through the generic socket API's required address pointer type. |
| `fd_set`, `FD_ZERO`, `FD_SET`, `FD_ISSET` | Build the descriptor set to watch and inspect readiness after `select`. |
| `select(fd + 1, ...)` | Wait for input from descriptor numbers up to and including the connected socket. |
| `nullptr` | A null pointer; unused select sets, timeout, and accept address outputs are omitted this way. |
| `break` / `continue` | Leave the current loop, or start its next iteration after rejecting a local server message. |
| `endl` / `flush` | Flush buffered terminal output so prompts and test evidence are visible immediately. |
| `close` | Release an open descriptor and end the TCP connection when the connected socket is closed. |

Be ready to trace `LOGIN -> Password: -> pass -> Correct Password -> Hello -> LOGOUT -> LOGIN` through the state machine, calculate the `Hello` XOR bytes, explain why hex is needed for a null-terminated protocol, and explain why authorization belongs on the server. The code comments describe each non-obvious operation and its purpose.
