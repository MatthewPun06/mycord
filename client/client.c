/*
 * client.c
 *
 * A modular, documented chat client. Build with the provided Makefile.
 *
 * Features:
 *  - Clean argument parsing (--ip, --port, --quiet, --help)
 *  - Safe signal handling (set a flag; cleanup in main)
 *  - Threaded receiver for incoming messages
 *  - Robust full_read/full_write wrappers
 *  - Message validation and structured protocol
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <pthread.h>
#include <stdbool.h>
#include <time.h>
#include "message.h"
#include "util.h"
#include "net.h"
#include <unistd.h>
#define DEFAULT_PORT 8080
#define DEFAULT_IP "127.0.0.1"

static volatile sig_atomic_t stop_requested = 0;

typedef struct Client {
    netctx_t net;
    bool quiet;
    bool logged_in;
    char username[USERNAME_MAX];
    pthread_t recv_thread;
} Client;

static void sig_handler(int sig) {
    (void)sig;
    stop_requested = 1;
}

static void print_help(const char *prog) {
    printf("usage: %s [--ip IP] [--port PORT] [--quiet] [--help]\n", prog);
}

// Thread that receives messages and prints them.
static void* receiver(void *arg) {
    Client *c = (Client*)arg;
    message_t m;
    while (!stop_requested) {
        if (net_recv_message(&c->net, &m) != 0) {
            // connection closed or error
            fprintf(stderr, "Connection closed by server or error receiving message\n");
            stop_requested = 1;
            break;
        }

        switch (m.message_type) {
            case MSG_RECV:
                // print with timestamp and username
                {
                    time_t ts = (time_t)m.timestamp;
                    char tbuf[64];
                    strftime(tbuf, sizeof(tbuf), "%F %T", localtime(&ts));
                    printf("[%s] %s: %s\n", tbuf, m.username, m.message);
                }
                break;
            case MSG_SYSTEM:
                printf("[SYSTEM] %s\n", m.message);
                break;
            case MSG_DISCONNECT:
                fprintf(stderr, "[DISCONNECT] %s\n", m.message);
                stop_requested = 1;
                char *empty_message = "\n";
                kill(getpid(), SIGINT);
                break;
            default:
                fprintf(stderr, "[WARN] Unknown message type %u\n", (unsigned)m.message_type);
                break;
        }
        fflush(stdout);
    }
    return NULL;
}

int main(int argc, char **argv) {
    const char *ip = DEFAULT_IP;
    int port = DEFAULT_PORT;
    Client client;
    memset(&client, 0, sizeof(client));
    client.net.sockfd = -1;

    // Simple argument parsing
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            client.quiet = true;
        } else if (strcmp(argv[i], "--ip") == 0) {
            if (i + 1 >= argc) { fprintf(stderr, "--ip requires an argument\n"); return 1; }
            ip = argv[++i];
        } else if (strcmp(argv[i], "--port") == 0) {
            if (i + 1 >= argc) { fprintf(stderr, "--port requires an argument\n"); return 1; }
            if (parse_port(argv[++i], &port) != 0) { fprintf(stderr, "Invalid port\n"); return 1; }
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            print_help(argv[0]);
            return 1;
        }
    }

    // Get username
    if (get_username_safe(client.username, sizeof(client.username)) != 0) {
        fprintf(stderr, "Unable to determine username. Please set $USER or run as a user with a valid login.\n");
        return 1;
    }

    // Prepare networking
    if (net_init_addr(&client.net, ip, port) != 0) {
        fprintf(stderr, "Invalid server IP: %s\n", ip);
        return 1;
    }

    // Setup signal handlers
    struct sigaction sa = {0};
    sa.sa_handler = sig_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    if (net_connect(&client.net) != 0) {
        fprintf(stderr, "Failed to connect to %s:%d\n", ip, port);
        return 1;
    }

    // Send login message
    message_t login = {0};
    login.message_type = MSG_LOGIN;
    login.timestamp = (uint32_t)time(NULL);
    strncpy(login.username, client.username, USERNAME_MAX - 1);

    if (!message_is_valid(&login)) {
        fprintf(stderr, "Login message invalid (username validation failed)\n");
        net_disconnect(&client.net);
        return 1;
    }

    if (net_send_message(&client.net, &login) != 0) {
        fprintf(stderr, "Failed to send login\n");
        net_disconnect(&client.net);
        return 1;
    }
    client.logged_in = true;

    // Start receiver thread
    if (pthread_create(&client.recv_thread, NULL, receiver, &client) != 0) {
        fprintf(stderr, "Failed to create receive thread\n");
        net_disconnect(&client.net);
        return 1;
    }

    // Main loop: read stdin lines and send them as messages
    char line[MESSAGE_MAX];
    while (!stop_requested) {
        int r = get_line_stdin(line, sizeof(line));
        if (r < 0) {
            // treat EOF / error as a quit
            break;
        }

        message_t out = {0};
        out.message_type = MSG_SEND;
        out.timestamp = (uint32_t)time(NULL);
        strncpy(out.username, client.username, USERNAME_MAX - 1);
        strncpy(out.message, line, MESSAGE_MAX - 1);

        if (!message_is_valid(&out)) {
            fprintf(stderr, "Invalid message (contains non-printable characters or empty)\n");
            continue;
        }

        if (net_send_message(&client.net, &out) != 0) {
            fprintf(stderr, "Failed to send message; disconnecting\n");
            stop_requested = 1;
            break;
        }
    }

    // Logout if logged in
    if (client.logged_in && client.net.sockfd >= 0) {
        message_t logout = {0};
        logout.message_type = MSG_LOGOUT;
        logout.timestamp = (uint32_t)time(NULL);
        strncpy(logout.username, client.username, USERNAME_MAX - 1);
        // best-effort send (ignore error)
        net_send_message(&client.net, &logout);
    }

    // Request receiver to stop and cleanup
    stop_requested = 1;
    net_disconnect(&client.net);
    pthread_join(client.recv_thread, NULL);

    return 0;
}

