#include "message.h"
#include <string.h>
#include <ctype.h>
#include <arpa/inet.h>
#include <stdio.h>

// Validate that the message contents are printable and properly terminated.
// Returns true if valid, false otherwise.
bool message_is_valid(const message_t *m) {
    if (!m) return false;

    // Username must be NUL-terminated within the limit and contain printable chars.
    if (m->username[0] == '\0') return false;
    bool found_null = false;
    for (size_t i = 0; i < USERNAME_MAX; ++i) {
        char c = m->username[i];
        if (c == '\0') { found_null = true; break; }
        if (!isprint((unsigned char)c)) return false;
    }
    if (!found_null) return false; // not terminated

    // Message may be empty only if not a MSG_SEND
    if (m->message_type == MSG_SEND) {
        if (m->message[0] == '\0' || m->message[0] == '\n') return false;
    }

    // Ensure message is NUL-terminated and printable up to the terminator.
    found_null = false;
    for (size_t i = 0; i < MESSAGE_MAX; ++i) {
        char c = m->message[i];
        if (c == '\0') {
            found_null = true;
            break;
        }
        if (c == '\n') return false; // normalize: disallow newlines in payload
        if (!isprint((unsigned char)c)) return false;
    }
    if (!found_null) return false;

    return true;
}

// Convert numeric fields to network byte order before sending.
void message_to_network(message_t *m) {
    if (!m) return;
    m->message_type = htonl(m->message_type);
    m->timestamp = htonl(m->timestamp);
}

// Convert numeric fields to host byte order after receiving.
void message_to_host(message_t *m) {
    if (!m) return;
    m->message_type = ntohl(m->message_type);
    m->timestamp = ntohl(m->timestamp);
}
