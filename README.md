# Operating Systems - Milestone 3

This branch contains the Milestone 3 client and server at the repository root. Milestone 2 is kept separately on [milestone-2](https://github.com/omarahmedhal-collab/os-code/tree/milestone-2).

The terminal prompts and authentication flow follow the supplied OS_CW_expected_output.mp4: interactive port entry, `> LOGIN`, a password prompt, `You (Client)` / `You (Server)`, and logout followed by another login without reconnecting.

## Compile on Linux

Both [server.cpp](server.cpp) and [client.cpp](client.cpp) are standalone. Only the accepted six headers are used: `<iostream>`, `<cstring>`, `<stdlib.h>`, `<unistd.h>`, `<arpa/inet.h>`, and `<sys/socket.h>`.

```bash
g++ -std=c++11 -Wall -Wextra -Wpedantic server.cpp -o server.out
g++ -std=c++11 -Wall -Wextra -Wpedantic client.cpp -o client.out
```

## Run like the video

Start the server in one terminal:

```text
./server.out
Enter a port to listen to: 8081
listening on port: 8081
```

Start the client in another terminal:

```text
./client.out
Enter a port to connect to: 8081
> LOGIN
Login OK, Write your password: password
Correct Password
You (Client): hello_frm_client
```

The demonstration password is **password**, matching the video.

The server displays each received chat message as:

```text
Client: <hexadecimal ciphertext> [encrypted]
        hello_frm_client [decrypted]
You (Server):
```

Enter `hello_from_server` at that server prompt. The client displays:

```text
Server: <hexadecimal ciphertext> [encrypted]
        hello_from_server [decrypted]
You (Client):
```

Sending is silent: the old `[TX encrypted]` / `[TX decrypted]` debug lines are removed. Login/password exchanges are not printed as chat traces.

After `LOGOUT`, the server shows the received encrypted/decrypted command followed by `Client Logged Out`. The client returns to `> `. A normal line at that prompt produces `Please send a LOGIN command first`. Enter `LOGIN` and the correct password to resume on the same TCP connection.

The programs also accept the previous command-line port form, for example `./server.out 8081` and `./client.out 8081`.

## Authentication and closing

| Current state | Client input | Result |
| --- | --- | --- |
| Logged out | LOGIN | Password prompt |
| Logged out | Other input, including LOGOUT | Please send a LOGIN command first; remain connected |
| Password prompt | password | Correct Password; client sends first |
| Password prompt | Wrong password | Client prints Wrong Password; server prints Wrong password from the Client, closing; both exit |
| Logged in | Message | Server displays ciphertext and plaintext and prompts for its reply |
| Logged in | LOGOUT | Server prints Client Logged Out; client returns to the LOGIN prompt |
| Logged in | LOGIN | Already logged in |
| Any state | bye or exit at either terminal | Both endpoints close without waiting for another message |

After a normal client message, the server replies, then the client receives its next message prompt. Both programs still monitor the keyboard and socket with `select`, so `bye` and `exit` remain immediate even while one side is waiting.

The server independently enforces authentication. Client-side prompt handling is only for the interface; it is not the access-control boundary.

Ports must be from 1 to 65535. Invalid interactive ports are rejected and requested again. A message can contain spaces and up to 1023 plaintext bytes. Oversized console lines are discarded without corrupting the next line.

Both programs use 127.0.0.1. The server handles one client per run; restart it after a disconnection. End-of-input closes the corresponding endpoint.

## Encryption

Both files manually implement repeating-key XOR with the shared demonstration key `Milestone3Key`:

```text
cipher[i] = plain[i] XOR key[i % keyLength]
plain[i]  = cipher[i] XOR key[i % keyLength]
```

The cipher bytes are encoded as uppercase hex before transmission. For example, `Hello` encrypts to `050C00091C` and `Welcome` encrypts to `1A0C00061C190A`.

The reference video prints raw encrypted bytes, which appear as unreadable replacement characters. This version preserves its received-message layout but displays actual ciphertext as printable hex. Hex is an encoding, not the encryption algorithm.

All application frames are encrypted, including login, password, logout and closing commands. A null byte terminates each hex frame. Partial sends and receives are handled; odd-length hex, invalid hex, embedded plaintext nulls and oversized frames are rejected.

This is a coursework demonstration, not modern authenticated encryption: repeating-key XOR has no authentication tag, secure key exchange or replay protection.

## Executed checks

Both source files passed independent Linux GCC 15.3 C++11 syntax checks with `-Wall -Wextra -Wpedantic` and no diagnostics. The following 10 checks also passed using the actual client/server functions in separate Linux processes with real loopback TCP connections and controlled terminal input. They ran through Compiler Explorer's isolated Linux execution service because a local compiler installer was blocked by the host policy.

| Check | Actual result |
| --- | --- |
| Interactive ports, rejected pre-login chat and wrong password | Matching prompts; unauthenticated message not forwarded; wrong password closes both endpoints |
| Video conversation, two logouts and three logins | Messages and labels matched; rejected logged-out chat was not forwarded; same connection resumed |
| LOGOUT before login | Warning shown; subsequent login succeeds on the same connection |
| Client bye before login | Both endpoints close |
| Client exit at the password prompt | Both endpoints close |
| Server exit before login | Client receives the closing command and both endpoints close |
| Server exit while client waits for a reply | Client closes without another keyboard line |
| 1023-byte message and oversized-line recovery | Maximum message arrives intact; 1024-byte line rejected; next valid message succeeds |
| Cipher and malformed-value checks | Hello round trip succeeds, including its encrypted zero byte; invalid values and oversized plaintext rejected |
| Port boundaries | 1 and 65535 accepted; empty, 0, negative, too-large and nonnumeric ports rejected |

There are no Python runtime dependencies or nested milestone folders in this branch.
