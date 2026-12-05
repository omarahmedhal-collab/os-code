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

// XOR is its own inverse. Hex keeps zero/control bytes safe to send and display.
bool encrypt(const char* plain, char encrypted[])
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

int hexValue(char digit)
{
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return -1;
}

bool decrypt(const char* encrypted, char plain[])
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
        if (plain[i] == '\0') return false; // Text frames cannot contain nulls.
    }
    plain[length / 2] = '\0';
    return true;
}

bool sendMessage(int fd, const char* plain)
{
    char encrypted[WIRE_SIZE];
    if (!encrypt(plain, encrypted)) return false;

    // Sending is silent: the video displays ciphertext/plaintext at the receiver.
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

// Keep partial frames between select() calls so the keyboard stays responsive.
ReadResult receiveMessage(int fd, NetworkInput& input, char plain[])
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
    if (!decrypt(input.encrypted, plain)) {
        cerr << "Invalid encrypted frame.\n";
        return READ_ERROR;
    }
    return READ_READY;
}

void displayMessage(const char* peer, const char* encrypted, const char* plain)
{
    cout << peer << ": " << encrypted << " [encrypted]\n"
         << "        " << plain << " [decrypted]" << endl;
}

// Use unbuffered read() throughout, including port input. Mixing cin and read()
// could leave piped LOGIN/password lines stranded in cin's internal buffer.
ReadResult readConsoleLine(ConsoleInput& input)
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
    else input.tooLong = true;
    return READ_PENDING;
}

bool waitForInput(int fd, bool& networkReady, bool& consoleReady)
{
    // The permitted POSIX socket headers also provide select() on Linux/glibc.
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

bool isExit(const char* text)
{
    return strcmp(text, "bye") == 0 || strcmp(text, "exit") == 0;
}

bool portNumber(const char* text, int& port)
{
    char* end;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || number < 1 || number > 65535) return false;
    port = static_cast<int>(number);
    return true;
}

bool parsePort(int argc, char* argv[], int& port, const char* prompt)
{
    // Optional argv port keeps the earlier launch form working too.
    if (argc == 2) {
        if (portNumber(argv[1], port)) return true;
        cerr << "Enter a port from 1 to 65535.\n";
        return false;
    }
    if (argc != 1) {
        cerr << "Usage: " << argv[0] << " [port]\n";
        return false;
    }

    ConsoleInput input;
    cout << prompt << flush;
    while (true) {
        ReadResult result = readConsoleLine(input);
        if (result == READ_ERROR) return false;
        if (result == READ_PENDING) continue;
        if (result == READ_READY && portNumber(input.text, port)) return true;
        cout << "Enter a port from 1 to 65535.\n" << prompt << flush;
    }
}

// Demonstration password from OS_CW_expected_output.mp4.
const char STORED_PASSWORD[] = "password";
enum Authentication { LOGGED_OUT, WAITING_FOR_PASSWORD, LOGGED_IN };

int main(int argc, char* argv[])
{
    int port;
    if (!parsePort(argc, argv, port, "Enter a port to listen to: ")) return 1;

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == -1) {
        cerr << "Could not create socket.\n";
        return 1;
    }

    int reuse = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        cerr << "Could not set socket options.\n";
        close(listener);
        return 1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == -1 ||
        listen(listener, 1) == -1) {
        cerr << "Could not listen on port " << port << endl;
        close(listener);
        return 1;
    }

    cout << "listening on port: " << port << endl;
    int client = accept(listener, nullptr, nullptr);
    close(listener);
    if (client == -1) {
        cerr << "Could not accept connection.\n";
        return 1;
    }

    Authentication authentication = LOGGED_OUT;
    bool canReply = false;
    NetworkInput network;
    ConsoleInput console;
    char message[SIZE];
    bool running = true;

    while (running) {
        bool networkReady, consoleReady;
        if (!waitForInput(client, networkReady, consoleReady)) break;

        if (networkReady) {
            ReadResult result = receiveMessage(client, network, message);
            if (result == READ_ERROR) break;
            if (result == READ_READY) {
                // Closing is allowed before login, at the password prompt and in chat.
                if (isExit(message)) {
                    displayMessage("Client", network.encrypted, message);
                    break;
                }

                if (authentication == WAITING_FOR_PASSWORD) {
                    if (strcmp(message, STORED_PASSWORD) != 0) {
                        cout << "Wrong password from the Client, closing" << endl;
                        sendMessage(client, "Wrong Password");
                        break;
                    }
                    authentication = LOGGED_IN;
                    canReply = false;
                    if (!sendMessage(client, "Correct Password")) break;
                } else if (strcmp(message, "LOGIN") == 0) {
                    if (authentication == LOGGED_IN) {
                        if (!sendMessage(client, "Already logged in")) break;
                    } else {
                        authentication = WAITING_FOR_PASSWORD;
                        if (!sendMessage(client, "Login OK, Write your password:")) break;
                    }
                } else if (authentication != LOGGED_IN) {
                    // The server checks authentication even if a modified client skips it.
                    if (!sendMessage(client, "Please send a LOGIN command first")) break;
                } else if (strcmp(message, "LOGOUT") == 0) {
                    displayMessage("Client", network.encrypted, message);
                    cout << "Client Logged Out" << endl;
                    authentication = LOGGED_OUT;
                    canReply = false;
                    if (!sendMessage(client, "Logged out")) break;
                } else {
                    displayMessage("Client", network.encrypted, message);
                    canReply = true;
                    cout << "You (Server): " << flush;
                }
            }
        }

        if (consoleReady) {
            ReadResult result = readConsoleLine(console);
            if (result == READ_ERROR) break;
            if (result == READ_TOO_LONG) {
                cout << "Message too long. Maximum is 1023 bytes.\n";
                if (canReply) cout << "You (Server): " << flush;
            } else if (result == READ_READY) {
                if (isExit(console.text)) {
                    sendMessage(client, console.text);
                    running = false;
                } else if (authentication != LOGGED_IN) {
                    cout << "Client must LOGIN first." << endl;
                } else if (!canReply) {
                    cout << "Wait for a client message." << endl;
                } else {
                    if (!sendMessage(client, console.text)) break;
                    canReply = false;
                }
            }
        }
    }

    close(client);
    return 0;
}
