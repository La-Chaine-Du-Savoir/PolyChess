#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#include "chessPiece.h"

#define MAX_PLAYERS_PER_ROOM 100

typedef struct {
    char* player_name;
    Color color;
} Player;

// Initialise un salon de jeu
void gameroom_init();

// Ferme le salon de jeu et envoie un signal au worker parent
void gameroom_terminate();

// Ajoute un joueur à la liste des joueurs du salon
void gameroom_add_player(Player player);

// Enlève un joueur à la liste des joueurs du salon
void gameroom_remove_player(char* player_name);

// Rend un joueur actif avec une couleur définit automatiquement
void gameroom_make_player_active(Player player);

// Remet un joueur actif dans la liste d'attente
void gameroom_make_player_observer(Player player);

// Envoie une demande d'action au joueur courant et lance le traitement adapté
void gameroom_ask_current_player_action();

// Créer une nouvelle partie d'échecs entre les deux joueurs actifs
void gameroom_init_match();

// Récupère le joueur blanc
Player gameroom_get_white_player();

// Récupère le joueur noir
Player gameroom_get_black_player();

// Récupère un joueur par nom
Player gameroom_get_player_by_name(char* player_name);

// Récupère le nombre de joueurs dans le salon
int gameroom_get_players_count();

#endif