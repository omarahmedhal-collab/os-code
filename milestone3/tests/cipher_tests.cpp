#include "../security.h"

int main()
{
    char encrypted[WIRE_SIZE];
    char plain[SIZE];
    if (!encrypt("Hello", encrypted) || strcmp(encrypted, "050C00091C") != 0) return 1;
    if (!decrypt("050C00091C", plain) || strcmp(plain, "Hello") != 0) return 2;
    if (!encrypt("LOGIN", encrypted) || strcmp(encrypted, "01262B2C3D") != 0) return 3;
    if (!encrypt("pass", encrypted) || strcmp(encrypted, "3D081F16") != 0) return 4;
    if (!encrypt("", encrypted) || !decrypt(encrypted, plain) || plain[0] != '\0') return 5;
    if (decrypt("0", plain) || decrypt("GG", plain) || decrypt("4D", plain)) return 6;

    char maximum[SIZE];
    for (int i = 0; i < SIZE - 1; ++i) maximum[i] = 'X';
    maximum[SIZE - 1] = '\0';
    if (!encrypt(maximum, encrypted) || strlen(encrypted) != WIRE_SIZE - 1 ||
        !decrypt(encrypted, plain) || strcmp(plain, maximum) != 0) return 7;

    char oversized[SIZE + 1];
    for (int i = 0; i < SIZE; ++i) oversized[i] = 'X';
    oversized[SIZE] = '\0';
    if (encrypt(oversized, encrypted)) return 8;

    // All non-null byte values, including bytes above 127, must round-trip.
    char bytes[256];
    for (int i = 1; i < 256; ++i) bytes[i - 1] = static_cast<char>(i);
    bytes[255] = '\0';
    if (!encrypt(bytes, encrypted) || !decrypt(encrypted, plain) ||
        memcmp(bytes, plain, sizeof(bytes)) != 0) return 9;

    cout << "Cipher tests passed: known vectors, boundaries, invalid hex, all byte values.\n";
    return 0;
}
