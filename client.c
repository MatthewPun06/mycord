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

typedef enum MessageType {
    LOGIN,
    LOGOUT,
    MESSAGE_SEND,
    MESSAGE_RECV,
    DISCONNECT,
    SYSTEM
} message_type_t;

typedef struct __attribute__((packed)) Message {
    unsigned int message_type;
    char username[32];
    char message[1024];
    unsigned int timestamp;
} message_t;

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
static bool connected = 0;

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

        // the commented code uses addrinfo
        //struct addrinfo hints, *res;

        //memset(&hints, 0, sizeof hints); // resets the data in hints
        //hints.ai_family = AF_INET; // IPv4
        //hints.ai_socktype = SOCK_STREAM; // TCP

        // uses the hints to resolve potential domain names
        //if (getaddrinfo(domain, port, &hints, &res) != 0) {
        //    fprintf(stderr, "DNS lookup failed");
        //    return -1;
        //}

        // uses the first resolved address' sin_addr
        //settings.server.sin_addr = ((struct sockaddr_in*) (res -> ai_addr)) -> sin_addr;

        struct hostent *host_info = gethostbyname(domain);
        if (host_info == NULL) {
            fprintf(stderr, "Host could not be resolved\n");
            return -1;
        }
        if (host_info -> h_addrtype == AF_INET) {
            settings.server.sin_addr = *((struct in_addr *) ((host_info -> h_addr_list)[0]));
        }
    }
    // uses the ip address
    else if (inet_aton(ip, &settings.server.sin_addr) == 1) {
        fprintf(stderr, "IP address could not be used\n");
        return -1;
    }

    return 0;
}

int get_username() {
    // get username
    char *username = getlogin();

    // check if the username was successfully gotten
    if (username == NULL) {
        fprintf(stderr, "Error getting user name\n");
        return -1;
    }

    // check each character to see if it is printable or valid
    for (int i = 0; i < 31; i++) {
        // copy the characters over
        settings.username[i] = username[i];

        // if the username ends, finish
        if (username[i] == '\0') return 0;

        // checks if the character is printable
        if (!isprint(username[i])) {
            fprintf(stderr, "Username contains non-printable characters\n");
            return -1;
        }
    }
    return 0;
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

ssize_t perform_full_read(void *buf, size_t n) {
    return -1;
}

/*
    ensures that the message is in a proper format and will not interfere with the code

    @param message : a pointer to the message object

    @return 0 if the message is valid, -1 if not
*/
int verify_message(message_t *message) {
    // get a pointer to the message
    char text[1024];
    memcpy(text, message -> message, 1024);

    // iterate through each character
    for (int i = 0; i < 1023; i++) {
        // if a null terminator is found, then the message has ended and we can return 0
        if (text[i] == '\0') {
            if (i == 0 && message -> message_type == htonl(MESSAGE_SEND)) {
                fprintf(stderr, "Empty Message\n");
                return -1;
            }
            return 0;
        }
        if (text[i] == '\n') {
            // sets the rest of the string to null terminators
            memset(text + i, 0, 1024 - i);
            return 0;
        }
        // if any other non-printable character is found, then the message is invalid
        if (!isprint(text[i])) {
            fprintf(stderr, "Non-printable character present in the message\n");
            return -1;
        }
    }
    // ensure the text is null terminated
    if (text[1023] == '\0') return 0;
    fprintf(stderr, "Message is too long\n");
    return -1;
}

int write_message(message_t *message) {


    // converts the parts of the message into network order
    message -> message_type = htonl(message -> message_type);
    message -> timestamp = htonl(message -> timestamp);

    if (verify_message(message) != 0) return -1;

    // message and username are chars, so they don't need to be converted
    if (write(settings.socket_fd, message, sizeof(message)) <= 0) {
        fprintf(stderr, "Failed to send message\n");
        return -1;
    }

    printf("success\n");
    return 0;
}

void logout() {
    message_t logout_message = {0};
    logout_message.message_type = LOGOUT;
    memcpy(logout_message.username, settings.username, 32);
    write_message(&logout_message);
    connected = 0;

}

void handle_signal(int signal) {
    if (!connected) {
        close(settings.socket_fd);
        exit(1);
    }
    logout();
    connected = 0;
    return;
}
int print_message(message_t *message) {
    // formats the time
    time_t t_stamp = message -> timestamp;
    char time_str[80];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&t_stamp));

    // print the time and the username
    int c_printed = fprintf(stdout, "[%s] %s: ", time_str, message -> username);

    // start printing the message
    char *msg = (message -> message);

    // get the mention name
    char mention_text[33];
    memcpy(mention_text + 1, settings.username, 32);
    mention_text[0] = '@'; // formatted to include the @
    int mention_len = strnlen(mention_text, 33); // length of the string to be replaced

    // find the first appearance of the mention
    char *user_found = strstr(msg, mention_text);

    while (user_found != NULL) {
        // prints out the message until the @ mention
        c_printed += fprintf(stdout, "%.*s",user_found - msg, msg);

        // creates the alarm bell
        if (!settings.quiet) c_printed += fprintf(stdout, "\a");

        // prints the highlighted @ mention
        c_printed += fprintf(stdout, "%s%s%s", COLOR_RED, mention_text, COLOR_RESET);

        // copy the information from after the metion is found
        // the amt of information is buffer - what was already read
        msg = user_found + mention_len;
        user_found = strstr(msg, mention_text);
    }

    c_printed += fprintf(stdout, "%s\n", msg);

    return c_printed;

}

