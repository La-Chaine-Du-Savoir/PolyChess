#ifndef CHESS_SERVER
#define CHESS_SERVER

#include "workerManager.h"
#include "storageManager.h"
#include <stdbool.h>

typedef struct {
    WorkerManager worker_manager;
    StorageManager storage_manager;
} chessServer;

 bool chess_server_init(chessServer *cs, char * user_storage_path);

 bool chess_server_free(chessServer *cs);

#endif