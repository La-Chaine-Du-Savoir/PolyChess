#include "matchmakingManager.h"
#include "list.h"
#include "utils.h"
#include <stddef.h>

bool matchmaking_manager_init(MatchmakingManager *mm, WorkerManager *wm, GameRegistry *gr){
    mm->worker_manager = wm;
    mm->game_registry = gr;
    
    if (!list_init(&mm->pools, sizeof(Pool))) {
        return false;
    }
    
    mm->next_pool_id = 1;

    if (pthread_mutex_init(&mm->mutex_next_id, NULL) != 0) {
        LOG("erreur : échec init mutex_next_id");
        list_free(&mm->pools);
        return false;
    }

    if (pthread_mutex_init(&mm->mutex_pools, NULL) != 0) {
        LOG("erreur : échec init mutex_pools");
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

    if (!list_init(&real_pool->active_players_id, sizeof(int))){
        pthread_mutex_destroy(&real_pool->mutex);
        list_pop(&mm->pools, NULL, mm->pools.length - 1);
        pthread_mutex_unlock(&mm->mutex_pools);
        return -1;
    }
    
    if (!list_init(&real_pool->next_round_players_id, sizeof(int))){
        list_free(&real_pool->active_players_id);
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
        // CORRECTION : On accède au pointeur et on copie les champs manuellement
        // pour éviter de faire une copie bit-à-bit du pthread_mutex_t.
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

static bool list_remove_int(List *l, int target) {
    if (l == NULL || list_is_empty(l)) {
        return false;
    }

    int current_value;

    for (size_t i = 0; i < l->length; i++) { // Changement de 'int i' en 'size_t i' pour matcher la longueur
        if (list_get(l, &current_value, i)) {
            if (current_value == target) {
                return list_pop(l, NULL, i);
            }
        }
    }
    return false;
}

static void start_game(MatchmakingManager *mm, int user1_id, int user2_id){
    //TODO lancement partie sur un worker
    //Si réussite
    Game new_game = {0};
    new_game.white_id = user1_id;
    new_game.black_id = user2_id;
    game_registry_add_game(mm->game_registry, new_game);
}

bool matchmaking_manager_add_player(MatchmakingManager *mm, int user_id, int pool_id) {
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
        if (target_pool->status == PENDING && target_pool->active_players_id.length < (size_t)target_pool->max_players) {
            success = list_append(&target_pool->active_players_id, &user_id);
        }
    } else if (target_pool->type == POOL_OPEN) {
        success = list_append(&target_pool->active_players_id, &user_id);

        if (success && target_pool->active_players_id.length >= 2) {
            int p1_id, p2_id;
            
            list_pop(&target_pool->active_players_id, &p1_id, 0);
            list_pop(&target_pool->active_players_id, &p2_id, 0);

            start_game(mm, p1_id, p2_id);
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

    bool is_removed = list_remove_int(&target_pool->active_players_id, user_id);

    if (!is_removed) {
        pthread_mutex_unlock(&target_pool->mutex);
        pthread_mutex_unlock(&mm->mutex_pools);
        return false;
    }

    list_append(&target_pool->next_round_players_id, &user_id);

    target_pool->matches_pending--;

    int new_matches_pending = target_pool->matches_pending;

    int count_next_round_players = target_pool->next_round_players_id.length;

    pthread_mutex_unlock(&target_pool->mutex);
    pthread_mutex_unlock(&mm->mutex_pools);

    if(new_matches_pending <= 0){
        //TODO lancer nouvelle manche tournoi
    }

    if(count_next_round_players <= 1){
        //TODO fin du tournoi
    }

    return true;
}