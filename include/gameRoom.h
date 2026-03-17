#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#include "chessPiece.h"

#define MAX_PLAYERS_PER_ROOM 100

typedef struct {
    char* player_name;
    Color color;
} Player;

/**
 * @brief Représente un salon de jeu (GameRoom) gérant une partie d'échecs, 
 * les joueurs actifs et les spectateurs.
 */
typedef struct {
    Player *playerWhite;                          /**< Pointeur vers le joueur incarnant les Blancs (NULL si aucun) */
    Player *playerBlack;                          /**< Pointeur vers le joueur incarnant les Noirs (NULL si aucun) */
    Player *players[MAX_PLAYERS_PER_ROOM];        /**< Tableau contenant tous les joueurs présents dans le salon (joueurs + spectateurs) */
    int players_count;                            /**< Nombre actuel de joueurs connectés dans le salon */
    ChessBoard *board;                            /**< Pointeur vers l'état actuel de l'échiquier */
    int *gameroom_socket;                         /**< Pointeur vers le descripteur de socket du salon */
    int *gameroom_port;                           /**< Pointeur vers le port réseau utilisé par le salon */
    struct sockaddr_in *gameroom_ad;              /**< Pointeur vers la structure d'adresse réseau du salon */
} GameRoom;

/**
 * @brief Initialise un salon de jeu avec ses paramètres par défaut.
 * * @param game_room Pointeur vers le salon de jeu à initialiser.
 */
void gameroom_init(GameRoom *game_room);

/**
 * @brief Ferme le salon de jeu, libère les ressources et envoie un signal au worker parent.
 * * @param game_room Pointeur vers le salon de jeu à terminer.
 */
void gameroom_terminate(GameRoom *game_room);

/**
 * @brief Ajoute un nouveau joueur à la liste globale du salon (en tant que spectateur par défaut).
 * * @param game_room Pointeur vers le salon de jeu.
 * @param player_name Chaîne de caractères représentant le nom du joueur à ajouter.
 */
void gameroom_add_player(GameRoom *game_room, char *player_name);

/**
 * @brief Retire un joueur de la liste du salon et libère sa place.
 * * @param game_room Pointeur vers le salon de jeu.
 * @param player_name Chaîne de caractères représentant le nom du joueur à retirer.
 */
void gameroom_remove_player(GameRoom *game_room, char *player_name);

/**
 * @brief Assigne le statut de joueur actif à un participant et lui attribue 
 * automatiquement une couleur (Blanc ou Noir) si une place est disponible.
 * * @param game_room Pointeur vers le salon de jeu.
 * @param player_name Chaîne de caractères représentant le nom du joueur.
 */
void gameroom_make_player_active(GameRoom *game_room, char *player_name);

/**
 * @brief Retire un joueur actif de sa place (Blanc ou Noir) et le replace 
 * dans la liste d'attente en tant que spectateur.
 * * @param game_room Pointeur vers le salon de jeu.
 * @param player_name Chaîne de caractères représentant le nom du joueur.
 */
void gameroom_make_player_observer(GameRoom *game_room, char *player_name);

/**
 * @brief Met le salon en attente d'une requête réseau provenant d'un joueur 
 * et exécute l'action appropriée (déplacement, chat, abandon, etc.).
 * * @param game_room Pointeur vers le salon de jeu.
 */
void gameroom_wait_request(GameRoom *game_room);

/**
 * @brief Démarre une nouvelle partie d'échecs. Nécessite que les joueurs 
 * Blanc et Noir soient tous deux définis et prêts.
 * * @param game_room Pointeur vers le salon de jeu.
 */
void gameroom_init_match(GameRoom *game_room);

/**
 * @brief Récupère le joueur incarnant les pièces blanches.
 * * @param game_room Pointeur vers le salon de jeu.
 * @return Player La structure du joueur blanc.
 */
Player gameroom_get_white_player(GameRoom *game_room);

/**
 * @brief Récupère le joueur incarnant les pièces noires.
 * * @param game_room Pointeur vers le salon de jeu.
 * @return Player La structure du joueur noir.
 */
Player gameroom_get_black_player(GameRoom *game_room);

/**
 * @brief Récupère le nombre total de joueurs (actifs et spectateurs) actuellement dans le salon.
 * * @param game_room Pointeur vers le salon de jeu.
 * @return int Le nombre de joueurs connectés.
 */
int gameroom_get_players_count(GameRoom *game_room);

/**
 * @brief Vérifie si le salon a atteint sa capacité maximale.
 * @return 1 (vrai) si plein, 0 (faux) sinon.
 */
int gameroom_is_full(GameRoom *game_room);

/**
 * @brief Vérifie si une partie est actuellement en cours dans le salon.
 */
int gameroom_is_match_running(GameRoom *game_room);

#endif