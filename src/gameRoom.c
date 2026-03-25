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
    *game_room->socket = dS;
    CHECK(listen(*game_room->socket, 7), "gameroom socket listen failed") ;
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
    if(*game_room->socket > -1){
        CHECK(close(*game_room->socket), "gameroom socket closing failed");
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
    struct sockaddr_in aC ;
    socklen_t lg = sizeof(struct sockaddr_in) ;
    int dSC =CHECK(accept(*game_room->socket, (struct sockaddr*) &aC,&lg), "gameroom socket accept failed");
}

void chess_server_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res) {

}

int gameroom_is_full(GameRoom *game_room) {
    return game_room->viewers_count >= MAX_PLAYERS_PER_ROOM;
}