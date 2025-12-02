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

// define enumerated values for the message type that align with the server enums
typedef enum MessageType {
    LOGIN,
    LOGOUT,
    MESSAGE_SEND,
    MESSAGE_RECV=10,
    DISCONNECT=12,
    SYSTEM=13
} message_type_t;

// packed struct that aligns with the server struct
typedef struct __attribute__((packed)) Message {
    unsigned int message_type;
    unsigned int timestamp;
    char username[32];
    char message[1024];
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

// connected is a condition that controls the loops that receive and write messages
volatile sig_atomic_t connected = 0;
// logged_in is a variable that tracks when the user is logged in so that when logout is called
// we only send 1 logout message
static int logged_in = 0;

// types of command line inputs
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
        fprintf(stderr, "Error: Missing the argument for --port\n");
    }
    else if (arg_type == IP) {
        fprintf(stderr, "Error: Missing the argument for --ip\n");
    }
    else if (arg_type == DOMAIN) {
        fprintf(stderr, "Error: Missing the argument for --domain\n");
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
    // defines default values for port (8080), ip (self), and domain (null)
    char* port = "8080";
    char* ip = "127.0.0.1";
    char* domain = NULL;

    // tracks if ip or domain are used to ensure that only one is defined
    bool ip_used = 0, domain_used = 0;

    // defines what argument to fill
    int argument_type = 0;

    // iterate through the argument values
    for (int i = 1; i < argc; i++) {
        // handles the help command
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
        // handles setting the port number to be used
        else if (strncmp("--port", argv[i], 6) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }

            // set the argument type to port to set the port on the next round
            argument_type = PORT;
        }
        // handle setting the ip address to be used
        else if (strncmp("--ip", argv[i], 4) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }

            // ensure that the domain isn't also used
            if (domain_used) {
                // print an error message to standard error
                fprintf(stdout, "Error: IP address cannot be specified with a domain name. Choose one.\n");
                return -1;
            }

            // set the argument type to set IP address
            argument_type = IP;

            // set ip_used to true to disallow the use of domain
            ip_used = 1;
        }
        // handle setting the domain to be used
        else if (strncmp("--domain", argv[i], 8) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }

            // ensure that the ip cannot also be used with the domain
            if (ip_used) {
                // print an error message to standard error
                fprintf(stdout, "Error: IP address cannot be specified with a domain name. Choose one.\n");
                return -1;
            }

            // set the domain on the next argument value
            argument_type = DOMAIN;

            // disallow the used of ip addresses because domain is being used
            domain_used = 1;
        }
        // handle setting the quiet setting
        else if (strncmp("--quiet", argv[i], 7) == 0) {
            // handle if another command is missing an argument
            if (argument_type != 0) {
                print_argument_error(argument_type);
                return -1;
            }

            // set quiet to true (1)
            settings.quiet = 1;
        }
        else {
            // sets the arguments
            if (argument_type == 0) {
                fprintf(stderr, "Error: Invalid command line argument\n");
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
            // when the other arguments are set, reset the argument type to allow the use of other
            // command line arguments
            argument_type = NONE;
        }
    }

    // initializes the server in settings to allow use to communicate with it

    // setup the address information
    settings.server.sin_family = AF_INET; // IPv4, type of ip address
    settings.server.sin_port = htons(atoi(port)); // host to network, store the port number of the server

    // resolve the address of the server
    if (domain != NULL) {
        // uses the domain
        struct hostent *host_info = gethostbyname(domain);
        if (host_info == NULL) {
            fprintf(stderr, "Error: Host could not be resolved\n");
            return -1;
        }
        if (host_info -> h_addrtype == AF_INET) {
            settings.server.sin_addr = *((struct in_addr *) ((host_info -> h_addr_list)[0]));
        }
    }
    // uses the ip address
    else if (inet_aton(ip, &settings.server.sin_addr) == 1) {
        fprintf(stderr, "Error: IP address could not be used\n");
        return -1;
    }

    return 0;
}

