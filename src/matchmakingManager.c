#include "matchmakingManager.h"
#include "list.h"
#include "utils.h"
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

bool matchmaking_manager_init(MatchmakingManager *mm, WorkerManager *wm, GameRegistry *gr){
    srand(time(NULL));
    mm->worker_manager = wm;
    mm->game_registry = gr;
    
    if (!list_init(&mm->pools, sizeof(Pool))) {
        return false;
    }
    
    mm->next_pool_id = 1;

    if (pthread_mutex_init(&mm->mutex_next_id, NULL) != 0) {
        LOG("error: failed to initialize mutex_next_id");
        list_free(&mm->pools);
        return false;
    }

    if (pthread_mutex_init(&mm->mutex_pools, NULL) != 0) {
        LOG("error: failed to initialize mutex_pools");
        list_free(&mm->pools);
        pthread_mutex_destroy(&mm->mutex_next_id);
        return false;
    }
    
    mm->default_pool_id = matchmaking_manager_create_pool(mm, POOL_OPEN, 1024, 0);
    
    if (mm->default_pool_id == -1) {
        list_free(&mm->pools);
        pthread_mutex_destroy(&mm->mutex_pools);
        pthread_mutex_destroy(&mm->mutex_next_id);
        return false;
    }

    return true;
}

int matchmaking_manager_create_pool(MatchmakingManager *mm, PoolType type, int max_players, int delay_seconds){
    
    pthread_mutex_lock(&mm->mutex_next_id);
    int new_id = mm->next_pool_id++;
    pthread_mutex_unlock(&mm->mutex_next_id);

    Pool new_pool = {
        .id = new_id,
        .type = type,
        .max_players = max_players, 
        .matches_pending = 0,
        .status = PENDING
    };

    if (delay_seconds > 0) {
        new_pool.start_time = time(NULL) + delay_seconds;
    } else {
        new_pool.start_time = 0; 
    }
    
    pthread_mutex_lock(&mm->mutex_pools);
    
    if (!list_append(&mm->pools, &new_pool)) {
        pthread_mutex_unlock(&mm->mutex_pools);
        return -1;
    }

    Pool *real_pool = (Pool *)list_get_pointer(&mm->pools, mm->pools.length - 1);

    if (pthread_mutex_init(&real_pool->mutex, NULL) != 0) {
        list_pop(&mm->pools, NULL, mm->pools.length - 1);
        pthread_mutex_unlock(&mm->mutex_pools);
        return -1;
    }

    // Utilisation de sizeof(PlayerInfo) au lieu de sizeof(int)
    if (!list_init(&real_pool->active_players, sizeof(PlayerInfo))){
        pthread_mutex_destroy(&real_pool->mutex);
        list_pop(&mm->pools, NULL, mm->pools.length - 1);
        pthread_mutex_unlock(&mm->mutex_pools);
        return -1;
    }
    
    if (!list_init(&real_pool->next_round_players, sizeof(PlayerInfo))){
        list_free(&real_pool->active_players);
        pthread_mutex_destroy(&real_pool->mutex);
        list_pop(&mm->pools, NULL, mm->pools.length - 1);
        pthread_mutex_unlock(&mm->mutex_pools);
        return -1;
    }

    pthread_mutex_unlock(&mm->mutex_pools);

    return new_id;
}

int matchmaking_manager_get_pools(MatchmakingManager *mm, Pool *out_buffer, int max_capacity){
    if (!mm || !out_buffer || max_capacity <= 0) {
        return -1;
    }

    int count = 0;

    pthread_mutex_lock(&mm->mutex_pools);

    for (size_t i = 0; i < mm->pools.length && count < max_capacity; i++) {
        Pool *src = (Pool *)list_get_pointer(&mm->pools, i);
        if (src) {
            out_buffer[count].id = src->id;
            out_buffer[count].status = src->status;
            out_buffer[count].type = src->type;
            out_buffer[count].max_players = src->max_players;
            out_buffer[count].matches_pending = src->matches_pending;
            out_buffer[count].start_time = src->start_time;
            count++;
        }
    }

    pthread_mutex_unlock(&mm->mutex_pools);

    return count;
}

