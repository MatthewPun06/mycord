#ifndef MESSAGE_H
#define MESSAGE_H

#include <stdint.h>

#define USERNAME_LEN 32
#define MESSAGE_LEN 1024

// Message types
#define MSG_LOGIN        0
#define MSG_LOGOUT       1
#define MSG_MESSAGE_SEND 2
#define MSG_MESSAGE_RECV 10
#define MSG_DISCONNECT   12
#define MSG_SYSTEM       13

// Packed structure: exactly 1064 bytes
typedef struct __attribute__((packed)) {
    uint32_t type;
    uint32_t timestamp;                // UNIX timestamp
    char username[USERNAME_LEN];       // null-terminated
    char message[MESSAGE_LEN];         // null-terminated
} mc_message_t;

#endif
