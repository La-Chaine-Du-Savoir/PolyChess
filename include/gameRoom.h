#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#include "chessPiece.h"

#define MAX_PLAYERS_PER_ROOM 100

typedef struct {
    char* player_name;
    Color color;
} Player;

typedef struct {
    Player *playerWhite;
    Player *playerBlack;
    Player *players[MAX_PLAYERS_PER_ROOM];
    int players_count;
    ChessBoard* board;
    int *gameroom_socket;
    int *gameroom_port;
    struct sockaddr_in *gameroom_ad;
} GameRoom;


// Initialise un salon de jeu
void gameroom_init(GameRoom *game_room);

// Ferme le salon de jeu et envoie un signal au worker parent
void gameroom_terminate(GameRoom *game_room);

// Ajoute un joueur à la liste des joueurs du salon
void gameroom_add_player(GameRoom *game_room,char* player_name);

// Enlève un joueur à la liste des joueurs du salon
void gameroom_remove_player(GameRoom *game_room,char* player_name);

// Rend un joueur actif avec une couleur définit automatiquement
void gameroom_make_player_active(GameRoom *game_room,char* player_name);

// Remet un joueur actif dans la liste d'attente
void gameroom_make_player_observer(GameRoom *game_room,char* player_name);

// Attend une requête d'un joueur et fait l'acction approprié
void gameroom_wait_request(GameRoom *game_room);

// Créer une nouvelle partie d'échecs entre les deux joueurs actifs
void gameroom_init_match(GameRoom *game_room);

// Récupère le joueur blanc
Player gameroom_get_white_player(GameRoom *game_room);

// Récupère le joueur noir
Player gameroom_get_black_player(GameRoom *game_room);

// Récupère le nombre de joueurs dans le salon
int gameroom_get_players_count(GameRoom *game_room);

#endif