#include "gameRoom.h"

#include "chessBoard.h"

Player playerWhite;
Player playerBlack;
Player players[MAX_PLAYERS_PER_ROOM];
int players_count = 0;
ChessBoard* board = NULL;
// Initialise un salon de jeu
void gameroom_init() {
    board_init(board);
}

// Ferme le salon de jeu et envoie un signal au worker parent
void gameroom_terminate() {
    board_free(board);
}

// Ajoute un joueur à la liste des joueurs du salon
void gameroom_add_player(Player player) {
    player.color = COLOR_NONE;
    players[players_count] = player;
}

// Enlève un joueur à la liste des joueurs du salon
void gameroom_remove_player(char* player_name){
    int i = 0;
    bool found = false;
    while (i < players_count && !found ){
        if (players[i].player_name == player_name) {
            players[i] = players[players_count-1];
            players_count--;
            found = true;
        }
        i++;
    }
}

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