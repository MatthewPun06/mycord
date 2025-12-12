// client_args.h
#ifndef CLIENT_ARGS_H
#define CLIENT_ARGS_H

#include <stdbool.h>

typedef struct {
    int port;
    char ip[256];
    char domain[256];
    char *username;
    bool quiet;
    bool show_help;
    bool ip_set_explicitly;
} client_args_t;

int parse_args(int argc, char **argv, client_args_t *args);
void print_help(const char *progname);

#endif
