#include "gameRoom.h"
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "chessBoard.h"


void gameroom_socket_init(GameRoom *game_room) {
    const int dS = CHECK(socket(PF_INET, SOCK_STREAM, 0), "gameroom socket creation failed");
    struct sockaddr_in ad;
    ad.sin_family = AF_INET;
    ad.sin_addr.s_addr = INADDR_ANY ;
    ad.sin_port = htons(0) ;
    CHECK(bind(dS, (struct sockaddr*)&ad, sizeof(ad)), "gameroom socket bind failed");
    socklen_t len = sizeof(ad);
    CHECK(getsockname(dS, (struct sockaddr *)&ad, &len), "gameroom getsockname failed");
    *game_room->address = ad;
    game_room->socket = dS;
    CHECK(listen(game_room->socket, 7), "gameroom socket listen failed") ;
}


void gameroom_init(GameRoom *game_room, User white, User black) {
    board_init(game_room->board);
    game_room->viewers_count = 0;
    game_room->white_player = white;
    game_room->black_player = black;
    gameroom_socket_init(game_room);
}

void gameroom_terminate(GameRoom *game_room) {
    board_free(game_room->board);
    if(game_room->socket > -1){
        CHECK(close(game_room->socket), "gameroom socket closing failed");
    }   
}

void gameroom_add_viewer(GameRoom *game_room, User *viewer) {
    game_room->viewers[game_room->viewers_count] = viewer;
    game_room->viewers_count++;
}



void gameroom_remove_viewer(GameRoom *game_room, User *viewer){
    int i = 0;
    bool found = false;
    while (i < game_room->viewers_count && !found ){
        if (game_room->viewers[i] == viewer) {
            game_room->viewers[i] = game_room->viewers[game_room->viewers_count-1];
            game_room->viewers_count--;
            found = true;
        }
        i++;
    }
}

int gameroom_accept_request(GameRoom *game_room, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len){
    // Acceptation de la connexion
    int client_socket = accept(game_room->socket, client_addr, addr_len);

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
        req->type = REQ_BAD_REQUEST;
        req->content = (chessRequestContent){0};
    }

    return client_socket;
}

static void handle_join_game_room(GameRoom *game_room, const registerRequestContent *data, chessResponse *res) {}
static void handle_abandon_game(GameRoom *game_room, const registerRequestContent *data, chessResponse *res) {}
static void handle_move_piece(GameRoom *game_room, const registerRequestContent *data, chessResponse *res) {}

static void handle_bad_request(chessResponse *res) {
    res->type = RES_BAD_REQUEST;
}

static void handle_unsuported_action(chessResponse *res) {
    res->type = RES_UNSUPPORTED_ACTION;
}

void chess_server_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res) {
    LOG("Processing %s request", request_type_to_string(req->type));

    memset(res, 0, sizeof(chessResponse));

    switch (req->type){
        case REQ_JOIN_GAME_ROOM:
            handle_join_game_room(game_room, &req->content.login_content, res);
            break;
        case REQ_ABANDON_GAME:
            handle_abandon_game(game_room, &req->content.login_content, res);
            break;
        case REQ_MOVE_PIECE:
            handle_move_piece(game_room, &req->content.login_content, res);
            break;
        case REQ_BAD_REQUEST:
            handle_bad_request(res);
            break;
        default:
            handle_unsuported_action(res);
            break;
    }
}

int gameroom_is_full(GameRoom *game_room) {
    return game_room->viewers_count >= MAX_PLAYERS_PER_ROOM;
}