#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#include <bits/socket.h>

#include "chessBoard.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "storageManager.h"

#define MAX_PLAYERS_PER_ROOM 100

/**
 * @brief Représente un salon de jeu (GameRoom) gérant une partie d'échecs, 
 * les joueurs actifs et les spectateurs.
 */
typedef struct {
    User white_player;                          /**< Pointeur vers le joueur incarnant les Blancs (NULL si aucun) */
    User black_player;                          /**< Pointeur vers le joueur incarnant les Noirs (NULL si aucun) */
    User *viewers[MAX_PLAYERS_PER_ROOM];        /**< Tableau contenant tous les joueurs présents dans le salon (joueurs + spectateurs) */
    int viewers_count;                            /**< Nombre actuel de joueurs connectés dans le salon */
    ChessBoard *board;                            /**< Pointeur vers l'état actuel de l'échiquier */
    int *socket;                         /**< Pointeur vers le descripteur de socket du salon */
    struct sockaddr_in *address;              /**< Pointeur vers la structure d'adresse réseau du salon */
} GameRoom;

/**
 * @brief Initialise un salon de jeu avec ses paramètres par défaut.
 * * @param game_room Pointeur vers le salon de jeu à initialiser.
 * @param white
 * @param black
 */
void gameroom_init(GameRoom *game_room, User white, User black);

/**
 * @brief Ferme le salon de jeu, libère les ressources et envoie un signal au worker parent.
 * * @param game_room Pointeur vers le salon de jeu à terminer.
 */
void gameroom_terminate(GameRoom *game_room);

/**
 * @brief Ajoute un nouveau joueur à la liste globale du salon (en tant que spectateur par défaut).
* @param game_room Pointeur vers le salon de jeu.
 * * @param viewer Joueur à ajouter
 */
void gameroom_add_viewer(GameRoom *game_room, User *viewer);

/**
 * @brief Retire un joueur de la liste du salon et libère sa place.
 * * @param game_room Pointeur vers le salon de jeu.
 * * @param viewer Joueur à enlever
 */
void gameroom_remove_viewer(GameRoom *game_room, User *viewer);

/**
 * @brief Attend une connexion client et lit la requête entrante.
 * * @param game_room Pointeur vers l'instance de salon de jeu.
 * @param req Pointeur vers la structure où stocker la requête lue.
 * @param client_addr Pointeur vers la structure contenant les informations sur l'adresse du client.
 * @param addr_len Pointeur vers la longueur de la structure d'adresse.
 * @return Le socket du client accepté (>= 0) en cas de succès, -1 en cas d'erreur.
 */
int gameroom_accept_request(GameRoom *game_room, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len);

/**
 * Traite une requête d'échecs et génère la réponse correspondante au niveau du salon de jeu.
 * @param game_room Pointeur vers l'instance de salon de jeu.
 * @param req Pointeur constant vers la requête entrante (lecture seule).
 * @param res Pointeur vers la structure de réponse à remplir par la fonction.
 */
void chess_server_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res);

/**
 * @brief Vérifie si le salon a atteint sa capacité maximale.
 * @return 1 (vrai) si plein, 0 (faux) sinon.
 */
int gameroom_is_full(GameRoom *game_room);


#endif