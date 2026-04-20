#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#define CHECK(status, msg) ({                     \
    __typeof__(status) _s = (status);             \
    if (_s == -1) {                               \
        fprintf(stderr, "[ERROR] %s:%d ", __FILE__, __LINE__); \
        perror(msg);                              \
        exit(EXIT_FAILURE);                       \
    }                                             \
    _s;                                           \
})


#define CHECK_NULL(ptr, msg) ({                   \
    __typeof__(ptr) _p = (ptr);                   \
    if (_p == NULL) {                             \
        fprintf(stderr, "[MEM ERROR] %s\n", msg); \
        exit(EXIT_FAILURE);                       \
    }                                             \
    _p;                                           \
})


#ifdef DEBUG
    #define LOG(fmt, ...) fprintf(stderr, "[DEBUG] " fmt "\n", ##__VA_ARGS__)
#else
    #define LOG(fmt, ...)
#endif


#define HANDLE_EINTR(res, syscall)                \
    do {                                          \
        res = syscall;                            \
    } while (res == -1 && errno == EINTR)


typedef struct{
    int x;
    int y;
}Vector2;




#endif