#include "security.h"

const char STORED_PASSWORD[] = "pass";
enum Authentication { LOGGED_OUT, WAITING_FOR_PASSWORD, LOGGED_IN };

int main(int argc, char* argv[])
{
    int port;
    if (!parsePort(argc, argv, port)) return 1;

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

    cout << "Waiting for client on port " << port << endl;
    int client = accept(listener, nullptr, nullptr);
    close(listener);
    if (client == -1) {
        cerr << "Could not accept connection.\n";
        return 1;
    }

    Authentication authentication = LOGGED_OUT;
    NetworkInput network;
    ConsoleInput console;
    char message[SIZE];
    bool running = true;
    cout << "Client connected. Waiting for LOGIN.\n"
         << "You (bye/exit works at any time): " << flush;

    while (running) {
        bool networkReady, consoleReady;
        if (!waitForInput(client, networkReady, consoleReady)) break;

        if (networkReady) {
            ReadResult result = receiveMessage(client, network, message);
            if (result == READ_ERROR) break;
            if (result == READ_READY) {
                // Closing commands work before login, during login, and after logout.
                if (isExit(message)) break;

                if (authentication == WAITING_FOR_PASSWORD) {
                    if (strcmp(message, STORED_PASSWORD) != 0) {
                        sendMessage(client, "Wrong Password");
                        break; // A failed password closes this connection.
                    }
                    authentication = LOGGED_IN;
                    if (!sendMessage(client, "Correct Password")) break;
                } else if (strcmp(message, "LOGIN") == 0) {
                    if (authentication == LOGGED_IN) {
                        if (!sendMessage(client, "Already logged in")) break;
                    } else {
                        authentication = WAITING_FOR_PASSWORD;
                        if (!sendMessage(client, "Password:")) break;
                    }
                } else if (authentication != LOGGED_IN) {
                    if (!sendMessage(client, "You must LOGIN first")) break;
                } else if (strcmp(message, "LOGOUT") == 0) {
                    authentication = LOGGED_OUT;
                    if (!sendMessage(client, "Logged out")) break;
                } else {
                    cout << "Client: " << message << endl;
                }
                cout << "You: " << flush;
            }
        }

        if (consoleReady) {
            ReadResult result = readConsoleLine(console);
            if (result == READ_ERROR) break;
            if (result == READ_TOO_LONG) {
                cout << "Message too long. Maximum is 1023 bytes.\nYou: " << flush;
            } else if (result == READ_READY) {
                // Local server chat is also blocked until authentication succeeds.
                if (!isExit(console.text) && authentication != LOGGED_IN) {
                    cout << "Client must LOGIN first.\nYou: " << flush;
                    continue;
                }
                if (!sendMessage(client, console.text)) break;
                if (isExit(console.text)) running = false;
                else cout << "You: " << flush;
            }
        }
    }

    close(client);
    cout << "Chat closed.\n";
    return 0;
}
