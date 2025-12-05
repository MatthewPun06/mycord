#ifndef NET_H
#define NET_H

#include <netinet/in.h>
#include "message.h"

// Context used by network code. Kept small so it can be embedded in client state.
typedef struct NetCtx {
    int sockfd; // -1 if not connected
    struct sockaddr_in server_addr;
} netctx_t;

// Initialize server_addr with ip (string) and port. Returns 0 on success.
int net_init_addr(netctx_t *ctx, const char *ip, int port);

// Open socket and connect. Returns 0 on success.
int net_connect(netctx_t *ctx);

// Graceful disconnect: shutdown and close the socket.
void net_disconnect(netctx_t *ctx);

// Send a message_t to the server. Returns 0 on success.
int net_send_message(netctx_t *ctx, message_t *m);

// Receive a message_t from the server. Returns 0 on success.
int net_recv_message(netctx_t *ctx, message_t *m);

#endif // NET_H
