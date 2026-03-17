#include "chessServer.h"

bool chess_server_init(chessServer *cs, char * user_storage_path){
    worker_manager_init(&cs->worker_manager);
    storage_manager_init(&cs->storage_manager, user_storage_path);
}

bool chess_server_free(chessServer *cs){
    worker_manager_free(&cs->worker_manager);
    storage_manager_free(&cs->storage_manager);
}