// client_args.c
#include "client_args.h"
#include "net_client.h"
#include "message_io.h"
#include "net_util.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <stdlib.h>
#include <getopt.h>
#include <time.h>
#include <pthread.h>
#include <string.h>
#include <pwd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>

#define RED     "\033[31m"
#define GRAY    "\033[90m"
#define RESET   "\033[0m"

volatile int running = 1;

typedef struct {
    int sockfd;
    bool quiet;
    char username[USERNAME_LEN];   // your own username
    volatile int *running;         // shared flag
} thread_ctx_t;

pthread_t recv_tid = 0;
pthread_t send_tid = 0;

///////////////////
//  CLI PARSING  //
///////////////////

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
                    fprintf(stderr, "Error: Invalid port number: %s\n", optarg);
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

char *get_username_exec() {
    // pipes (read and write)
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("Error: pipe");
        return NULL;
    }

    // forking copies the pipes
    pid_t pid = fork();
    if (pid < 0) {
        perror("Error: fork");
        return NULL;
    }

    if (pid == 0) {
        // --- CHILD ---
        close(pipefd[0]);            // close read end
        dup2(pipefd[1], STDOUT_FILENO);  // redirect stdout to pipe
        close(pipefd[1]);

        // Replace child with script
        execl("./get_user.sh", "get_user.sh", (char *)NULL);

        // If exec fails:
        perror("Error: exec (finding username)");
        exit(1);
    }

    // --- PARENT ---
    close(pipefd[1]);  // close write end

    // read username from the pipe
    char buffer[USERNAME_LEN-1] = {0};
    ssize_t n = read(pipefd[0], buffer, sizeof(buffer) - 1);
    close(pipefd[0]);

    waitpid(pid, NULL, 0);  // clean up child

    if (n <= 0) {
        return NULL;
    }

    // strip newline if present
    if (buffer[n - 1] == '\n') {
        buffer[n - 1] = '\0';
    }

    char *username = malloc(USERNAME_LEN);
    strcpy(username, buffer);
    return username;
}

////////////////////////
// NETWORK CONNECTION //
////////////////////////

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
        perror("Error: socket creation");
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
            fprintf(stderr, "Error: DNS lookup failed: %s\n", gai_strerror(err));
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
            perror("Error: inet_pton");
            close(client->sockfd);
            return -1;
        }
    }

    // Connect
    if (connect(client->sockfd, (struct sockaddr *)&client->server_addr,
                sizeof(client->server_addr)) < 0) {
        perror("Error: connect");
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



///////////////////////////////
// RECIEVE AND SEND PTHREADS //
///////////////////////////////

static void format_timestamp(char *out, size_t size, uint32_t timestamp) {
    time_t t = timestamp;
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(out, size, "%Y-%m-%d %H:%M:%S", &tm);
}


void print_message_recv(const message_t *msg, const char *my_username, thread_ctx_t *ctx) {
    // Convert timestamp to human-readable format
    time_t t = (time_t)msg->timestamp;
    struct tm tm;
    localtime_r(&t, &tm);

    char tbuf[32];
    format_timestamp(tbuf, sizeof(tbuf), t);

    // Print prefix: [timestamp] username:
    printf("[%s] %s: ", tbuf, msg->username);

    // Inline printing with mention highlighting
    size_t ulen = strlen(my_username);
    const char *p = msg->message;

    while (*p) {
        if (*p == '@' && strncmp(p + 1, my_username, ulen) == 0) {
            if (ctx -> quiet) {
                printf("@%s", my_username);
            }
            else {
                // Highlight mention: bell + red ANSI
                printf("\a\033[31m@%s\033[0m", my_username);
            }
            p += 1 + ulen;
        } else {
            putchar(*p);
            p++;
        }
    }

    putchar('\n');
    fflush(stdout);  // ensure it prints immediately
}

void print_disconnect(const message_t *msg) {
    printf("\033[31m[DISCONNECT] %s\033[0m\n", msg->message);
    fflush(stdout);
}

void print_system(const message_t *msg) {
    printf("\033[90m[SYSTEM] %s\033[0m\n", msg->message);
    fflush(stdout);
}

void *recv_thread(void *arg) {
pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, NULL);

    thread_ctx_t *ctx = (thread_ctx_t *)arg;
    message_t msg;

    while (*ctx->running) {
        if (read_full(ctx->sockfd, &msg, sizeof(msg)) <= 0) {
            // Server closed connection
            running = 0;
            break;
        }

        msg.type = ntohl(msg.type);
        msg.timestamp = ntohl(msg.timestamp);

        switch (msg.type) {
            case MSG_MESSAGE_RECV:
                print_message_recv(&msg, ctx->username, ctx);
                break;

            case MSG_DISCONNECT:
                running = 0;
                print_disconnect(&msg);
                pthread_cancel(send_tid);
                pthread_exit(NULL);

            case MSG_SYSTEM:
                print_system(&msg);
                break;

            default:
                fprintf(stderr, "Error: Unknown message type %u\n", msg.type);
                break;
        }
    }
    pthread_exit(NULL);
}

void *send_thread(void *arg) {
pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, NULL);

    thread_ctx_t *ctx = (thread_ctx_t *) arg;
    char line[MESSAGE_LEN];

    while (*ctx->running) {
        if (!fgets(line, sizeof(line), stdin)) {
            // EOF encountered
            *ctx->running = 0;
            break;
        }

        // Strip newline
        line[strcspn(line, "\n")] = '\0';

        if (strlen(line) == 0) {
            const char *err = "Error: Cannot send empty message.\n";
            write(STDERR_FILENO, err, strlen(err));
            continue;
        }
        message_t msg = make_send_message(ctx -> username, line);
        if (send_message(ctx->sockfd, &msg) < 0) {
            *ctx->running = 0;
            break;
        }
    }
    message_t logout = make_logout_message();
    send_message(ctx -> sockfd, &logout);

    pthread_exit(0);
}


/////////////////////
// SIGNAL HANDLING //
/////////////////////

void handle_signal(int sig) {
    running = 0;  // tell threads to stop
    pthread_cancel(recv_tid);
    pthread_cancel(send_tid);
}

void setup_signal_handlers() {
    struct sigaction sa;
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}


int main(int argc, char **argv) {
    setup_signal_handlers();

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

    // get username
    args.username = get_username_exec();

    if (!args.username) {
        fprintf(stderr, "Error: Failed to get username.\n");
        return 1;
    }

    // declare and innitialize client
    net_client_t client;
    net_client_init(&client, args.ip, args.domain, args.port);

    // attempt to connect to the server
    if (net_client_connect(&client) != 0) {
        fprintf(stderr, "Error: Failed to connect to server.\n");
        free(args.username);
        return 1;
    }

    // login
    message_t login = make_login_message(args.username);
    send_message(client.sockfd, &login);

    // initialize thread contexts
    thread_ctx_t ctx = {
        .sockfd = client.sockfd,
        .running = &running,
        .quiet = args.quiet
    };

    // copy the username into the threads
    strncpy(ctx.username, args.username, USERNAME_LEN - 1);

    // declare pthreads and create them
    pthread_create(&recv_tid, NULL, recv_thread, &ctx);
    pthread_create(&send_tid, NULL, send_thread, &ctx);

    // when the threads exit, end up here
    pthread_join(send_tid, NULL);
    pthread_join(recv_tid, NULL);

    // safely close

    net_client_close(&client);
    free(args.username);
    return 0;

}
