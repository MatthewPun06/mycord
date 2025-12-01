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
    processes the arguments and parses the information into settings

    @param argc : number of arguments
    @param argv : the value of the arguments

    @return 0 if the parse was successful and the program should continue
            1 if the parse was successful and the program should end
            -1 if the parse was unsuccessful and the program should end
*/
int process_args(int argc, char *argv[]) {
    char* port = "8080\0";
    char* ip = "127.0.0.1\0";
    char* domain = ip;

    bool ip_used = 0, domain_used = 0;;

    for (int i = 0; i < argc; i++) {
        if (strncmp("-h", argv[i], 2) == 0 ||
            strncmp("--help", argv[i], 6) == 0) {
            // print out help text
            print_help();
            return 1; // return and end program
        }
        else if (strncmp("--port", argv[i], 6) == 0) {

        }
        else if (strncmp("--ip", argv[i], 4) == 0) {
            if (domain_used) {
                // print an error message to standard error
                fprintf(stdout, "IP address cannot be specified with a domain name. Choose one.");
                return -1;
            }
            ip_used = 1;
            ip = argv[i];
        }
        else if (strncmp("--domain", argv[i], 8) == 0) {
            if (ip_used) {
                // print an error message to standard error
                fprintf(stdout, "IP address cannot be specified with a domain name. Choose one.");
                return -1;
            }
            domain_used = 1;
            domain = argv[i];
        }
        else if (strncmp("--quiet", argv[i], 7) == 0) {
            settings.quiet = 1; // set quiet to true (1)
        }

    }
    return -1;
}

int get_username() {
    return -1;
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
