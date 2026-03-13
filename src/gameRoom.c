#include "gameRoom.h"
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <string.h>
#include "chessBoard.h"

Player *playerWhite;
Player *playerBlack;
Player *players[MAX_PLAYERS_PER_ROOM];
int players_count = 0;
ChessBoard* board = NULL;
int *gameroom_socket;
int *gameroom_port;
struct sockaddr_in *gameroom_ad;

// Initialize the socket of the gameroom and return the file descriptor if there are no errors
void gameroom_socket_init() {
    const int dS = CHECK(socket(PF_INET, SOCK_STREAM, 0), "gameroom socket creation failed");
    struct sockaddr_in ad;
    ad.sin_family = AF_INET;
    ad.sin_addr.s_addr = INADDR_ANY ;
    ad.sin_port = htons(0) ;
    CHECK(bind(dS, (struct sockaddr*)&ad, sizeof(ad)), "gameroom socket bind failed");
    socklen_t len = sizeof(ad);
    CHECK(getsockname(dS, (struct sockaddr *)&ad, &len), "gameroom getsockname failed");
    *gameroom_ad = ad;
    *gameroom_socket = dS;
}


// Initialise un salon de jeu
void gameroom_init() {
    board_init(board);
    gameroom_socket_init();
}

// Ferme le salon de jeu et envoie un signal au worker parent
void gameroom_terminate() {
    board_free(board);
}

Player** gameroom_get_next_active_player() {
    if (playerBlack == NULL) {
        return &playerBlack;
    }
    if (playerWhite == NULL) {
        return &playerWhite;
    }
    return NULL;
}

// Ajoute un joueur à la liste des joueurs du salon
void gameroom_add_player(char* player_name) {
    *players[players_count] = (Player) {
        .player_name = player_name,
        .color = COLOR_NONE
    };
    players_count++;
}



// Enlève un joueur à la liste des joueurs du salon
void gameroom_remove_player(char* player_name){
    int i = 0;
    bool found = false;
    while (i < players_count && !found ){
        if (strcmp(players[i]->player_name, player_name) == 0) {
            players[i] = players[players_count-1];
            players_count--;
            found = true;
        }
        i++;
    }
}

// Récupère un joueur par nom
Player* gameroom_get_player_by_name(char* player_name) {
    int i = 0;
    bool found = false;
    Player *player = NULL;
    while (i < players_count && !found ){
        if (strcmp(players[i]->player_name, player_name) == 0) {
            player = players[i];
            found = true;
        }
        i++;
    }
    return player;
}

// Rend un joueur actif avec une couleur définit automatiquement
void gameroom_make_player_active(char* player_name) {
    *gameroom_get_next_active_player() = gameroom_get_player_by_name(player_name);
}

// Remet un joueur actif dans la liste d'attente
void gameroom_make_player_observer(char* player_name) {
    Player* player = gameroom_get_player_by_name(player_name);
    if (player != NULL) {
        if (player->color == COLOR_WHITE) {
            playerWhite = NULL;
        }
        else if (player->color == COLOR_BLACK) {
            playerBlack = NULL;
        }
        player->color = COLOR_NONE;
    }
}

// Envoie une demande d'action au joueur courant et lance le traitement adapté
void gameroom_wait_request() {
    CHECK(listen(*gameroom_socket, 7), "gameroom socket listen failed") ;
    struct sockaddr_in aC ;
    socklen_t lg = sizeof(struct sockaddr_in) ;
    int dSC =CHECK(accept(*gameroom_socket, (struct sockaddr*) &aC,&lg), "gameroom socket accept failed");
}

// Créer une nouvelle partie d'échecs entre les deux joueurs actifs
void gameroom_init_match() {
    board_setup_classic(board);
}

// Récupère le joueur blanc
Player gameroom_get_white_player() {
    return *playerWhite;
}

// Récupère le joueur noir
Player gameroom_get_black_player() {
    return *playerBlack;
}

// Récupère le nombre de joueurs dans le salon
int gameroom_get_players_count() {
    return players_count;
}