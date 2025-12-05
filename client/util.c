#include "util.h"
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <pwd.h>
#include <fcntl.h>

ssize_t full_read(int fd, void *buf, size_t n) {
    size_t total = 0;
    char *p = buf;
    while (total < n) {
        ssize_t r = read(fd, p + total, n - total);
        if (r < 0) {
            return -1;
        }
        if (r == 0) return 0; // EOF
        total += (size_t)r;
    }
    return (ssize_t)total;
}

ssize_t full_write(int fd, const void *buf, size_t n) {
    size_t total = 0;
    const char *p = buf;
    while (total < n) {
        ssize_t w = write(fd, p + total, n - total);
        if (w < 0) {
            return -1;
        }
        if (w == 0) break; // shouldn't happen for blocking sockets
        total += (size_t)w;
    }
    return (ssize_t)total;
}

int get_line_stdin(char *buf, size_t max_len) {
    if (max_len == 0) return -1;
    size_t idx = 0;
    char c;

    while (idx < max_len - 1) {
        ssize_t r = read(STDIN_FILENO, &c, 1);
        if (r == 0) { // EOF
            if (idx == 0) return -1;
            break;
        }
        if (r < 0) {
            return -1;
        }
        if (c == '\n') break;
        buf[idx++] = c;
    }
    buf[idx] = '\0';
    return (int)idx;
}

int get_username_safe(char dest[], size_t max_len) {
    if (!dest || max_len == 0) return -1;

    // Try getenv("USER") first, then getpwuid
    const char *env_user = getenv("USER");
    if (env_user && env_user[0] != '\0') {
        size_t n = strnlen(env_user, max_len);
        if (n >= max_len) return -1;
        for (size_t i = 0; i < n; ++i) if (!isprint((unsigned char)env_user[i])) return -1;
        strncpy(dest, env_user, max_len);
        dest[max_len - 1] = '\0';
        return 0;
    }

    struct passwd *pw = getpwuid(geteuid());
    if (pw && pw->pw_name) {
        size_t n = strnlen(pw->pw_name, max_len);
        if (n >= max_len) return -1;
        for (size_t i = 0; i < n; ++i) if (!isprint((unsigned char)pw->pw_name[i])) return -1;
        strncpy(dest, pw->pw_name, max_len);
        dest[max_len - 1] = '\0';
        return 0;
    }

    return -1;
}

int parse_port(const char *s, int *out_port) {
    if (!s || !out_port) return -1;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0') return -1;
    if (v <= 0 || v > 65535) return -1;
    *out_port = (int)v;
    return 0;
}
