#ifndef NET_CLIENT_H
#define NET_CLIENT_H

#include <stdbool.h>
#include <netinet/in.h>

typedef struct {
    int sockfd;
    struct sockaddr_in server_addr;
    char ip[256];
    char domain[256];
    int port;
    bool use_domain;
} net_client_t;

/**
 * Initialize a net_client_t struct.
 */
void net_client_init(net_client_t *client, const char *ip, const char *domain, int port);

/**
 * Create a socket and connect to the server.
 * Supports both IP and domain name.
 * Returns 0 on success, -1 on failure.
 */
int net_client_connect(net_client_t *client);

/**
 * Close the socket.
 */
void net_client_close(net_client_t *client);

#endif
