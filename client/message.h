#ifndef MESSAGE_H
#define MESSAGE_H

#include <stdint.h>
#include <stdbool.h>

// Message size limits. Keep these stable and mirrored on the server.
#define USERNAME_MAX 32
#define MESSAGE_MAX 1024

// Enumerated message types that must match the server's protocol.
typedef enum MessageType {
    MSG_LOGIN = 0,
    MSG_LOGOUT = 1,
    MSG_SEND = 2,
    MSG_RECV = 10,
    MSG_DISCONNECT = 12,
    MSG_SYSTEM = 13
} message_type_t;

// Packed message structure to match server-side layout.
// Use fixed-width types to avoid ABI differences.
#pragma pack(push, 1)
typedef struct Message {
    uint32_t message_type; // network byte order when sent
    uint32_t timestamp;    // seconds since epoch (network byte order)
    char username[USERNAME_MAX];
    char message[MESSAGE_MAX];
} message_t;
#pragma pack(pop)

// Helpers
bool message_is_valid(const message_t *m);
void message_to_network(message_t *m);
void message_to_host(message_t *m);

#endif // MESSAGE_H
