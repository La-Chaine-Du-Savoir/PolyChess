#include "gameroomManager.h"
#include "list.h"
#include "utils.h"
#include <pthread.h>
#include <stddef.h>

bool gameroom_manager_init(GameroomManager *gm) {
    if (gm == NULL) return false;

    if (!list_init(&gm->gameroom_list, sizeof(GameRoomInfo))) {
        LOG("Failed to initialize gameroom manager: internal list allocation failed");
        return false;
    }
    
    if (pthread_mutex_init(&gm->mutex, NULL) != 0) {
        list_free(&gm->gameroom_list);
        LOG("Failed to initialize gameroom manager mutex");
        return false;
    }
    
    return true;
}

bool gameroom_manager_add_gameroom(GameroomManager *gm, GameRoomInfo *room) {
    if (gm == NULL || room == NULL) return false;

    pthread_mutex_lock(&gm->mutex);
    
    bool result = list_append(&gm->gameroom_list, room);
    if (!result) {
        LOG("Failed to add gameroom: could not append to the list");
    }
    
    pthread_mutex_unlock(&gm->mutex);
    return result;
}

int gameroom_manager_remove(GameroomManager *gm, int pid) {
    if (gm == NULL) return -1;

    int found_room_id = -1;
    
    pthread_mutex_lock(&gm->mutex);
    
    List *l = &gm->gameroom_list;
    // On parcourt la liste pour trouver la gameroom correspondante au PID
    for (size_t i = 0; i < l->length; i++) {
        GameRoomInfo info;
        if (list_get(l, &info, (int)i)) {
            if (info.pid == (pid_t)pid) {
                found_room_id = info.game_room_id;
                list_pop(l, NULL, (int)i);
                break;
            }
        }
    }

    pthread_mutex_unlock(&gm->mutex);

    if (found_room_id == -1) {
        LOG("Failed to remove gameroom: pid %d not found", pid);
    }

    return found_room_id;
}

int gameroom_manager_count(GameroomManager *gm) {
    if (gm == NULL) return 0;
    
    pthread_mutex_lock(&gm->mutex);
    int count = (int)gm->gameroom_list.length;
    pthread_mutex_unlock(&gm->mutex);
    
    return count;
}

void gameroom_manager_free(GameroomManager *gm) {
    if (gm != NULL) {
        pthread_mutex_lock(&gm->mutex);
        list_free(&gm->gameroom_list);
        pthread_mutex_unlock(&gm->mutex);
        
        pthread_mutex_destroy(&gm->mutex);
    }
}