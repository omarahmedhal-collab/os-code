#include "security.h"

int main(int argc, char* argv[])
{
    int port;
    if (!parsePort(argc, argv, port)) return 1;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        cerr << "Could not create socket.\n";
        return 1;
    }

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);
    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, reinterpret_cast<sockaddr*>(&server), sizeof(server)) == -1) {
        cerr << "Could not connect to the server.\n";
        close(fd);
        return 1;
    }

    cout << "Milestone 3: encrypted TCP chat.\n"
         << "Commands: LOGIN, LOGOUT, bye, exit. Type LOGIN to begin.\n"
         << "You: " << flush;

    NetworkInput network;
    ConsoleInput console;
    char message[SIZE];
    bool running = true;
    while (running) {
        bool networkReady, consoleReady;
        if (!waitForInput(fd, networkReady, consoleReady)) break;

        // Listen even while the client operator has not typed a message.
        if (networkReady) {
            ReadResult result = receiveMessage(fd, network, message);
            if (result == READ_ERROR) break;
            if (result == READ_READY) {
                cout << "Server: " << message << endl;
                if (isExit(message)) break;
                cout << (strcmp(message, "Password:") == 0 ? "Password: " : "You: ")
                     << flush;
            }
        }

        if (consoleReady) {
            ReadResult result = readConsoleLine(console);
            if (result == READ_ERROR) break;
            if (result == READ_TOO_LONG) {
                cout << "Message too long. Maximum is 1023 bytes.\nYou: " << flush;
            } else if (result == READ_READY) {
                // The server, rather than a client-side flag, enforces login.
                if (!sendMessage(fd, console.text)) break;
                if (isExit(console.text)) running = false;
                else cout << "You: " << flush;
            }
        }
    }

    close(fd);
    cout << "Chat closed.\n";
    return 0;
}
