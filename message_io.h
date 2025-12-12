#ifndef MESSAGE_IO_H
#define MESSAGE_IO_H

#include <string.h>
#include <time.h>
#include "message.h"
#include "net_util.h"
#include <arpa/inet.h>
#include <stdio.h>

static inline int sanitize_ascii(char *str, size_t max_len) {
    size_t i, j = 0;

    for (i = 0; i < max_len && str[i] != '\0'; i++) {
        if (str[i] >= 32 && str[i] <= 126) {
            str[j++] = str[i]; // keep printable ASCII
        }
        else {
            fprintf(stderr, "Error: non-printable characters found\n");
            return -1; // non printable characters are not allowed
        }
    }
    str[j] = '\0'; // ensure null-terminated
    return 0;
}

static inline int send_message(int sockfd, message_t *msg) {
    if (sanitize_ascii(msg->message, sizeof(msg->message) - 1) == 0)
    	return write_full(sockfd, msg, sizeof(message_t));
    return 0;
}

static inline int recv_message(int sockfd, message_t *msg) {
    int status = read_full(sockfd, msg, sizeof(message_t));
    msg -> timestamp = ntohl(msg -> timestamp);
    msg -> type = ntohl(msg -> type);
    return status;
}

static inline message_t make_login_message(const char *username) {
    message_t msg = {0};
    msg.type = htonl(MSG_LOGIN);
    // timestamp = 0
    // message = empty
    strncpy(msg.username, username, USERNAME_LEN - 1);
    return msg;
}

static inline message_t make_logout_message(void) {
    message_t msg = {0};
    msg.type = htonl(MSG_LOGOUT);
    return msg;
}

static inline message_t make_send_message(const char *username, const char *text) {
    message_t msg = {0};
    msg.type = htonl(MSG_MESSAGE_SEND);
    strncpy(msg.username, username, sizeof(msg.username) - 1);
    msg.timestamp = htonl((uint32_t) time(NULL));
    strncpy(msg.message, text, MESSAGE_LEN - 1);
    return msg;
}


#endif
