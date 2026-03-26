#ifndef GAME_ROOM_H
#define GAME_ROOM_H

#include <bits/socket.h>

#include "chessBoard.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "list.h"

/**
 * @brief Représente un salon de jeu (GameRoom) gérant une partie d'échecs, 
 * les joueurs actifs et les spectateurs.
 */
typedef struct {
    int white_player_id;                          /**< Id du joueur blanc */
    int black_player_id;                          /**< Id du joueur noir */
    List viewers;                               /**< liste contenant tous les ids des joueurs présents dans le salon (joueurs + spectateurs) */
    ChessBoard *board;                            /**< Pointeur vers l'état actuel de l'échiquier */
    int socket;                         /**< Descripteur de socket du salon */
    struct sockaddr_in *address;              /**< Pointeur vers la structure d'adresse réseau du salon */
    int player_connected_counter;    /**< compteur des joueurs connectés pour le timeout */
} GameRoom;

/**
 * @brief Initialise un salon de jeu avec ses paramètres par défaut.
 * * @param game_room Pointeur vers le salon de jeu à initialiser.
 * @param white_player_id
 * @param black
 */
void gameroom_init(GameRoom *game_room, int white_player_id, int black_player_id);

/**
 * @brief Ferme le salon de jeu, libère les ressources et envoie un signal au worker parent.
 * * @param game_room Pointeur vers le salon de jeu à terminer.
 */
void gameroom_terminate(GameRoom *game_room);

/**
 * @brief Ajoute un nouveau joueur à la liste globale du salon (en tant que spectateur par défaut).
 * * @param game_room Pointeur vers le salon de jeu.
 * * @param viewer_id Joueur à ajouter
 * @return True si l'opération a réussi, False sinon
 */
bool gameroom_add_viewer(GameRoom* game_room, int* viewer_id);

/**
 * @brief Retire un joueur de la liste du salon et libère sa place.
 * * @param game_room Pointeur vers le salon de jeu.
 * * @param viewer_id Joueur à enlever
 * @return True si l'opération a réussi, False sinon
 */
bool gameroom_remove_viewer(GameRoom* game_room, int* viewer_id);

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