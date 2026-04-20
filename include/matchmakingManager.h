#ifndef MATCHMAKING_MANAGER_H
#define MATCHMAKING_MANAGER_H

#include <stdbool.h> 
#include <time.h>
#include <pthread.h>
#include "poolType.h"
#include "workerManager.h"
#include "storageManager.h"
#include "gameRegistry.h"

/**
 * @brief Structure regroupant les informations d'un joueur dans une pool.
 */
typedef struct {
    int id;
    char username[30];
} PlayerInfo;

/**
 * @brief État actuel du cycle de vie d'une pool.
 */
typedef enum {
    PENDING,
    IN_PROGRESS,
    FINISHED
} PoolStatus;

/**
 * @brief Structure représentant un groupe de joueurs (file d'attente ou tournoi).
 */
typedef struct {
    int id;
    PoolStatus status;
    PoolType type;
    int max_players;
    
    List active_players;
    List next_round_players;
    
    int matches_pending;
    time_t start_time;
    pthread_mutex_t mutex;
} Pool;

/**
 * @brief Gestionnaire central du matchmaking orchestrant toutes les pools.
 */
typedef struct {
    WorkerManager *worker_manager;
    GameRegistry *game_registry;
    List pools;
    int default_pool_id;
    int next_pool_id;
    pthread_mutex_t mutex_next_id;
    pthread_mutex_t mutex_pools;
} MatchmakingManager;

/**
 * @brief Initialise le gestionnaire de matchmaking.
 * @param mm Pointeur vers le gestionnaire.
 * @param wm Pointeur vers le gestionnaire de worker.
 * @param gr Pointeur vers le registre de partie.
 * @return true en cas de succès.
 */
bool matchmaking_manager_init(MatchmakingManager *mm, WorkerManager *wm, GameRegistry *gr);

/**
 * @brief Crée une nouvelle pool.
 * @return L'ID de la pool ou -1.
 */
int matchmaking_manager_create_pool(MatchmakingManager *mm, PoolType type, int max_players, int delay_seconds);

/**
 * @brief Récupère une copie des pools actives.
 */
int matchmaking_manager_get_pools(MatchmakingManager *mm, Pool *out_buffer, int max_capacity);

/**
 * @brief Ajoute un joueur dans une pool avec son nom d'utilisateur.
 * * Si la pool est de type POOL_OPEN et compte au moins 2 joueurs, le match
 * est automatiquement créé.
 * * @param mm Pointeur vers le gestionnaire.
 * @param player Les informations du joueur (ID et username).
 * @param pool_id L'identifiant de la pool à rejoindre.
 * @return true si le joueur a été ajouté.
 */
bool matchmaking_manager_add_player(MatchmakingManager *mm, PlayerInfo player, int pool_id);

/**
 * @brief Enregistre la victoire d'un joueur dans le cadre d'un tournoi.
 * * Déplace la structure PlayerInfo correspondante de 'active_players' vers 'next_round_players'.
 * * @param mm Pointeur vers le gestionnaire.
 * @param user_id L'identifiant du joueur gagnant.
 * @param pool_id L'identifiant de la pool concernée.
 * @return true en cas de succès.
 */
bool matchmaking_manager_add_winner(MatchmakingManager *mm, int user_id, int pool_id);

/**
 * @brief Retire un joueur de toutes les pools actives s'il est présent.
 * @param mm Pointeur vers le gestionnaire.
 * @param user_id L'identifiant du joueur à retirer.
 * @return true si un joueur a été retiré.
 */
bool matchmaking_manager_remove_player(MatchmakingManager *mm, int user_id);

/**
 * @brief Fonction de mise à jour principale du matchmaking.
 */
void matchmaking_manager_update(MatchmakingManager *mm);

#endif