/*
    sets the username in settings, ensuring it is a valid one

    @return 0 if it was successful, -1 if not
*/
int get_username() {
    // get username
    char *username = getlogin();

    // check if the username was successfully gotten
    if (username == NULL) {
        fprintf(stderr, "Error: Error getting user name\n");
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
            fprintf(stderr, "Error: Username contains non-printable characters\n");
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

/*
    reads the data given from the server

    @param buf : a pointer to store the information received from the server
    @param n : the number of bytes to read

    @return the size of the buffer read
*/
ssize_t perform_full_read(void *buf, size_t n) {
    ssize_t bytes = 0;
    char *buffer = buf;

    while (bytes < n) {
        // read the rest starting from buffer + bytes
        ssize_t bytes_read = read(settings.socket_fd, buffer + bytes, n - bytes);

        if (bytes_read == 0) return 0; // connection closed
        if (bytes_read < 0) return -1; // error occurred

        bytes += bytes_read; // track the size of the total read
    }
    return bytes;
}

/*
    ensures that the message is in a proper format and will not interfere with the code

    @param message : a pointer to the message object

    @return 0 if the message is valid, -1 if not
*/
int verify_message(message_t *message) {
    // get a pointer to the message

    // iterate through each character
    for (int i = 0; i < 1023; i++) {
        char c = (message -> message) [i];
        // if a null terminator is found, then the message has ended and we can return 0
        if (c == '\0') {
            if (i == 0 && message -> message_type == htonl(MESSAGE_SEND)) {
                fprintf(stderr, "Error: Empty Message\n");
                return -1;
            }
            return 0;
        }
        if (c == '\n') {
            // sets the rest of the string to null terminators
            memset(((char*) &(message->message)) + i, 0, 1024 - i);
            return 0;
        }
        // if any other non-printable character is found, then the message is invalid
        if (!isprint(c)) {
            fprintf(stderr, "Error: Non-printable character present in the message\n");
            return -1;
        }
    }
    // ensure the text is null terminated
    if ((message -> message)[1023] == '\0') return 0;
    fprintf(stderr, "Error: Message is too long\n");
    return -1;
}

/*
    write a message into the socket (into the server)

    @param message : the message to send/write to the server/socket

    @return 0 if it was successful, -1 if not
*/
int write_message(message_t *message) {

    // converts the parts of the message into network order
    message -> message_type = htonl(message -> message_type);
    message -> timestamp = htonl(message -> timestamp);

    // ensure that the message is valid
    if (verify_message(message) != 0) return -1;

    // message and username are chars, so they don't need to be converted
    if (write(settings.socket_fd, message, sizeof(message_t)) <= 0) {
        fprintf(stderr, "Error: Failed to send message\n");
        return -1;
    }
    return 0;
}

/*
    send a logout message to the server
*/
void logout() {
    // ensure that we are still logged in (not sending messages into the void)
    if (logged_in) {

        // set logged_in to false (because we are logging out now)
        logged_in = 0;

        // initialize the data in the message to 0
        message_t logout_message = {0};

        // set the message type to LOGOUT using network order
        logout_message.message_type = htonl(LOGOUT); // host to network

        // write the username into the logout message
        memcpy(logout_message.username, settings.username, 32);

        // write to the socket (send the message)
        write(settings.socket_fd, &logout_message, sizeof(message_t));
    }

    // break out of the loops, ensuring that we are not connected anymore
    connected = 0;
}

/*
    handle interrupt and terminate signals

    @param signal : signal received
*/
void handle_signal(int signal) {
    // if we haven't connected yet, then close the socket and exit
    if (!connected) {
        close(settings.socket_fd);
        exit(1);
    }

    // logout otherwise
    logout();

    // the blocking responses will end, exiting the loops and then automatically clean up from the
    // code in the main method
}

/*
    prints the message into the terminal using a proper format
    @mentions to the user are highlighted and an alert is sounded if quiet == 0

    @param message : the message to print into stdout

    @return 0 if successful
*/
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
        if (!settings.quiet) c_printed += fprintf(stdout, "\a%s", COLOR_RED);

        // prints the highlighted @ mention
        c_printed += fprintf(stdout, "%s", mention_text);

        // resets the color if not in quiet mode
        if (!settings.quiet) c_printed += fprintf(stdout, "%s", COLOR_RESET);

        // copy the information from after the metion is found
        // the amt of information is buffer - what was already read
        msg = user_found + mention_len;
        user_found = strstr(msg, mention_text);
    }

    // print the rest of the message into stdout
    c_printed += fprintf(stdout, "%s\n", msg);

    return c_printed;

}


/*
    print the system message using the gray color

    @param message : the message to be printed
*/
int print_system_message(message_t *message) {
    return fprintf(stdout, "%s[SYSTEM] %s%s\n", COLOR_GRAY, message -> message, COLOR_RESET);
}

