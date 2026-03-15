#ifndef CHESS_SERVER
#define CHESS_SERVER

#include "workerManager.h"
#include "storageManager.h"

typedef struct {
    WorkerManager wm;
    StorageManager sm;
} chessServer;


#endif