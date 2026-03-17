#include "gameRoom.h"
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <string.h>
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


void gameroom_init(GameRoom *game_room) {
    board_init(game_room->board);
    game_room->players_count = 0;
    gameroom_socket_init(game_room);
}

void gameroom_terminate(GameRoom *game_room) {
    board_free(game_room->board);
    if(game_room->socket > -1){
        CHECK(close(game_room->socket), "gameroom socket closing failed");
    }   
}

Player** gameroom_get_next_active_player(GameRoom *game_room) {
    if (game_room->playerBlack == NULL) {
        return &game_room->playerBlack;
    }
    if (game_room->playerWhite == NULL) {
        return &game_room->playerWhite;
    }
    return NULL;
}

void gameroom_add_player(GameRoom *game_room,char* player_name) {
    *game_room->players[game_room->players_count] = (Player) {
        .player_name = player_name,
        .color = COLOR_NONE
    };
    game_room->players_count++;
}



void gameroom_remove_player(GameRoom *game_room,char* player_name){
    int i = 0;
    bool found = false;
    while (i < game_room->players_count && !found ){
        if (strcmp(game_room->players[i]->player_name, player_name) == 0) {
            game_room->players[i] = game_room->players[game_room->players_count-1];
            game_room->players_count--;
            found = true;
        }
        i++;
    }
}

Player* gameroom_get_player_by_name(GameRoom *game_room,char* player_name) {
    int i = 0;
    bool found = false;
    Player *player = NULL;
    while (i < game_room->players_count && !found ){
        if (strcmp(game_room->players[i]->player_name, player_name) == 0) {
            player = game_room->players[i];    const int dS = CHECK(socket(PF_INET, SOCK_STREAM, 0), "gameroom socket creation failed");

            found = true;
        }
        i++;
    }
    return player;
}

void gameroom_make_player_active(GameRoom *game_room,char* player_name) {
    *gameroom_get_next_active_player(game_room) = gameroom_get_player_by_name(game_room, player_name);
}

void gameroom_make_player_observer(GameRoom *game_room,char* player_name) {
    Player* player = gameroom_get_player_by_name(game_room,player_name);
    if (player != NULL) {
        if (player->color == COLOR_WHITE) {
            game_room->playerWhite = NULL;
        }
        else if (player->color == COLOR_BLACK) {
            game_room->playerBlack = NULL;
        }
        player->color = COLOR_NONE;
    }
}

void gameroom_wait_request(GameRoom *game_room) {
    struct sockaddr_in aC ;
    socklen_t lg = sizeof(struct sockaddr_in) ;
    int dSC =CHECK(accept(*game_room->socket, (struct sockaddr*) &aC,&lg), "gameroom socket accept failed");
}

void gameroom_init_match(GameRoom *game_room) {
    board_setup_classic(game_room->board);
}

Player gameroom_get_white_player(GameRoom *game_room) {
    return *game_room->playerWhite;
}

Player gameroom_get_black_player(GameRoom *game_room) {
    return *game_room->playerBlack;
}

int gameroom_get_players_count(GameRoom *game_room) {
    return game_room->players_count;
}

int gameroom_is_full(GameRoom *game_room) {
    return game_room->players_count >= MAX_PLAYERS_PER_ROOM;
}

int gameroom_is_match_running(GameRoom *game_room){

}