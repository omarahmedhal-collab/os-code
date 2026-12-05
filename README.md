# Linux TCP Chat

## Milestones

- **Milestone 2:** the original [client.cpp](client.cpp) and [server.cpp](server.cpp) at the repository root. The instructions below describe this version.
- **Milestone 3:** the separate [milestone3/](milestone3/README.md) implementation adds symmetric encryption, `LOGIN`, `LOGOUT`, and immediate `bye`/`exit` from either side. Its README contains compilation instructions, the design explanation, and a test table.

A C++ socket programming exercise for a password-protected, two-way terminal chat on Linux. The client connects to `127.0.0.1` on a port supplied at startup.

## Linux demo

![Linux terminals showing password checks and a conversation between the server and client](docs/linux-demo.png)

The supplied screenshot shows an incorrect password being rejected, a successful login, a message exchange, and the chat closing.

## Client and server

The files [client.cpp](client.cpp) and [server.cpp](server.cpp) implement the two sides of the chat. The server listens on `127.0.0.1`, accepts one client, and checks the password `pass`. After login, the client sends the first message and the two programs take turns sending and receiving.

## Requirements

- Linux with POSIX sockets.
- A C++ compiler with C++11 support, such as `g++`.

## Compilation

These code files are meant to run on a Linux-based OS. Run the following commands from the project directory.

Compile the server:

```bash
g++ server.cpp -o server.out
```

Compile the client:

```bash
g++ client.cpp -o client.out
```

## Run

Run `server.out` first in a separate terminal:

```bash
./server.out 8080
```

Run `client.out` second in another separate terminal:

```bash
./client.out 8080
```

1. Enter `pass` at the client's `Password:` prompt. Any other password is rejected.
2. After `Correct Password` appears, type a message at the `You:` prompt.
3. Wait for the server's reply before sending the next message.
4. Send `bye` or `exit` to close the chat. The same messages from the server also close the connection.

Both programs must use the same port, from `1` to `65535`. The client currently connects only to the local computer.

## Server protocol

The server accepts a TCP connection and both programs exchange messages terminated by a null byte (`\0`). It receives the password first and replies with `Correct Password` to allow the chat to continue, or `Incorrect Password` before closing the connection. After login, the client sends first and then waits for a reply. Each program's message buffer is 1024 bytes, including the final null byte.
