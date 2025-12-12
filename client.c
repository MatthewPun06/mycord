// client_args.c
#include "client_args.h"
#include "net_client.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netdb.h>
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

void net_client_init(net_client_t *client, const char *ip, const char *domain, int port) {
    // fill the client information with 0s
    memset(client, 0, sizeof(*client));

    // initialize the port
    client->port = port;

    // initialize the domain/ip of the client
    if (domain && domain[0] != '\0') {
        client->use_domain = true;
        strncpy(client->domain, domain, sizeof(client->domain) - 1);
    } else {
        client->use_domain = false;
        strncpy(client->ip, ip, sizeof(client->ip) - 1);
    }
}

int net_client_connect(net_client_t *client) {
    // Create socket
    client->sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (client->sockfd < 0) {
        perror("socket");
        return -1;
    }

    // set the server address to 0s
    memset(&client->server_addr, 0, sizeof(client->server_addr));
    // IP_4 address
    client->server_addr.sin_family = AF_INET;
    // set the port using network endianness
    client->server_addr.sin_port = htons(client->port);

    // chooses domain vs ip
    if (client->use_domain) {
        // Resolve domain (DNS)
        struct addrinfo hints, *result;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET; // IP_4
        hints.ai_socktype = SOCK_STREAM; // TCP

        // attempt to resolve domain
        int err = getaddrinfo(client->domain, NULL, &hints, &result);
        if (err != 0) {
            fprintf(stderr, "DNS lookup failed: %s\n", gai_strerror(err));
            close(client->sockfd);
            return -1;
        }

        // get the first address
        struct sockaddr_in *addr = (struct sockaddr_in *)result->ai_addr;
        // gets the address and sets it to the client (copied struct)
        client->server_addr.sin_addr = addr->sin_addr;

        // frees the list of addresses resolved from the domain name
        freeaddrinfo(result);


    } else {
        // Use IP directly
        if (inet_pton(AF_INET, client->ip, &client->server_addr.sin_addr) <= 0) {
            perror("inet_pton");
            close(client->sockfd);
            return -1;
        }
    }

    // Connect
    if (connect(client->sockfd, (struct sockaddr *)&client->server_addr,
                sizeof(client->server_addr)) < 0) {
        perror("connect");
        close(client->sockfd);
        return -1;
    }

    return 0;
}

void net_client_close(net_client_t *client) {
    // if the socket exists, close it
    if (client->sockfd > 0) {
        close(client->sockfd);
    }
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


    // declare and innitialize client
    net_client_t client;
    net_client_init(&client, args.ip, args.domain, args.port);

    // attempt to connect to the server
    if (net_client_connect(&client) != 0) {
        fprintf(stderr, "Failed to connect to server.\n");
        return 1;
    }

    printf("Connected!\n");

    // ---- your message send/recv threads go here ----

    net_client_close(&client);
    return 0;

}
