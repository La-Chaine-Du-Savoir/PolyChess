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
    game_room->address = ad;
    game_room->socket = dS;
    CHECK(listen(game_room->socket, 7), "gameroom socket listen failed") ;
}

void gameroom_udp_socket_init(int *udp_socket, struct sockaddr_in *udp_address, const char *error_msg) {
    int sock = CHECK(socket(PF_INET, SOCK_DGRAM, 0), error_msg);

    struct sockaddr_in ad;
    memset(&ad, 0, sizeof(ad));
    ad.sin_family = AF_INET;
    ad.sin_addr.s_addr = INADDR_ANY;
    ad.sin_port = htons(0);

    CHECK(bind(sock, (struct sockaddr*)&ad, sizeof(ad)), "UDP bind failed");

    socklen_t len = sizeof(ad);
    CHECK(getsockname(sock, (struct sockaddr *)&ad, &len), "UDP getsockname failed");

    *udp_socket = sock;
    *udp_address = ad;
}

void gameroom_init(GameRoom *game_room, int white_player_id, int black_player_id) {
    board_setup_classic(game_room->board);
    game_room->white_player_id = white_player_id;
    game_room->black_player_id = black_player_id;
    gameroom_socket_init(game_room);

    gameroom_udp_socket_init(&game_room->chat_udp_socket, &game_room->chat_broadcast_addr, "Chat UDP socket creation failed");
    gameroom_udp_socket_init(&game_room->board_udp_socket, &game_room->board__broadcast_addr, "Board UDP socket creation failed");
}

void gameroom_terminate(GameRoom *game_room) {
    if(game_room->socket > -1){
        CHECK(close(game_room->socket), "gameroom socket closing failed");
    }   
}

bool gameroom_add_viewer(GameRoom* game_room, int* viewer_id) {
    ViewerInfo new_viewer = {0};
    new_viewer.user_id = *viewer_id;

    bool result = list_append(&game_room->viewers, &new_viewer);

    if (!result) {
        LOG("Failed to add viewer: could not append to the list");
    }
    return result;
}

bool gameroom_update_viewer(GameRoom* game_room, ViewerInfo* updated_viewer) {
    if (game_room == NULL || updated_viewer == NULL) return false;

    List *l = &game_room->viewers;
    size_t i = 0;
    bool found = false;

    while (i < l->length && !found) {
        ViewerInfo *current_viewer = (ViewerInfo *)((char *)l->tab + (i * l->element_size));

        if (current_viewer->user_id == updated_viewer->user_id) {
            *current_viewer = *updated_viewer;
            found = true;
        }

        i++;
    }

    if (!found) {
        LOG("Failed to update viewer: viewer_id %d not found", updated_viewer->user_id);
    }

    return found; // true si mis à jour, false sinon
}

bool gameroom_remove_viewer(GameRoom* game_room, int* viewer_id) {
    if (game_room == NULL || viewer_id == NULL) return false;

    List *l = &game_room->viewers;
    size_t i = 0;
    bool found = false;
    bool result = false;

    while (i < l->length && !found) {
        ViewerInfo *viewer = (ViewerInfo *)((char *)l->tab + (i * l->element_size));

        if (viewer->user_id == *viewer_id) {
            result = list_pop(l, NULL, (int)i);
            found = true;
        }
        i++;
    }

    if (!found) {
        LOG("Failed to remove viewer: viewer_id %d not found", *viewer_id);
    }

    return result;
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

static void broadcast_message(char *message)
{

}

static void handle_join_game_room(GameRoom *game_room, const joinGameRoomRequestContent *data, chessResponse *res)
{
    // Ajout à la liste de diffusion lors de la connexion initial au salon de jeu
    res->content.join_game_content.success = gameroom_add_viewer(game_room, &data->user_id);

    if (res->content.join_game_content.success)
    {
        if (data->user_id == game_room->white_player_id || data->user_id == game_room->black_player_id)
        {
            game_room->player_connected_counter ++;
        }

        res->content.join_game_content.chat_udp_port = ntohs(game_room->chat_broadcast_addr.sin_port);
        res->content.join_game_content.board_udp_port = ntohs(game_room->board__broadcast_addr.sin_port);

        LOG("Joueur %d a rejoint. Ports assignés -> TCP:%d, ChatUDP:%d, BoardUDP:%d",
            data->user_id,
            res->content.join_game_content.chat_udp_port,
            res->content.join_game_content.board_udp_port);

    }
    res->type = RES_JOIN_GAME_ROOM;
}

static void handle_abandon_game(GameRoom *game_room, const abandonGameRequestContent *data, chessResponse *res)
{

}

static void handle_move_piece(GameRoom *game_room, const movePieceRequestContent *data, chessResponse *res) {}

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
            handle_join_game_room(game_room, &req->content.join_game_content, res);
            break;
        case REQ_ABANDON_GAME:
            handle_abandon_game(game_room, &req->content.abandon_game_content, res);
            break;
        case REQ_MOVE_PIECE:
            handle_move_piece(game_room, &req->content.move_piece_content, res);
            break;
        case REQ_BAD_REQUEST:
            handle_bad_request(res);
            break;
        default:
            handle_unsuported_action(res);
            break;
    }
}
