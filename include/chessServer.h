#ifndef CHESS_SERVER_H
#define CHESS_SERVER_H

#include "workerManager.h"
#include "storageManager.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "gameRegistry.h"
#include "matchmakingManager.h"
#include <stdbool.h>

typedef struct {
    WorkerManager worker_manager;
    StorageManager storage_manager;
    GameRegistry game_registry;
    MatchmakingManager matchmaking_manager;
    int socket;
    struct sockaddr_in address;
} chessServer;

bool chess_server_init(chessServer *cs, int port, char * user_storage_path, char * history_storage_path);

/**
 * Attend une connexion client et lit la requête entrante.
 * @param cs Pointeur vers l'instance du serveur.
 * @param req Pointeur vers la structure où stocker la requête lue.
 * @param client_addr Pointeur vers la structure contenant les informations sur l'adresse du client.
 * @param addr_len Pointeur vers la longueur de la structure d'adresse.
 * @return Le socket du client accepté (>= 0) en cas de succès, -1 en cas d'erreur.
 */
int chess_server_accept_request(chessServer *cs, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len);

/**
 * Traite une requête d'échecs et génère la réponse correspondante.
 * @param cs Pointeur vers l'instance du serveur (pour accéder au stockage, workers, etc.).
 * @param req Pointeur constant vers la requête entrante (lecture seule).
 * @param res Pointeur vers la structure de réponse à remplir par la fonction.
 */
void chess_server_process_request(chessServer *cs, struct sockaddr_storage *client_addr, const chessRequest *req, chessResponse *res);

void chess_server_free(chessServer *cs);

#endif