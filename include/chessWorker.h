#ifndef CHESS_WORKER_H
#define CHESS_WORKER_H

#include "chessRequest.h"
#include "gameroomManager.h"


/**
 * Structure d'un worker
 * @param gameroom_manager Gestionnaire des gamerooms du worker.
 * @param server_addr Adresse du serveur.
 */
typedef struct {
    GameroomManager gameroom_manager;
    struct sockaddr_in server_addr;
    struct sockaddr_in address;
    int socket;
} chessWorker;

bool chess_worker_init(chessWorker *cw, int worker_port, const char* server_ip, int server_port);

/**
 * Attend une connexion serveur et lit la requête entrante.
 * @param cw Pointeur vers l'instance du worker.
 * @param req Pointeur vers la structure où stocker la requête lue.
 * @param addr_len Pointeur vers la longueur de la structure d'adresse.
* @return Le socket du client accepté (>= 0) en cas de succès, -1 en cas d'erreur.
 */
int chess_worker_accept_request(chessWorker *cw, chessRequest *req, socklen_t *addr_len);

/**
 * Traite une requête d'échec et génère la réponse correspondante.
 * @param cw Pointeur vers l'instance du worker.
 * @param req Pointeur constant vers la requête entrante (lecture seule).
 * @param res Pointeur vers la structure de réponse à remplir par la fonction.
 */
void chess_worker_process_request(chessWorker *cw, const chessRequest *req, chessResponse *res);

void chess_worker_free(chessWorker *cw);

#endif