static bool list_remove_player_by_id(List *l, int target_id, PlayerInfo *out_player) {
    if (l == NULL || list_is_empty(l)) {
        return false;
    }

    PlayerInfo current_player;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &current_player, i)) {
            if (current_player.id == target_id) {
                return list_pop(l, out_player, i);
            }
        }
    }
    return false;
}

static void start_game(MatchmakingManager *mm, PlayerInfo user1, PlayerInfo user2, int pool_id, PoolType pool_type) {
    LOG("Starting game between %s and %s", user1.username, user2.username);

    Game new_game = {0};
    new_game.pool_id = pool_id;
    new_game.pool_type = pool_type;
    new_game.id = game_registry_get_next_id(mm->game_registry);

    PlayerInfo white_player, black_player;

    if (rand() % 2 == 0) {
        white_player = user1;
        black_player = user2;
    } else {
        white_player = user2;
        black_player = user1;
    }

    new_game.white_id = white_player.id;
    size_t max_len = sizeof(white_player.username) - 1;
    strncpy(new_game.white_username, white_player.username, max_len);
    new_game.white_username[max_len] = '\0';
    
    new_game.black_id = black_player.id;
    strncpy(new_game.black_username, black_player.username, max_len);
    new_game.black_username[max_len] = '\0';

    if (!worker_manager_start_game(mm->worker_manager, &new_game)) {
        LOG("Impossible de lancer la partie %d: aucun worker disponible ou erreur réseau", new_game.id);
        return;
    }

    if (!game_registry_add_game(mm->game_registry, new_game)) {
        LOG("Impossible d'enregistrer la partie %d dans le registre", new_game.id);
    }

}

bool matchmaking_manager_add_player(MatchmakingManager *mm, PlayerInfo player, int pool_id) {
    if (!mm) return false;
    bool success = false;

    pthread_mutex_lock(&mm->mutex_pools);
    
    Pool *target_pool = NULL;
    
    for (size_t i = 0; i < mm->pools.length; i++) {
        Pool *p = (Pool *)list_get_pointer(&mm->pools, i);
        if (p && p->id == pool_id) {
            target_pool = p;
            break;
        }
    }

    if (target_pool == NULL) {
        pthread_mutex_unlock(&mm->mutex_pools);
        return false;
    }

    pthread_mutex_lock(&target_pool->mutex);
    if (target_pool->type == POOL_TOURNAMENT) {
        if (target_pool->status == PENDING && target_pool->active_players.length < (size_t)target_pool->max_players) {
            success = list_append(&target_pool->active_players, &player);

            /* Si la pool atteint sa capacité, on démarre la première manche */
            if (success && target_pool->active_players.length == (size_t)target_pool->max_players) {
                target_pool->status = IN_PROGRESS;
                target_pool->matches_pending = target_pool->active_players.length / 2;

                /* Lancer tous les matchs initiaux */
                for (int i = 0; i < target_pool->matches_pending; i++) {
                    PlayerInfo p1, p2;
                    if (!list_pop(&target_pool->active_players, &p1, 0)) break;
                    if (!list_pop(&target_pool->active_players, &p2, 0)) break;
                    start_game(mm, p1, p2, pool_id, target_pool->type);
                }
            }
        }
    } else if (target_pool->type == POOL_OPEN) {
        success = list_append(&target_pool->active_players, &player);

        if (success && target_pool->active_players.length >= 2) {
            PlayerInfo p1, p2;

            list_pop(&target_pool->active_players, &p1, 0);
            list_pop(&target_pool->active_players, &p2, 0);

            start_game(mm, p1, p2, pool_id, target_pool->type);
        }
    }

    pthread_mutex_unlock(&target_pool->mutex);
    pthread_mutex_unlock(&mm->mutex_pools);
    
    return success;

}

