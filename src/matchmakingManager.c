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