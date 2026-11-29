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

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == -1) {
        cerr << "Could not create socket.\n";
        return 1;
    }

    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(listener, (sockaddr*)&address, sizeof(address)) == -1 ||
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

    char message[SIZE];
    if (!receiveMessage(client, message)) {
        close(client);
        return 1;
    }

    if (strcmp(message, "pass") != 0) {
        sendMessage(client, "Incorrect Password");
        close(client);
        return 0;
    }
    if (!sendMessage(client, "Correct Password")) {
        close(client);
        return 1;
    }

    // Server receives first, then replies.
    while (receiveMessage(client, message)) {
        cout << "Client: " << message << endl;
        if (strcmp(message, "bye") == 0) break;
        if (strcmp(message, "exit") ==0) break;

        cout << "You: ";
        if (!cin.getline(message, SIZE)) break;
        if (!sendMessage(client, message)) break;
        if (strcmp(message, "bye") == 0) break;
        if (strcmp(message, "exit") == 0) break;
    }

    close(client);
    cout << "Chat closed.\n";
    return 0;
}
