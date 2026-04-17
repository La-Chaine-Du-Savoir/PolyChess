#ifndef GAMEROOM_MANAGER_H
#define GAMEROOM_MANAGER_H

#include "list.h"
#include <stdbool.h>
#include <netinet/in.h>

#include "gameRoom.h"


/**
 * @struct GameRoomInfo
 * @brief Représente une partie en cours du point de vue du worker.
 */
typedef struct {
    int game_room_id;
    pid_t pid;
} GameRoomInfo;


/**
 * @struct GameroomManager
 * @brief Gère une liste de gamerooms associés à un gameroom.
 */
typedef struct {
    List gameroom_list;    // Tableau dynamique des gamerooms
    pthread_mutex_t mutex; // Mutex permettant le multithreading
} GameroomManager;

/**
 * @brief Initialise les ressources du manager de gamerooms.
 * @param gm Pointeur vers le manager à initialiser.
 * @return true si l'opération a réussi et false sinon.
 * @note La liste interne est initialisée avec une capacité par défaut.
 */
bool gameroom_manager_init(GameroomManager *gm);

/**
 * @brief Ajoute un nouveau gameroom à la liste.
 * @param gm Pointeur vers le manager.
 * @param room Pointeur vers la gameroom (ids)
 * @return true si l'opération a réussi et false sinon.
 * @note L'adresse est copiée physiquement dans le manager.
 */
bool gameroom_manager_add_gameroom(GameroomManager *gm, GameRoomInfo *room);

/**
 * @brief Retire un gameroom spécifique de la liste.
 * @param gm Pointeur vers le manager.
 * @param pid Pid de la gameroom à supprimer.
 * @return true si l'opération a réussi et false sinon.
 * @note Si le gameroom retiré était avant ou sur le schedulerIndex, celui-ci est ajusté.
 */
bool gameroom_manager_remove(GameroomManager *gm, int pid);

/**
 * @brief Retourne le nombre actuel de gamerooms enregistrés.
 * @param gm Pointeur vers le manager.
 * @return Le nombre de gamerooms actifs.
 */
int gameroom_manager_count(GameroomManager *gm);

/**
 * @brief Libère toute la mémoire allouée par le manager (liste et contenu).
 * @param gm Pointeur vers le manager à détruire.
 */
void gameroom_manager_free(GameroomManager *gm);

#endif 
