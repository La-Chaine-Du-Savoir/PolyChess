#ifndef CHESS_WORKER_H
#define CHESS_WORKER_H

#include <netinet/in.h>
#include "chessRequest.h"
#include "chessResponse.h"
#include "gameroomManager.h"

/**
 * @struct chessWorker
 * @brief Structure représentant un worker supervisant plusieurs salons de jeu.
 */
typedef struct {
    GameroomManager gameroom_manager; /**< Gestionnaire des processus fils (GameRooms) */
    struct sockaddr_in server_addr;    /**< Adresse réseau du serveur principal (pour la déclaration) */
    struct sockaddr_in address;        /**< Adresse réseau locale sur laquelle le worker écoute */
    int socket;                        /**< Socket d'écoute du worker pour recevoir les ordres du serveur */

    int game_report_pipe[2]; /**< [0] Lecture pour le thread IPC, [1] Écriture pour les GameRooms */
} chessWorker;

/**
 * @brief Initialise le worker, crée la socket d'écoute et lance le thread de nettoyage (Reaper).
 * @param cw Pointeur vers l'instance du worker.
 * @param worker_port Port souhaité pour le worker (0 pour une attribution automatique).
 * @param server_ip IP du serveur principal.
 * @param server_port Port du serveur principal.
 * @return true en cas de succès, false sinon.
 */
bool chess_worker_init(chessWorker *cw, int worker_port, const char* server_ip, int server_port);

/**
 * @brief Établit une connexion éphémère au serveur principal, envoie une requête et lit la réponse.
 * @param cw Pointeur vers le Worker (contenant l'adresse du serveur).
 * @param req Pointeur vers la requête prête à être envoyée.
 * @param res Pointeur vers la structure où stocker la réponse du serveur.
 * @return true si l'échange réseau a réussi de bout en bout, false sinon.
 */
bool chess_worker_send_to_server(chessWorker *cw, const chessRequest *req, chessResponse *res);

/**
 * @brief Envoie une requête de déclaration au serveur principal pour se faire enregistrer.
 * @param cw Pointeur vers l'instance du worker.
 * @return true si le serveur a accepté le worker, false sinon.
 */
bool chess_worker_declare_to_server(chessWorker *cw);

/**
 * @brief Attend une connexion entrante (du serveur principal) et lit la requête associée.
 * @param cw Pointeur vers l'instance du worker.
 * @param req Pointeur vers la structure où stocker la requête lue.
 * @param addr_len Pointeur vers la longueur de la structure d'adresse du client.
 * @return Le socket du client accepté (>= 0) en cas de succès, -1 en cas d'erreur.
 */
int chess_worker_accept_request(chessWorker *cw, chessRequest *req, socklen_t *addr_len);

/**
 * @brief Analyse la requête reçue et déclenche l'action appropriée (ex: création de salon via fork/exec).
 * @param cw Pointeur vers l'instance du worker.
 * @param req Requête entrante.
 * @param res Réponse à remplir.
 */
void chess_worker_process_request(chessWorker *cw, const chessRequest *req, chessResponse *res);

/**
 * @brief Libère les ressources du worker et ferme la socket d'écoute.
 * @param cw Pointeur vers l'instance du worker.
 */
void chess_worker_free(chessWorker *cw);

#endif