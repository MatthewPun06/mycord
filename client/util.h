#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <stdbool.h>
#include <sys/types.h>
#include "message.h"

// Read exactly n bytes from fd into buf, or return -1 on error, 0 on EOF.
ssize_t full_read(int fd, void *buf, size_t n);

// Write exactly n bytes from buf to fd. Returns bytes written or -1 on error.
ssize_t full_write(int fd, const void *buf, size_t n);

// Read one line from stdin into buf (max_len includes terminating NUL).
// Returns length of the line (without NUL) or -1 on EOF/error.
int get_line_stdin(char *buf, size_t max_len);

// Get username from the system (safe copy into dest, including NUL).
// Returns 0 on success, -1 on failure.
int get_username_safe(char dest[], size_t max_len);

// Parse a port string. Returns 0 on success and sets *out_port, -1 on failure.
int parse_port(const char *s, int *out_port);

// Make the fd nonblocking
void make_nonblocking(int fd);

#endif // UTIL_H
