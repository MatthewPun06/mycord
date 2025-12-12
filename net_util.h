#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <unistd.h>
#include <errno.h>
#include <stddef.h>

static inline ssize_t read_full(int fd, void *buf, size_t size) {
    size_t total = 0;
    while (total < size) {
        ssize_t n = read(fd, (char*)buf + total, size - total);
        if (n == 0) {
            // EOF or connection closed
            return 0;
        }
        if (n < 0) {
            if (errno == EINTR) continue;  // retry
            return -1;
        }
        total += n;
    }
    return total;
}

static inline ssize_t write_full(int fd, const void *buf, size_t size) {
    size_t total = 0;
    while (total < size) {
        ssize_t n = write(fd, (char*)buf + total, size - total);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return -1;
        }
        total += n;
    }
    return total;
}

#endif
