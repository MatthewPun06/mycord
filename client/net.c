#define _GNU_SOURCE
#include "net.h"
#include "util.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <netinet/tcp.h>

int net_init_addr(netctx_t *ctx, const char *ip, int port) {
    if (!ctx || !ip) return -1;
    memset(ctx, 0, sizeof(*ctx));
    ctx->sockfd = -1;
    ctx->server_addr.sin_family = AF_INET;
    ctx->server_addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &ctx->server_addr.sin_addr) != 1) return -1;
    return 0;
}

int net_connect(netctx_t *ctx) {
    if (!ctx) return -1;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;

    // Disable Nagle for low-latency chat
    int flag = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

    if (connect(s, (struct sockaddr*)&ctx->server_addr, sizeof(ctx->server_addr)) != 0) {
        close(s);
        return -1;
    }
    ctx->sockfd = s;
    return 0;
}

void net_disconnect(netctx_t *ctx) {
    if (!ctx) return;
    if (ctx->sockfd >= 0) {
        shutdown(ctx->sockfd, SHUT_RDWR);
        close(ctx->sockfd);
        ctx->sockfd = -1;
    }
}

int net_send_message(netctx_t *ctx, message_t *m) {
    if (!ctx || ctx->sockfd < 0 || !m) return -1;
    // Convert to network before sending
    message_to_network(m);
    ssize_t w = full_write(ctx->sockfd, m, sizeof(message_t));
    // Convert back to host just in case caller uses m afterwards
    message_to_host(m);
    return w == (ssize_t)sizeof(message_t) ? 0 : -1;
}

int net_recv_message(netctx_t *ctx, message_t *m) {
    if (!ctx || ctx->sockfd < 0 || !m) return -1;
    ssize_t r = full_read(ctx->sockfd, m, sizeof(message_t));
    if (r <= 0) return -1;
    message_to_host(m);
    return 0;
}
