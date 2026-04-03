#ifndef MATCHMAKING_MANAGER_H
#define MATCHMAKING_MANAGER_H

#include <stdbool.h> 
#include <time.h>
#include "workerManager.h"
#include "storageManager.h"
#include "gameRegistry.h"

/**
 * @brief Définit les différents types de règles de matchmaking.
 */
typedef enum {
    POOL_OPEN,
    POOL_TOURNAMENT
} PoolType;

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
    
    List active_players_id;
    List next_round_players_id;
    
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
 * * Prépare les listes internes et crée la pool par défaut (POOL_OPEN).
 * * @param mm Pointeur vers le gestionnaire de worker (déjà innitialisé).
 * * @param gr Pointeur vers le registre de partie (déjà innitialisé).
 * @return true en cas de succès, false si l'allocation échoue.
 */
bool matchmaking_manager_init(MatchmakingManager *mm, WorkerManager *wm, GameRegistry *gr);


/**
 * @brief Crée une nouvelle pool avec des paramètres spécifiques.
 * * @param mm Pointeur vers le gestionnaire.
 * @param type Le type de pool (ex: POOL_TOURNAMENT).
 * @param max_players La capacité maximale de la pool.
 * @param delay_seconds Délai en secondes avant le lancement (0 pour démarrer uniquement quand plein, ignoré pour POOL_OPEN).
 * @return L'identifiant (ID) de la nouvelle pool, ou -1 en cas d'erreur.
 */
int matchmaking_manager_create_pool(MatchmakingManager *mm, PoolType type, int max_players, int delay_seconds);

/**
 * @brief Récupère une copie des pools actives dans un buffer fourni.
 * * @param mm Pointeur vers le gestionnaire.
 * @param out_buffer Tableau alloué par l'appelant.
 * @param max_capacity Le nombre maximum d'éléments que out_buffer peut contenir.
 * @return Le nombre de pools réellement copiées dans le buffer. Retourne -1 en cas d'erreur.
 */
int matchmaking_manager_get_pools(MatchmakingManager *mm, Pool *out_buffer, int max_capacity);


/**
 * @brief Ajoute un joueur dans une pool.
 * * Si la pool est de type POOL_OPEN et compte au moins 2 joueurs, le match
 * est automatiquement envoyé au worker et ces derniers sont retirés de la pool.
 * * @param mm Pointeur vers le gestionnaire.
 * @param user_id L'identifiant unique du joueur.
 * @param pool_id L'identifiant de la pool à rejoindre.
 * @return true si le joueur a été ajouté, false si la pool est pleine ou introuvable.
 */
bool matchmaking_manager_add_player(MatchmakingManager *mm, int user_id, int pool_id);

/**
 * @brief Enregistre la victoire d'un joueur dans le cadre d'un tournoi.
 * * Déplace le joueur de la liste 'active_players_id' vers 'next_round_players_id'.
 * * @param mm Pointeur vers le gestionnaire.
 * @param user_id L'identifiant du joueur gagnant.
 * @param pool_id L'identifiant de la pool concernée.
 * @return true en cas de succès, false en cas d'erreur (joueur ou pool introuvable).
 */
bool matchmaking_manager_add_winner(MatchmakingManager *mm, int user_id, int pool_id);


/**
 * @brief Fonction de mise à jour principale du matchmaking (tournois).
 * * Doit être appelée régulièrement par la boucle principale du serveur.
 * Vérifie l'état des tournois (lancement par timeout, gestion des rounds),
 * et génère les nouveaux matchs.
 * * @param mm Pointeur vers le gestionnaire.
 */
void matchmaking_manager_update(MatchmakingManager *mm);

#endif