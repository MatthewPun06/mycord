// client_args.c
#include "client_args.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <getopt.h>


void print_help(const char *progname) {
    printf("usage: %s [-h] [--port PORT] [--ip IP] [--domain DOMAIN] [--quiet]\n\n", progname);
    printf("mycord client\n\n");
    printf("options:\n");
    printf("  --help                show this help message and exit\n");
    printf("  --port PORT           port to connect to (default: 8080)\n");
    printf("  --ip IP               IP to connect to (default: \"127.0.0.1\")\n");
    printf("  --domain DOMAIN       Domain name to connect to (if domain is specified, IP must not be)\n");
    printf("  --quiet               do not perform alerts or mention highlighting\n\n");
    printf("examples:\n");
    printf("  %s --help (prints the above message)\n", progname);
    printf("  %s --port 1738 (connects to a mycord server at 127.0.0.1:1738)\n", progname);
    printf("  %s --domain example.com (connects to a mycord server at example.com:8080)\n", progname);
}

int parse_args(int argc, char **argv, client_args_t *args) {
    // defaults arguments
    args->port = 8080;
    strcpy(args->ip, "127.0.0.1");
    args->domain[0] = '\0';
    args->quiet = false;
    args->show_help = false;
    args->ip_set_explicitly = false;

    // set the behavior of the cli arguments (short, long, args, required, etc)
    static struct option long_opts[] = {
        {"help",   no_argument,       0, 'h'},
        {"port",   required_argument, 0, 'p'},
        {"ip",     required_argument, 0, 'i'},
        {"domain", required_argument, 0, 'd'},
        {"quiet",  no_argument,       0, 'q'},
        {0, 0, 0, 0}
    };

    int opt, long_index = 0;

    // uses the getopt library to parse arguments
    // letters represent command line tags and : represents arguments
    while ((opt = getopt_long(argc, argv, "hp:i:d:q", long_opts, &long_index)) != -1) {
        // switches behavior depending on what option is chosen
        switch (opt) {
            case 'h':
                args->show_help = true;
                return 0;

            case 'p':
                // optarg is a global variable from the getopts library
                args->port = atoi(optarg);
                if (args->port <= 0 || args->port > 65535) {
                    fprintf(stderr, "Invalid port number: %s\n", optarg);
                    return -1;
                }
                break;

            case 'i':
                // prevents ip and domain from being used together
                if (args->domain[0] != '\0') {
                    fprintf(stderr, "Error: --ip and --domain cannot be used together.\n");
                    return -1;
                }
                args->ip_set_explicitly = true;
                strncpy(args->ip, optarg, sizeof(args->ip) - 1);
                break;

            case 'd':
                // prevent ip and domain from being used together
                if (args->ip_set_explicitly) {
                    fprintf(stderr, "Error: --domain cannot be used with --ip.\n");
                    return -1;
                }
                strncpy(args->domain, optarg, sizeof(args->domain) - 1);
                args->ip[0] = '\0'; // disable IP
                break;

            case 'q':
                args->quiet = true;
                break;

            default:
                return -1;
        }
    }

    return 0;
}


int main(int argc, char **argv) {
    client_args_t args;

    // if the cli arguments are misformed, print help and exit with error code 1
    if (parse_args(argc, argv, &args) != 0) {
        print_help(argv[0]);
        return 1;
    }

    // if the user wants help, print help and exit with code 0
    if (args.show_help) {
        print_help(argv[0]);
        return 0;
    }

    // DEBUG LINES
    printf("port = %d\n", args.port);
    printf("quiet = %d\n", args.quiet);

    if (args.domain[0] != '\0')
        printf("domain = %s\n", args.domain);
    else
        printf("ip = %s\n", args.ip);

    return 0;
}
