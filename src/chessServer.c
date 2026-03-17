#include "chessServer.h"
#include "utils.h"
#include <sys/socket.h>
#include <arpa/inet.h>

bool chess_server_init(chessServer *cs, int port, char * user_storage_path){
    if (!worker_manager_init(&cs->worker_manager)){ return false; }
    if (!storage_manager_init(&cs->storage_manager, user_storage_path)){ return false; }

    cs->address.sin_family = AF_INET;
    cs->address.sin_addr.s_addr = INADDR_ANY;
    cs->address.sin_port = htons(port);

    // Opening the socket
    cs->socket = CHECK(socket(PF_INET, SOCK_STREAM, 0), "Failed to open socket");

    // Binding the socket
    CHECK(bind(cs->socket, (struct sockaddr*) &cs->address, sizeof(cs->address)), 
          "Failed to bind socket to network address");

    // Listening for connections
    CHECK(listen(cs->socket, 128), "Failed to listen on socket");

    return true;
}

void chess_server_free(chessServer *cs){
    worker_manager_free(&cs->worker_manager);
    storage_manager_free(&cs->storage_manager);

    if(cs->socket != -1){
        CHECK(close(cs->socket), "Failed to close socket");
        cs->socket = -1;
    }
}