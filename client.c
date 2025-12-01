#include <stdbool.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <signal.h>
#include <ctype.h>
#include <stdint.h>

// typedef enum MessageType { ... } message_type_t;
// typedef struct __attribute__((packed)) Message { ... } message_t;
typedef struct Settings {
    struct sockaddr_in server;
    bool quiet;
    int socket_fd;
    bool running;
    char username[32];
} settings_t;

static char* COLOR_RED = "\033[31m";
static char* COLOR_GRAY = "\033[90m";
static char* COLOR_RESET = "\033[0m";
static settings_t settings = {0};

enum {
    NONE,
    IP,
    DOMAIN,
    PORT
};

// creates an array to store the help text
const static char* help_text[] = {
    "usage: ./client [-h] [--port PORT] [--ip IP] [--domain DOMAIN] [--quiet]\n",
    "mycord client\n",
    "options:",
    "  --help                show this help message and exit",
    "  --port PORT           port to connect to (default: 8080)",
    "  --ip IP               IP to connect to (default: \"127.0.0.1\")",
    "  --domain DOMAIN       Domain name to connect to (if domain is specified, IP must not be)",
    "  --quiet               do not perform alerts or mention highlighting\n",
    "examples:",
    "  ./client --help (prints the above message)",
    "  ./client --port 1738 (connects to a mycord server at 127.0.0.1:1738)",
    "  ./client --domain example.com (connects to a mycord server at example.com:8080)"
};

/*
    prints out the help text into stdout (not async safe)
*/
void print_help() {
    // loop through the array of help text
    for (int i = 0; i < 12; i++) {
        // print each element of the array on a new line
        printf("%s\n", help_text[i]);
    }
}

/*
    prints the missing argument error for each arg type into stderr

    @param arg_type : the type of argument specified in the error message
*/
void print_argument_error(int arg_type) {
    if (arg_type == PORT) {
        fprintf(stderr, "Missing the argument for --port\n");
    }
    else if (arg_type == IP) {
        fprintf(stderr, "Missing the argument for --ip\n");
    }
    else if (arg_type == DOMAIN) {
        fprintf(stderr, "Missing the argument for --domain\n");
    }
}

/*
    processes the arguments and parses the information into settings

    @param argc : number of arguments
    @param argv : the value of the arguments

    @return 0 if the parse was successful and the program should continue
            1 if the parse was successful and the program should end
            -1 if the parse was unsuccessful and the program should end
*/
int process_args(int argc, char *argv[]) {
    char* port = "8080";
    char* ip = "127.0.0.1";
    char* domain = NULL;

    bool ip_used = 0, domain_used = 0;;

    int argument_type = 0;
    for (int i = 1; i < argc; i++) {
        if (strncmp("-h", argv[i], 2) == 0 ||
            strncmp("--help", argv[i], 6) == 0) {
            // handle if another command is missing argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }

            // print out help text
            print_help();
            return 1; // return and end program
        }
        else if (strncmp("--port", argv[i], 6) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }
            // set the argument type to port to set the port on the next round
            argument_type = PORT;
        }
        else if (strncmp("--ip", argv[i], 4) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }
            if (domain_used) {
                // print an error message to standard error
                fprintf(stdout, "IP address cannot be specified with a domain name. Choose one.\n");
                return -1;
            }
            argument_type = IP;
            ip_used = 1;
        }
        else if (strncmp("--domain", argv[i], 8) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }
            if (ip_used) {
                // print an error message to standard error
                fprintf(stdout, "IP address cannot be specified with a domain name. Choose one.\n");
                return -1;
            }
            argument_type = DOMAIN;
            domain_used = 1;
        }
        else if (strncmp("--quiet", argv[i], 7) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }
            settings.quiet = 1; // set quiet to true (1)
        }
        else {
            // sets the arguments
            if (argument_type == 0) {
                fprintf(stderr, "Invalid command line argument\n");
                return -1;
            }
            else if (argument_type == PORT) {
                port = argv[i];
            }
            else if (argument_type == IP) {
                ip = argv[i];
            }
            else if (argument_type == DOMAIN) {
                domain = argv[i];
            }
            argument_type = NONE;
        }
    }

    // initializes the information in settings

    // initializes the socket file descriptor
    settings.socket_fd = socket(AF_INET, SOCK_STREAM, 0); // create a TCP socket
    if (settings.socket_fd == -1) { // handle the error
        fprintf(stderr, "Error on socket creation\n");
        return -1;
    }

    // initializes the server in settings
    // setup the address information
    settings.server.sin_family = AF_INET; // IPv4, type of ip address
    settings.server.sin_port = htons(atoi(port)); // host to network, store the port number

    // resolve the address
    if (domain != NULL) {
        // uses the domain
        struct addrinfo hints, *res;

        memset(&hints, 0, sizeof hints); // resets the data in hints
        hints.ai_family = AF_INET; // IPv4
        hints.ai_socktype = SOCK_STREAM; // TCP

        // uses the hints to resolve potential domain names
        if (getaddrinfo(domain, port, &hints, &res) != 0) {
            fprintf(stderr, "DNS lookup failed");
            return -1;
        }

        // uses the first resolved address' sin_addr
        settings.server.sin_addr = ((struct sockaddr_in*) (res -> ai_addr)) -> sin_addr;
    }
    // uses the ip address
    else if (inet_aton(ip, &settings.server.sin_addr) != 1) {
        return -1;
    }

    return 0;
}

int get_username() {
    return -1;
}

/*
    creates a socket and initializes it into settings

    @return 0 if successful, -1 if not
*/
int create_socket() {
   // initializes the socket file descriptor
    settings.socket_fd = socket(AF_INET, SOCK_STREAM, 0); // create a TCP socket
    if (settings.socket_fd == -1) { // handle the error
        fprintf(stderr, "Error on socket creation\n");
        return -1;
    }

    return 0; // success
}

void handle_signal(int signal) {
    return;
}

ssize_t perform_full_read(void *buf, size_t n) {
    return -1;
}

void* receive_messages_thread(void* arg) {
    // while some condition(s) are true
        // read message from the server (ensure no short reads)
        // check the message type
            // for message types, print the message and do highlight parsing (if not quiet)
            // for system types, print the message in gray with username SYSTEM
            // for disconnect types, print the reason in red with username DISCONNECT and exit
            // for anything else, print an error
}

int main(int argc, char *argv[]) {
    // setup sigactions (ill-advised to use signal for this project, use sigaction with default (0) flags instead)

    // parse arguments
    int status = process_args(argc, argv);

    if (status != 0) return status; // if status is 1 or -1, end the program

    // get username

    // create socket

    // connect to server

    // create and send login message

    // create and start receive messages thread

    // while some condition(s) are true
        // read a line from STDIN
        // do some error checking (handle EOF, EINTR, etc.)
        // send message to the server
    
    // wait for the thread / clean up

    // cleanup and return
}