bool matchmaking_manager_add_winner(MatchmakingManager *mm, int user_id, int pool_id){
    if (!mm) return false;

    pthread_mutex_lock(&mm->mutex_pools);
    
    Pool *target_pool = NULL;

    for (size_t i = 0; i < mm->pools.length; i++) {
        Pool *p = (Pool *)list_get_pointer(&mm->pools, i);
        if (p && p->id == pool_id) {
            target_pool = p;
            break;
        }
    }

    if (target_pool == NULL || target_pool->matches_pending <= 0) {
        pthread_mutex_unlock(&mm->mutex_pools);
        return false;
    }

    if (target_pool->type == POOL_OPEN){
        pthread_mutex_unlock(&mm->mutex_pools);
        return true; 
    }

    pthread_mutex_lock(&target_pool->mutex);

    PlayerInfo winner_info;
    bool is_removed = list_remove_player_by_id(&target_pool->active_players, user_id, &winner_info);

    if (!is_removed) {
        pthread_mutex_unlock(&target_pool->mutex);
        pthread_mutex_unlock(&mm->mutex_pools);
        return false;
    }

    // On l'ajoute à la liste du prochain tour
    list_append(&target_pool->next_round_players, &winner_info);

    target_pool->matches_pending--;

    int new_matches_pending = target_pool->matches_pending;
    int count_next_round_players = target_pool->next_round_players.length;

    pthread_mutex_unlock(&target_pool->mutex);
    pthread_mutex_unlock(&mm->mutex_pools);

    if(new_matches_pending <= 0){
        // Lancer la nouvelle manche du tournoi
        pthread_mutex_lock(&mm->mutex_pools);
        pthread_mutex_lock(&target_pool->mutex);
        
        if (count_next_round_players >= 2) {
            // Déplacer les joueurs de next_round vers active et vider next_round
            target_pool->active_players.length = 0;
            for (size_t i = 0; i < target_pool->next_round_players.length; i++) {
                PlayerInfo player;
                if (list_get(&target_pool->next_round_players, &player, i)) {
                    list_append(&target_pool->active_players, &player);
                }
            }
            target_pool->next_round_players.length = 0;
            
            // Lancer la nouvelle manche
            target_pool->matches_pending = target_pool->active_players.length / 2;
            for (int i = 0; i < target_pool->matches_pending; i++) {
                PlayerInfo p1, p2;
                if (!list_pop(&target_pool->active_players, &p1, 0)) break;
                if (!list_pop(&target_pool->active_players, &p2, 0)) break;
                start_game(mm, p1, p2, target_pool->id, target_pool->type);
            }
        }
        
        pthread_mutex_unlock(&target_pool->mutex);
        pthread_mutex_unlock(&mm->mutex_pools);
    }

    if(count_next_round_players <= 1){
        LOG("Tournoi %d terminé", pool_id);
    }

    return true;
}

bool matchmaking_manager_remove_player(MatchmakingManager *mm, int user_id){
    if (!mm) return false;

    pthread_mutex_lock(&mm->mutex_pools);

    for (size_t i = 0; i < mm->pools.length; i++) {
        Pool *p = (Pool *)list_get_pointer(&mm->pools, i);
        if (!p) continue;

        pthread_mutex_lock(&p->mutex);

        PlayerInfo removed;
        bool was_removed = list_remove_player_by_id(&p->active_players, user_id, &removed);

        if (!was_removed) {
            /* try removing from next_round_players as well */
            was_removed = list_remove_player_by_id(&p->next_round_players, user_id, &removed);
        }

        pthread_mutex_unlock(&p->mutex);

        if (was_removed) {
            pthread_mutex_unlock(&mm->mutex_pools);
            return true;
        }
    }

    pthread_mutex_unlock(&mm->mutex_pools);
    return false;
}