int print_system_message(message_t *message) {
    return fprintf(stdout, "%s[SYSTEM] %s%s\n", COLOR_GRAY, message -> message, COLOR_RESET);
}

int print_disconnect_message(message_t *message) {
    return fprintf(stdout, "%s[DISCONNECT] %s%s\n", COLOR_RED, message -> message, COLOR_RESET);
}
void* receive_messages_thread(void* arg) {
    bool connected = 1;
    while (connected) {
         message_t message;
         // read message from the server
         if (read(settings.socket_fd, &message, sizeof(message)) == sizeof(message_t)) {
             // translate to host
             message.timestamp = ntohl(message.timestamp);
             message.message_type = ntohl(message.message_type);

             // check message type
             if (message.message_type == MESSAGE_RECV) {
                 print_message(&message);
             }
             else if (message.message_type == SYSTEM) {
                 print_system_message(&message);
             }
             else if (message.message_type == DISCONNECT) {
                 print_disconnect_message(&message);
                 connected = 0;
                 int val = -1;
                 pthread_exit(&val);
             }
             else {
                 fprintf(stderr, "Error getting message\n");
             }
         }

    }
    // while some condition(s) are true
        // read message from the server (ensure no short reads)
        // check the message type
            // for message types, print the message and do highlight parsing (if not quiet)
            // for system types, print the message in gray with username SYSTEM
            // for disconnect types, print the reason in red with username DISCONNECT and exit
            // for anything else, print an error

    pthread_exit(0);
}

int main(int argc, char *argv[]) {
    // setup sigactions (ill-advised to use signal for this project, use sigaction with default (0) flags instead)
    struct sigaction sig_action = {0};
    sig_action.sa_handler = handle_signal;
    sigaction(SIGINT, &sig_action, NULL);
    sigaction(SIGTERM, &sig_action, NULL);

    // parse arguments
    int status = process_args(argc, argv);

    if (status != 0) return status; // if status is 1 or -1, end the program

    // get username
    if (get_username() != 0) return -1;
    // create socket
    if (create_socket() != 0) return -1;

    // connect to server
    if (connect(settings.socket_fd, (const struct sockaddr*) &settings.server, sizeof(settings.server)) != 0) {
        fprintf(stderr, "Connection unsuccessful [%s]\n", strerror(errno));
        close(settings.socket_fd);
        return -1;
    }

    connected = 1;

    // create and send login message
    message_t login_message = {0};
    login_message.message_type = LOGIN;
    memcpy(login_message.username, settings.username, 32);

    // send the login message
    // htonl converts from host to network (sending a message to the network)
    if (write_message(&login_message) != 0) {
        fprintf(stderr, "Unable to login\n");
        return -1;
    }

    // create and start receive messages thread
    pthread_t receive_thread;
    pthread_create(&receive_thread, NULL, receive_messages_thread, NULL);

    // write messages onto the server
    char *buffer;
    long unsigned int len = 1024;
    message_t message = {0};
    while (connected) {
        int status = getline(&buffer, &len, stdin);
        if (status == -1) {
            logout();
        }

        memcpy(message.username, settings.username, 32);
        message.message_type = MESSAGE_SEND;
        memset(message.message, 0, 1024);
        message.timestamp = time(NULL);
        write_message(&message);
    }

    // wait for the thread / clean up
    void *receive_thread_return;
    pthread_join(receive_thread, &receive_thread_return);

    if (*((int *) receive_thread_return) == 0) {
         logout();
    }
    close(settings.socket_fd);
}
