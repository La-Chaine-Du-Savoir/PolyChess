#ifndef CHESS_SERVER
#define CHESS_SERVER

#include "workerManager.h"
#include "storageManager.h"
#include <stdbool.h>

typedef struct {
    WorkerManager worker_manager;
    StorageManager storage_manager;
    int socket;
    struct sockaddr_in address;
} chessServer;

bool chess_server_init(chessServer *cs, int port, char * user_storage_path);

void chess_server_free(chessServer *cs);

#endif