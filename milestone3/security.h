#ifndef MILESTONE3_SECURITY_H
#define MILESTONE3_SECURITY_H

// Only the coursework's permitted system/standard headers are used.
#include <iostream>
#include <cstring>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

using namespace std;

const int SIZE = 1024;                       // At most 1023 plaintext bytes.
const int WIRE_SIZE = 2 * (SIZE - 1) + 1;    // Hexadecimal text plus '\0'.
const char SHARED_KEY[] = "Milestone3Key";
const char HEX_DIGITS[] = "0123456789ABCDEF";

enum ReadResult { READ_ERROR = -1, READ_PENDING, READ_READY, READ_TOO_LONG };

struct NetworkInput {
    char encrypted[WIRE_SIZE];
    int used = 0;
};

struct ConsoleInput {
    char text[SIZE];
    int used = 0;
    bool tooLong = false;
};

// XOR is its own inverse: (plain ^ key) ^ key == plain.
// Hex is an encoding of the XOR result, NOT the encryption algorithm.
inline bool encrypt(const char* plain, char encrypted[])
{
    int length = static_cast<int>(strlen(plain));
    int keyLength = static_cast<int>(strlen(SHARED_KEY));
    if (length >= SIZE) return false;

    for (int i = 0; i < length; ++i) {
        unsigned char cipher = static_cast<unsigned char>(plain[i]) ^
                               static_cast<unsigned char>(SHARED_KEY[i % keyLength]);
        encrypted[2 * i] = HEX_DIGITS[cipher >> 4];
        encrypted[2 * i + 1] = HEX_DIGITS[cipher & 15];
    }
    encrypted[2 * length] = '\0';
    return true;
}

inline int hexValue(char digit)
{
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return -1;
}

inline bool decrypt(const char* encrypted, char plain[])
{
    int length = static_cast<int>(strlen(encrypted));
    int keyLength = static_cast<int>(strlen(SHARED_KEY));
    if (length >= WIRE_SIZE || length % 2 != 0) return false;

    for (int i = 0; i < length / 2; ++i) {
        int high = hexValue(encrypted[2 * i]);
        int low = hexValue(encrypted[2 * i + 1]);
        if (high < 0 || low < 0) return false;
        unsigned char cipher = static_cast<unsigned char>((high << 4) | low);
        plain[i] = static_cast<char>(cipher ^ SHARED_KEY[i % keyLength]);
        // Embedded nulls are not valid in this text protocol.
        if (plain[i] == '\0') return false;
    }
    plain[length / 2] = '\0';
    return true;
}

inline bool sendMessage(int fd, const char* plain)
{
    char encrypted[WIRE_SIZE];
    if (!encrypt(plain, encrypted)) return false;
    cout << "[TX encrypted] " << encrypted << '\n'
         << "[TX decrypted] " << plain << endl;

    // TCP may send fewer bytes than requested, so send the remainder too.
    int left = static_cast<int>(strlen(encrypted)) + 1;
    const char* next = encrypted;
    while (left > 0) {
        int sent = static_cast<int>(send(fd, next, left, MSG_NOSIGNAL));
        if (sent <= 0) return false;
        next += sent;
        left -= sent;
    }
    return true;
}

// Consume one ready byte, retaining partial frames between select() calls.
// This keeps the keyboard responsive even if a peer sends an incomplete frame.
inline ReadResult receiveMessage(int fd, NetworkInput& input, char plain[])
{
    char byte;
    int received = static_cast<int>(recv(fd, &byte, 1, 0));
    if (received <= 0) return READ_ERROR;
    if (byte != '\0') {
        if (input.used >= WIRE_SIZE - 1) {
            cerr << "Encrypted frame is too long.\n";
            return READ_ERROR;
        }
        input.encrypted[input.used++] = byte;
        return READ_PENDING;
    }

    input.encrypted[input.used] = '\0';
    input.used = 0;
    cout << "[RX encrypted] " << input.encrypted << endl;
    if (!decrypt(input.encrypted, plain)) {
        cerr << "Invalid encrypted frame.\n";
        return READ_ERROR;
    }
    cout << "[RX decrypted] " << plain << endl;
    return READ_READY;
}

// read(), instead of buffered cin, lets select() also work with piped input.
inline ReadResult readConsoleLine(ConsoleInput& input)
{
    char byte;
    if (read(STDIN_FILENO, &byte, 1) != 1) return READ_ERROR;
    if (byte == '\r') return READ_PENDING;
    if (byte == '\n') {
        input.text[input.used] = '\0';
        input.used = 0;
        if (input.tooLong) {
            input.tooLong = false;
            return READ_TOO_LONG;
        }
        return READ_READY;
    }
    if (input.used < SIZE - 1) input.text[input.used++] = byte;
    else input.tooLong = true; // Discard the rest of an oversized line.
    return READ_PENDING;
}

inline bool waitForInput(int fd, bool& networkReady, bool& consoleReady)
{
    // Linux's permitted socket headers supply the POSIX select declarations.
    if (fd < 0 || fd >= FD_SETSIZE) return false;
    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(fd, &readable);
    FD_SET(STDIN_FILENO, &readable);
    if (select(fd + 1, &readable, nullptr, nullptr, nullptr) <= 0) return false;
    networkReady = FD_ISSET(fd, &readable);
    consoleReady = FD_ISSET(STDIN_FILENO, &readable);
    return true;
}

inline bool isExit(const char* text)
{
    return strcmp(text, "bye") == 0 || strcmp(text, "exit") == 0;
}

inline bool parsePort(int argc, char* argv[], int& port)
{
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <port>\n";
        return false;
    }
    char* end;
    long number = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || number < 1 || number > 65535) {
        cerr << "Enter a port from 1 to 65535.\n";
        return false;
    }
    port = static_cast<int>(number);
    return true;
}

#endif
