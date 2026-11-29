#include <iostream>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

using namespace std;

const int SIZE = 1024;

bool sendMessage(int fd, const char* text)
{
    int left = strlen(text) + 1;  // Include the final '\0'.
    while (left > 0) {
        int n = send(fd, text, left, MSG_NOSIGNAL);
        if (n <= 0) return false;
        text += n;
        left -= n;
    }
    return true;
}

bool receiveMessage(int fd, char buffer[])
{
    for (int i = 0; i < SIZE; i++) {
        if (recv(fd, &buffer[i], 1, 0) != 1) return false;
        if (buffer[i] == '\0') return true;
    }
    return false;
}

int main(int argc, char* argv[])
{
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <port>\n";
        return 1;
    }
    char* end;
    long port = strtol(argv[1], &end, 10);
    if (*end != '\0' || port < 1 || port > 65535) {
        cerr << "Enter a port from 1 to 65535.\n";
        return 1;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        cerr << "Could not create socket.\n";
        return 1;
    }

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);
    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(fd, (sockaddr*)&server, sizeof(server)) == -1) {
        cerr << "Could not connect to the server.\n";
        close(fd);
        return 1;
    }

    char message[SIZE];
    cout << "Password: ";
    if (!cin.getline(message, SIZE) || !sendMessage(fd, message) ||
        !receiveMessage(fd, message)) {
        close(fd);
        return 1;
    }

    cout << message << endl;
    if (strcmp(message, "Correct Password") != 0) {
        close(fd);
        return 0;
    }

    // Client sends first, then waits for the reply.
    while (true) {
        cout << "You: ";
        if (!cin.getline(message, SIZE)) break;
        if (!sendMessage(fd, message)) break;
        if (strcmp(message, "bye") == 0) break;
        if (strcmp(message, "exit") == 0) break;

        if (!receiveMessage(fd, message)) break;
        cout << "Server: " << message << endl;
        if (strcmp(message, "bye") == 0) break;
        if (strcmp(message, "exit") == 0) break;
    }

    close(fd);
    cout << "Chat closed.\n";
    return 0;
}
