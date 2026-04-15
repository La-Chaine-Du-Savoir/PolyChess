#include "gameRegistry.h"
#include <string.h>
#include <stdlib.h>

bool game_registry_init(GameRegistry *gm) {
    if (gm == NULL) return false;
    
    list_init(&gm->games, sizeof(Game)); 
    if (pthread_mutex_init(&gm->mutex, NULL) != 0) {
        list_free(&gm->games);
        return false;
    }

    /* Initialisation du mutex dédié à la génération d'IDs */
    if (pthread_mutex_init(&gm->id_mutex, NULL) != 0) {
        list_free(&gm->games);
        pthread_mutex_destroy(&gm->mutex);
        return false;
    }

    gm->next_id = 1;
    return true;
}

bool game_registry_add_game(GameRegistry *gm, Game game) {
    pthread_mutex_lock(&gm->mutex);
    
    bool success = list_append(&gm->games, &game);
    
    pthread_mutex_unlock(&gm->mutex);
    return success;
}

bool game_registry_remove_by_id(GameRegistry *gm, Game *out_game, int id) {
    pthread_mutex_lock(&gm->mutex);
    
    bool found = false;
    Game buffer;
    size_t i = 0;
    while(i < gm->games.length && !found){
        list_get(&gm->games, &buffer, i);
        if(buffer.id == id){ 
            found = true; 
        }
        else{ i++; }
    }

    if(found){
        list_pop(&gm->games, out_game, i);
    }
    pthread_mutex_unlock(&gm->mutex);
    return found;
}

bool game_registry_get_by_id(GameRegistry *gm, Game *out_game, int id){
    if( out_game == NULL){ return false; }

    pthread_mutex_lock(&gm->mutex);
    
    bool found = false;
    Game buffer;
    size_t i = 0;
    while(i < gm->games.length && !found){
        list_get(&gm->games, &buffer, i);
        if(buffer.id == id){ 
            found = true; 
        }
        else{ i++; }
    }

    if(found){
        memcpy(out_game, &buffer, sizeof(Game));
    }
    
    pthread_mutex_unlock(&gm->mutex);
    return found;
}

bool game_registry_get_by_player_id(GameRegistry *gm, Game *out_game, int player_id) {
    pthread_mutex_lock(&gm->mutex);
    
    bool found = false;
    Game buffer;
    size_t i = 0;
    while(i < gm->games.length && !found){
        list_get(&gm->games, &buffer, i);
        if(buffer.black_id == player_id || buffer.white_id == player_id){ 
            found = true; 
        }
        else{ i++; }
    }

    if(found && out_game != NULL){
        memcpy(out_game, &buffer, sizeof(Game));
    }
    
    pthread_mutex_unlock(&gm->mutex);
    return found;
}

int game_registry_get_n_lasts(GameRegistry *gm, Game *buffer_games, size_t n) {
    if (n > gm->games.length) {
        n = gm->games.length;
    }

    int i = 0;
    while (i < (int) n) {
        int target_index = gm->games.length - 1 - i;
        list_get(&gm->games, &buffer_games[i], target_index);
        i++;
    }

    return (int)i;
}


void game_registry_free(GameRegistry *gm) {
    pthread_mutex_lock(&gm->mutex);
    
    list_free(&gm->games);
    
    pthread_mutex_unlock(&gm->mutex);
    pthread_mutex_destroy(&gm->mutex);
    pthread_mutex_destroy(&gm->id_mutex);
}

int game_registry_get_next_id(GameRegistry *gm) {
    if (gm == NULL) return -1;

    pthread_mutex_lock(&gm->id_mutex);

    int id = gm->next_id++;
    
    pthread_mutex_unlock(&gm->id_mutex);
    return id;
}