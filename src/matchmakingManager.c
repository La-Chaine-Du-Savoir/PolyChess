#include "matchmakingManager.h"
#include "list.h"
#include "utils.h"

bool matchmaking_manager_init(MatchmakingManager *mm, WorkerManager *wm){
    mm->worker_manager = wm;
    
    // Il vaut mieux vérifier si l'init de la liste réussit
    if (!list_init(&mm->pools, sizeof(Pool))) {
        return false;
    }
    
    mm->next_pool_id = 1;

    if(pthread_mutex_init(&mm->mutex_next_id, NULL) != 0){
        LOG("erreur : échec init mutex");
        list_free(&mm->pools);
        return false;
    }

    if(pthread_mutex_init(&mm->mutex_pools, NULL) != 0){
        LOG("erreur : échec init mutex");
        list_free(&mm->pools);
        pthread_mutex_destroy(&mm->mutex_next_id);
        return false;
    }
    
    mm->default_pool_id = matchmaking_manager_create_pool(mm, POOL_OPEN, 1024, 0);
    
    if (mm->default_pool_id == -1) {
        list_free(&mm->pools);
        pthread_mutex_destroy(&mm->mutex_next_id);
        return false;
    }

    
    return true;
}

int matchmaking_manager_create_pool(MatchmakingManager *mm, PoolType type, int max_players, int delay_seconds){
    pthread_mutex_lock(&mm->mutex_next_id);
    Pool new_pool = {
        .id = mm->next_pool_id++,
        .type = type,
        .max_players = max_players, 
        .matches_pending = 0,
        .status = PENDING
    };
    pthread_mutex_unlock(&mm->mutex_next_id);


    if (delay_seconds > 0) {
        new_pool.start_time = time(NULL) + delay_seconds;
    } else {
        new_pool.start_time = 0; 
    }


    if (!list_init(&new_pool.active_players_id, sizeof(int))){
        return -1;
    }
    if(!list_init(&new_pool.next_round_players_id, sizeof(int))){
        list_free(&new_pool.active_players_id);
        return -1;
    }

    if (!list_append(&mm->pools, &new_pool)) {
        list_free(&new_pool.active_players_id);
        list_free(&new_pool.next_round_players_id);
        return -1;
    }

    return new_pool.id;
}

int matchmaking_manager_get_pools(MatchmakingManager *mm, Pool *out_buffer, int max_capacity){
    if (!mm || !out_buffer || max_capacity <= 0) {
        return -1;
    }

    int count = 0;

    pthread_mutex_lock(&mm->mutex_pools);

    for (size_t i = 0; i < mm->pools.length && count < max_capacity; i++) {
        
        if (list_get(&mm->pools, &out_buffer[count], i)) {
            count++;
        }
    }

    pthread_mutex_unlock(&mm->mutex_pools);

    return count;
}


int matchmaking_manager_get_pool_by_id(MatchmakingManager *mm, Pool *out_pool, int pool_id){
    int index = -1;
    out_pool->id = -1;
    while (index < mm->pools.length && out_pool->id != pool_id) {
        list_get(&mm->pools, &out_pool, index);
        
        if (out_pool->id != pool_id) {
            index++;
        }
    }
}


bool matchmaking_manager_add_player(MatchmakingManager *mm, int user_id, int pool_id) {
    if (!mm) return false;

    bool success = false;

    pthread_mutex_lock(&mm->mutex_pools);
    Pool target_pool;
    int target_pool_index = matchmaking_manager_get_pool_by_id(mm, &target_pool, pool_id);

    if (target_pool_index >= mm->pools.length) {
        pthread_mutex_unlock(&mm->mutex_pools);
        return false;
    }

    if (target_pool.type == POOL_TOURNAMENT) {   
        if (target_pool.status == PENDING && target_pool.active_players_id.length < (size_t)target_pool.max_players) {
            success = list_append(&target_pool.active_players_id, &user_id);
        }
        
    } else if (target_pool.type == POOL_OPEN) {
        
        success = list_append(&target_pool.active_players_id, &user_id);

        if (success && target_pool.active_players_id.length >= 2) {
            int p1_id, p2_id;
            
            list_pop(&target_pool.active_players_id, &p1_id, 0);
            list_pop(&target_pool.active_players_id, &p2_id, 0);

            //TODO Lancement d'une partie
        }
    }

    if (success) {
        list_set(&mm->pools, &target_pool, target_pool_index);
    }

    pthread_mutex_unlock(&mm->mutex_pools);
    
    return success;
}