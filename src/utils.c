#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>

ssize_t safe_read(int fd, void* buf, size_t count) {
    ssize_t n;
    size_t total = 0;
    char* ptr = buf;
    while (total < count) {
        n = read(fd, ptr + total, count - total);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;
        total += n;
    }
    return total;
}

ssize_t safe_write(int fd, const void* buf, size_t count) {
    ssize_t n;
    size_t total = 0;
    const char* ptr = buf;
    while (total < count) {
        n = write(fd, ptr + total, count - total);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;
        total += n;
    }
    return total;
}

void die(const char* msg) {
    perror(msg);
    exit(1);
} 