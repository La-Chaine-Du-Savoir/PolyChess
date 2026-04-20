#ifndef WORKER_MANAGER_H
#define WORKER_MANAGER_H

#include "list.h"
#include <netinet/in.h>
#include <stdbool.h>
#include <pthread.h>
#include "gameRegistry.h"

/**
 * @struct WorkerManager
 * @brief Gère une liste de workers distants et leur assignation.
 */
typedef struct {
    List worker_list;    // Tableau dynamique des adresses de workers
    int schedulerIndex;    // Index du prochain worker à solliciter
    int socket_fd;         // Socket TCP de communication avec les workers
    pthread_mutex_t mutex; // Mutex permettant le multithreading
} WorkerManager;

/**
 * @brief Initialise les ressources du manager de workers.
 * @param wm Pointeur vers le manager à initialiser.
 * @return true si l'opération a réussi et false sinon.
 * @note La liste interne est initialisée avec une capacité par défaut.
 */
bool worker_manager_init(WorkerManager *wm);

/**
 * @brief Ajoute un nouveau worker à la liste.
 * @param wm Pointeur vers le manager.
 * @param worker_addr Pointeur vers l'adresse du worker à copier.
 * @return true si l'opération a réussi et false sinon.
 * @note L'adresse est copiée physiquement dans le manager.
 */
bool worker_manager_add(WorkerManager *wm, struct sockaddr_storage *worker_addr);

/**
 * @brief Retire un worker spécifique de la liste.
 * @param wm Pointeur vers le manager.
 * @param index Indice du worker à supprimer.
 * @return true si l'opération a réussi et false sinon.
 * @note Si le worker retiré était avant ou sur le schedulerIndex, celui-ci est ajusté.
 */
bool worker_manager_remove(WorkerManager *wm, unsigned int index);

/**
 * @brief Sélectionne le prochain worker selon l'algorithme Round-Robin.
 * @param wm Pointeur vers le manager.
 * @param out_worker Pointeur vers la structure qui recevra l'adresse sélectionnée.
 * @return true si l'opération a réussi, false si aucun worker n'est disponible.
 * @note Cette fonction incrémente l'index interne de sélection (boucle automatique).
 */
bool worker_manager_schedule_next(WorkerManager *wm, struct sockaddr_storage *out_worker);

/**
 * @brief Retourne le nombre actuel de workers enregistrés.
 * @param wm Pointeur vers le manager.
 * @return Le nombre de workers actifs.
 */
int worker_manager_count(WorkerManager *wm);

/**
 * @brief Récupère un worker à une position spécifique sans incrémenter le scheduler.
 * @param wm Pointeur vers le manager.
 * @param index L'indice dans la liste.
 * @param out_worker Pointeur pour recevoir l'adresse.
 * @return true si l'index est valide, false sinon.
 */
bool worker_manager_get(WorkerManager *wm, int index, struct sockaddr_storage *out_worker);

/**
 * @brief Libère toute la mémoire allouée par le manager (liste et contenu).
 * @param wm Pointeur vers le manager à détruire.
 */
void worker_manager_free(WorkerManager *wm);


bool worker_manager_start_game(WorkerManager *wm, Game *game);

/**
 * @brief Assigne un worker disponible et prépare le lancement d'une partie.
 *
 * Sélectionne un worker selon la stratégie round-robin et retourne son
 * adresse via `out_worker`. La fonction renvoie true lorsque l'assignation
 * est réussie et faux sinon.
 *
 * @param wm Pointeur vers le manager de workers.
 * @param white_id Identifiant du joueur blanc.
 * @param white_username Pseudo du joueur blanc
 * @param black_id Identifiant du joueur noir.
 * @param black_username Pseudo du joueur noir
 * @param out_worker Pointeur vers structure qui recevra l'adresse du worker
 *                   assigné (écriture par la fonction).
 * @return true si un worker a été trouvé et assigné, false sinon.
 */
bool worker_manager_launch_game(WorkerManager *wm, int white_id, const char white_username[30], int black_id, const char black_username[30], struct sockaddr_storage *out_worker);

#endif