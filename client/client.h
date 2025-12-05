#include <stdbool.h>
#include <arpa/inet.h>
#include <pthread.h>

typedef struct ClientContext {
    int sock;
    bool connected;
    bool logged_in;
    bool quiet;
    char username[32];
    struct sockaddr_in server;
    pthread_t recv_thread;
} client_t;

enum CMDLine_Input {
    NONE,
    IP,
    DOMAIN,
    PORT
};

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
void print_help();

/*
    prints the missing argument error for each arg type into stderr

    @param arg_type : the type of argument specified in the error message
*/
void print_argument_error(int arg_type);



/*
    processes the arguments and parses the information into settings

    @param argc : number of arguments
    @param argv : the value of the arguments

    @return 0 if the parse was successful and the program should continue
            1 if the parse was successful and the program should end
            -1 if the parse was unsuccessful and the program should end
*/
int process_args(int argc, char *argv[]);

/*
    sets the username in settings, ensuring it is a valid one

    @return 0 if it was successful, -1 if not
*/
int get_username();

/*
    creates a socket and initializes it into settings

    @return 0 if successful, -1 if not
*/
int create_socket();

/*
    send a logout message to the server
*/
void logout();

/*
    handle interrupt and terminate signals

    @param signal : signal received
*/
void handle_signal(int signal);

