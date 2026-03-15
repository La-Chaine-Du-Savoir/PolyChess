#include "chessServer.h"

bool chess_server_init(chessServer *cs, char * user_storage_path){
    worker_manager_init(&cs->wm);
    storage_manager_init(&cs->sm, user_storage_path);
}

bool chess_server_free(chessServer *cs){
    worker_manager_free(&cs->wm);
    storage_manager_free(&cs->sm);
}