# Linux TCP Chat

A C++ socket programming exercise for a password-protected, two-way terminal chat on Linux. The client connects to `127.0.0.1` on a port supplied at startup.

## Linux demo

![Linux terminals showing password checks and a conversation between the server and client](docs/linux-demo.png)

The supplied screenshot shows an incorrect password being rejected, a successful login, a message exchange, and the chat closing.

## Current source status

The files [client.cpp](client.cpp) and [server.cpp](server.cpp) currently contain the same client implementation. A listening server implementation is needed to reproduce the complete session shown above. The source files have been renamed with `.cpp` extensions; their code is unchanged.

## Requirements

- Linux with POSIX sockets.
- A C++ compiler with C++11 support, such as `g++`.
- A compatible server listening on the same computer.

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

1. Enter the password expected by the server.
2. After `Correct Password` appears, type a message at the `You:` prompt.
3. Wait for the server's reply before sending the next message.
4. Send `bye` or `exit` to close the chat. The same messages from the server also close the connection.

Both programs must use the same port, from `1` to `65535`. The client currently connects only to the local computer.

## Server protocol

A compatible server must accept a TCP connection and exchange messages terminated by a null byte (`\0`). It receives the password first and replies with `Correct Password` to allow the chat to continue. After login, the client sends first and then waits for a reply. The client's message buffer is 1024 bytes, including the final null byte.
