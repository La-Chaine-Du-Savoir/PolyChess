#ifndef CHESS_SERVER_H
#define CHESS_SERVER_H

#include "workerManager.h"
#include "storageManager.h"

typedef struct {
    WorkerManager worker_manager;
    List pools;
} matchmakingManager;

typedef enum {
    PENDING,
    IN_PROGRESS
} PoolStatus;

typedef struct {
    int id;
    PoolStatus status;
    User *allowed_users;
    User *waiting_users;
} Pool;


bool matchmaking_manager_init(matchmakingManager *mm);


int matchmaking_manager_create_pool(matchmakingManager *mm);


bool matchmaking_manager_list_pools();


#endif