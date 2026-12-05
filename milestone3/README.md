# Milestone 3: encrypted TCP chat

This builds on Milestone 2. The original [client.cpp](../client.cpp) and [server.cpp](../server.cpp) remain at the repository root. This milestone contains just [client.cpp](client.cpp), [server.cpp](server.cpp), and this README.

## Requirements

- Linux with POSIX sockets and `g++`.
- Both terminals on the same computer, using the same port.

Each source file includes its own encryption and socket functions, so it compiles independently. Only the coursework's accepted headers are used: `<iostream>`, `<cstring>`, `<stdlib.h>`, `<unistd.h>`, `<arpa/inet.h>`, and `<sys/socket.h>`.

## Compilation

Open a Linux terminal inside this milestone's directory:

```bash
cd milestone3
```

Compile the server:

```bash
g++ server.cpp -o server
```

Compile the client:

```bash
g++ client.cpp -o client
```

## Run

Start the server in one terminal:

```bash
./server 8080
```

Start the client in a second terminal:

```bash
./client 8080
```

1. At the client, type `LOGIN` and press Enter.
2. When prompted for a password, enter `pass`. The server replies `Correct Password`. Any wrong password produces `Wrong Password` and closes the connection.
3. Type `Hello` at the client. The server displays encrypted `050C00091C` and decrypted `Hello`.
4. Type a reply at the server. The client also displays the encrypted and decrypted text. Either side can type without waiting for the other side's turn.
5. Type `LOGOUT` at the client. The connection stays open, but messages are rejected until another `LOGIN` and the correct password.
6. Type `bye` or `exit` at either terminal to close immediately, including before login or while entering a password.

Commands are case sensitive. Messages can contain spaces and up to 1023 bytes. Both programs connect through `127.0.0.1`. The server handles one client per run; restart it after a disconnect. Closing a terminal or ending its input also closes that endpoint.

## Design and authentication

The socket setup follows Milestone 2: `socket`, `bind`, `listen`, and `accept` on the server; `socket` and `connect` on the client. `htons` and `htonl` put port/address values into network byte order. The supplied port must be between 1 and 65535.

The server stores the password `pass` and enforces three states:

| State | Client input | Server action |
| --- | --- | --- |
| Logged out | `LOGIN` | Reply `Password:` and wait for the password. |
| Logged out | Other input, including `LOGOUT` | Reply `You must LOGIN first`; keep the connection open. |
| Waiting for password | `pass` | Reply `Correct Password` and allow chat. |
| Waiting for password | Wrong password | Reply `Wrong Password` and close. |
| Logged in | Normal message | Display the encrypted and decrypted message. |
| Logged in | `LOGIN` | Reply `Already logged in`. |
| Logged in | `LOGOUT` | Reply `Logged out`; block chat without disconnecting. |
| Any state | `bye` or `exit` | Close immediately. |

The next non-closing line at the password prompt is treated as a password. Only the server decides whether the client is authenticated. Server console messages are also blocked until the client logs in.

`select` watches the connected socket and keyboard together, so receiving does not depend on whose turn it is. On Linux/glibc its declarations are available through the permitted socket headers. Input is read incrementally to keep both sources responsive. `READ_PENDING` means that a complete line/frame has not arrived yet; `READ_READY` means it can be processed. Oversized console lines are discarded, and malformed network frames close the connection.

## Encryption method

The chosen algorithm is **repeating-key XOR**, implemented manually in both source files. The shared hardcoded key is `Milestone3Key`.

```text
encrypted[i] = plaintext[i] XOR key[i % keyLength]
plaintext[i] = encrypted[i] XOR key[i % keyLength]
```

XOR reverses itself because `(a XOR b) XOR b = a`. The `%` operator repeats the key when a message is longer than the key. For `Hello`, the calculation is:

| Plaintext | Plain byte (hex) | Key character | Key byte (hex) | XOR byte (hex) |
| --- | --- | --- | --- | --- |
| H | 48 | M | 4D | 05 |
| e | 65 | i | 69 | 0C |
| l | 6C | l | 6C | 00 |
| l | 6C | e | 65 | 09 |
| o | 6F | s | 73 | 1C |

The cipher bytes are encoded as hexadecimal, giving `050C00091C`. Hexadecimal is an encoding, not the encryption algorithm. It makes encrypted zero bytes safe to transmit in the existing null-terminated message format. A frame contains hexadecimal ciphertext followed by a null byte used only to mark its end.

Every application message is encrypted, including `LOGIN`, the password prompt, the supplied password, authentication responses, `LOGOUT`, chat, and closing commands. `sendMessage` prints the encrypted and decrypted forms, then loops until all bytes are sent. `receiveMessage` assembles the frame, validates the hex, decrypts it, and prints both forms. A 1023-byte message requires 2046 hex characters plus the final terminator. Invalid hex, odd lengths, embedded plaintext nulls, and oversized frames are rejected.

The same helpers are present in each C++ file so each program compiles on its own. Comments explain the buffer checks, XOR operation, partial sends, and input handling.

This is a classical cipher permitted by the coursework. Repeating-key XOR does not provide modern protection against a capable active man-in-the-middle: it has no authentication tag, replay protection, or secure key exchange. Decrypted data, including the demonstration password, is printed locally as required by the task.

## Test table

Both standalone files compiled on Linux using exactly `g++ server.cpp -o server` and `g++ client.cpp -o client`. All eight checks below passed using the actual compiled client and server. The [Linux check output](https://github.com/omarahmedhal-collab/os-code/actions/runs/47459336597) records their terminal output.

| Test ID | Test description | Expected output | Actual output | Pass? |
| --- | --- | --- | --- | --- |
| T1 | Incorrect password | `Wrong Password`; connection closes. | Client printed `Wrong Password`; both programs printed `Chat closed.` | PASS |
| T2 | `LOGOUT` before login | `You must LOGIN first`; connection stays open. | Client printed `You must LOGIN first`; the subsequent login succeeded without reconnecting. | PASS |
| T3 | `Hello` after login | Server prints encrypted `050C00091C` and decrypted `Hello`. | Server printed `[RX encrypted] 050C00091C`, `[RX decrypted] Hello`, and `Client: Hello`. | PASS |
| T4 | Server replies `Welcome` | Client prints encrypted `1A0C00061C190A` and decrypted `Welcome`. | Client printed `[RX encrypted] 1A0C00061C190A`, `[RX decrypted] Welcome`, and `Server: Welcome`. | PASS |
| T5 | `LOGOUT`, then a normal message | `Logged out`, then `You must LOGIN first`. | Client received `Logged out`; its next message received `You must LOGIN first`. | PASS |
| T6 | `LOGIN` again after logout | `Correct Password`; chat works on the same connection. | Client received a second `Correct Password`; server displayed `Client: Restored` on the same connection. | PASS |
| T7 | Server sends `exit` while client waits | Both programs close without another client message. | Server sent `exit`; the idle client and server both printed `Chat closed.` | PASS |
| T8 | Client sends `bye` before login | Both programs close without requesting a password. | Client sent `bye`; both programs printed `Chat closed.` | PASS |

An excerpt of the successful message exchange, with prompt prefixes omitted:

```text
Server:
[RX encrypted] 050C00091C
[RX decrypted] Hello
Client: Hello
[TX encrypted] 1A0C00061C190A
[TX decrypted] Welcome

Client:
[RX encrypted] 1A0C00061C190A
[RX decrypted] Welcome
Server: Welcome
```
