#include "chessServer.h"
#include "utils.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

bool chess_server_init(chessServer *cs, int port, char * user_storage_path){
    if (!worker_manager_init(&cs->worker_manager)){ return false; }
    if (!storage_manager_init(&cs->storage_manager, user_storage_path)){ return false; }

    cs->address.sin_family = AF_INET;
    cs->address.sin_addr.s_addr = INADDR_ANY;
    cs->address.sin_port = htons(port <= 0 ? 0 : port);

    // Opening the socket
    cs->socket = CHECK(socket(PF_INET, SOCK_STREAM, 0), "Failed to open socket");

    // Binding the socket
    CHECK(bind(cs->socket, (struct sockaddr*) &cs->address, sizeof(cs->address)), 
          "Failed to bind socket to network address");

    // If port was 0 or lower, retrieve the assigned port number
    if (port <= 0) {
        socklen_t len = sizeof(cs->address);
        if (getsockname(cs->socket, (struct sockaddr *)&cs->address, &len) == -1) {
            perror("Failed to retrieve assigned port"); 
            return false;
        }
    }

    // Listening for connections
    CHECK(listen(cs->socket, 128), "Failed to listen on socket");

    return true;
}


int chess_server_accept_request(chessServer *cs, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len){
    // Acceptation de la connexion
    int client_socket = accept(cs->socket, client_addr, addr_len);
    
    if (client_socket < 0) {
        if (errno != EINTR && errno != EBADF) {
            LOG("Error accepting client connection: %s", strerror(errno));
        }
        return -1;
    }

    // Lecture de la requête
    ssize_t bytes = recv(client_socket, req, sizeof(chessRequest), MSG_WAITALL);

    if (bytes != sizeof(chessRequest)) {
        if (bytes == 0) {
            LOG("Client disconnected before sending a complete request.");
        } else {
            LOG("Incomplete request received (%zd/%zu bytes).", bytes, sizeof(chessRequest));
        }
        close(client_socket);
        return -1;
    }

    return client_socket;
}


void chess_server_free(chessServer *cs){
    worker_manager_free(&cs->worker_manager);
    storage_manager_free(&cs->storage_manager);

    if(cs->socket != -1){
        CHECK(close(cs->socket), "Failed to close socket");
        cs->socket = -1;
    }
}