/*
    print the disconnect message using red

    @param message : the disconnect message
*/
int print_disconnect_message(message_t *message) {
    return fprintf(stdout, "%s[DISCONNECT] %s%s\n", COLOR_RED, message -> message, COLOR_RESET);
}

/*
    the thread to receive messages from the server

    @param arg : arguments to pass into the thread
*/
void* receive_messages_thread(void* arg) {
    // run while still connected to the server
    while (connected) {
         message_t message;

         // read message from the server
         if (perform_full_read(&message, sizeof(message_t)) == sizeof(message_t)) {

             // translate to host
             message.timestamp = ntohl(message.timestamp);
             message.message_type = ntohl(message.message_type);

             // check message type and print accordingly
             if (message.message_type == MESSAGE_RECV) {
                 print_message(&message);
             }
             else if (message.message_type == SYSTEM) {
                 print_system_message(&message);
             }
             else if (message.message_type == DISCONNECT) {
                 print_disconnect_message(&message);

                 // interrupt blocking signals (the thread sending messages into the server)
                 kill(getpid(), SIGINT);

                 // logout and disconnect
                 logout();
             }
             else {
                 fprintf(stderr, "Error: Error getting message\n");
             }
         }
         else {
             // if unable to get a full read, end the program to keep the client safe
             kill(getpid(), SIGINT);
             logout();
        }
    }
    // exit the thread to allow joining with the main thread and cleanup to happen
    pthread_exit(NULL);
}

/*
    reads until a certain numbenr of bytes have been stored in buffer

    @param buffer : pointer to the buffer to write to
    @param size : the number of bytes to read

    @return the number of bytes read
*/
int get_next_line(char *buffer, int size) {
    // track the total number of bytes read
    int bytes = 0;

    // track the current character
    char c;

    // track the number of bytes read in the current iteration
    ssize_t bytes_read = 0;

    // read until a new line is encountered or the full size has been read
    while ((bytes_read = read(STDIN_FILENO, &c, 1)) == 1  && c != '\n' && bytes < size - 1) {
        // write the character into the buffer
        (buffer)[bytes] = c;
        bytes++;
    }
    // if we failed a read, then this is an invalid message
    if (bytes_read != 1) return -1;

    // null terminate always
    (buffer)[bytes] = '\0';
    return bytes;
}

int main(int argc, char *argv[]) {
    // setup sigactions (ill-advised to use signal for this project, use sigaction with default (0) flags instead)
    struct sigaction sig_action = {0};
    sig_action.sa_handler = handle_signal;
    sig_action.sa_flags = 0; // do not restart after interrupting blocking calls
    sigemptyset(&sig_action.sa_mask);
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
        fprintf(stderr, "Error: Connection unsuccessful [%s]\n", strerror(errno));
        close(settings.socket_fd);
        return -1;
    }

    // allow loops to enter their receive or sending
    connected = 1;

    // create and send login message
    message_t login_message = {0};
    login_message.message_type = LOGIN;
    memcpy(login_message.username, settings.username, 32);

    // send the login message
    // htonl converts from host to network (sending a message to the network)
    if (write_message(&login_message) != 0) {
        fprintf(stderr, "Error: Unable to login\n");
        return -1;
    }

    // let the program know that we are logged in
    logged_in = 1;

    // create and start receive messages thread
    pthread_t receive_thread;
    pthread_create(&receive_thread, NULL, receive_messages_thread, NULL);

    // write messages onto the server
    char buffer[1024] = {0};
    long unsigned int len = 0;

    // send message while connected to the server
    while (connected) {

        // read the next message to a max of 1024 bytes
        int status = get_next_line(buffer, 1024);

        // if the read was unsuccessful (interrupt, eof, etc)
        // logout and disconnect
        if (status == -1) {
            logout();
        }
        // the read was successful
        else {
            message_t message = {0};

            // set the message's username
            memcpy(message.username, settings.username, 32);

            // set the message type and current time
            message.message_type = MESSAGE_SEND;
            message.timestamp = time(NULL);

            // copy the message from the buffer
            strncpy(message.message, buffer, 1023);
            message.message[1023] = '\0'; // re-ensure the null termination

            // send the message to the server
            write_message(&message);
        }
    }

    // wait for the thread / clean up
    pthread_join(receive_thread, NULL);

    close(settings.socket_fd);
}
