#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#define CHECK(status, msg)                        \
    do {                                          \
        if ((status) == -1) {                     \
            fprintf(stderr, "[ERROR] %s:%d ", __FILE__, __LINE__); \
            perror(msg);                          \
            exit(EXIT_FAILURE);                   \
        }                                         \
    } while (0)


#define CHECK_NULL(ptr, msg)                      \
    do {                                          \
        if ((ptr) == NULL) {                      \
            fprintf(stderr, "[MEM ERROR] %s\n", msg); \
            exit(EXIT_FAILURE);                   \
        }                                         \
    } while (0)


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