#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <stdio.h>
#include <stdbool.h>
#include <time.h>
#include <pthread.h>

typedef struct {
    int id;
    char username[30];
    char password[50];
    int wins;
    int losses;
    int draws;
    float ratio;
} User;

typedef struct {
    char *users_file_path;
    pthread_mutex_t mutex;
} StorageManager;

bool storage_manager_init(StorageManager *sm, const char* users_file_path);

bool storage_manager_create_user(StorageManager *sm, const char* username, const char* password, User* out);

bool storage_manager_update_user(StorageManager *sm, const User* user);

bool storage_manager_get_user_by_id(StorageManager *sm, int id, User* out);

bool storage_manager_get_user_by_pseudo(StorageManager *sm, const char* pseudo, User* out);

bool storage_manager_free(StorageManager *sm);

#endif 