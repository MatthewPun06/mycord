#ifndef MESSAGE_IO_H
#define MESSAGE_IO_H

#include "message.h"
#include "net_utils.h"

static inline int send_message(int sockfd, const mc_message_t *msg) {
    return write_full(sockfd, msg, sizeof(mc_message_t));
}

static inline int recv_message(int sockfd, mc_message_t *msg) {
    return read_full(sockfd, msg, sizeof(mc_message_t));
}

static inline mc_message_t make_login_message(const char *username) {
    mc_message_t msg = {0};
    msg.type = MSG_LOGIN;
    // timestamp = 0
    // message = empty
    strncpy(msg.username, username, USERNAME_LEN - 1);
    return msg;
}

static inline mc_message_t make_logout_message(void) {
    mc_message_t msg = {0};
    msg.type = MSG_LOGOUT;
    return msg;
}

static inline mc_message_t make_send_message(const char *text) {
    mc_message_t msg = {0};
    msg.type = MSG_MESSAGE_SEND;
    // no username
    // no timestamp
    strncpy(msg.message, text, MESSAGE_LEN - 1);
    return msg;
}


#endif
