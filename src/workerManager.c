#include "workerManager.h"
#include "list.h"
#include "utils.h"
#include <pthread.h>

bool worker_manager_init(WorkerManager *wm) {
    if (wm == NULL) return false;

    if (!list_init(&wm->worker_list, sizeof(struct sockaddr_storage))) {
        LOG("Failed to initialize worker manager: internal list allocation failed");
        return false;
    }
    wm->schedulerIndex = 0;
    if (pthread_mutex_init(&wm->mutex, NULL) != 0) {
        list_free(&wm->worker_list);
        LOG("Failed to initialize worker manager mutex");
        return false;
    }
    return true;
}

bool worker_manager_add(WorkerManager *wm, struct sockaddr_storage *worker_addr) {
    if (wm == NULL || worker_addr == NULL) return false;

    pthread_mutex_lock(&wm->mutex);
    bool result = list_append(&wm->worker_list, worker_addr);
    if (!result) {
        LOG("Failed to add worker: could not append to the list");
    }
    pthread_mutex_unlock(&wm->mutex);
    return result;
}

bool worker_manager_remove(WorkerManager *wm, unsigned int index) {
    if (wm == NULL) return false;

    pthread_mutex_lock(&wm->mutex);
    bool result = list_pop(&wm->worker_list, NULL, index);
    if (!result) {
        LOG("Failed to remove worker: invalid index or list error");
    } else {
        if (wm->worker_list.length == 0) {
            wm->schedulerIndex = 0;
        } else if (wm->schedulerIndex >= (int)wm->worker_list.length) {
            wm->schedulerIndex = 0;
        }
    }
    pthread_mutex_unlock(&wm->mutex);
    return result;
}

bool worker_manager_schedule_next(WorkerManager *wm, struct sockaddr_storage *out_worker) {
    if (wm == NULL || out_worker == NULL) {
        LOG("Scheduling failed: invalid parameters");
        return false;
    }

    pthread_mutex_lock(&wm->mutex);
    if (wm->worker_list.length == 0) {
        LOG("Scheduling failed: no workers available");
        pthread_mutex_unlock(&wm->mutex);
        return false;
    }

    if (!list_get(&wm->worker_list, out_worker, wm->schedulerIndex)) {
        LOG("Scheduling failed: could not retrieve worker from list");
        pthread_mutex_unlock(&wm->mutex);
        return false;
    }

    wm->schedulerIndex = (wm->schedulerIndex + 1) % wm->worker_list.length;
    pthread_mutex_unlock(&wm->mutex);
    return true;
}

int worker_manager_count(WorkerManager *wm) {
    if (wm == NULL) return 0;
    pthread_mutex_lock(&wm->mutex);
    int count = (int)wm->worker_list.length;
    pthread_mutex_unlock(&wm->mutex);
    return count;
}

bool worker_manager_get(WorkerManager *wm, int index, struct sockaddr_storage *out_worker) {
    if (wm == NULL || out_worker == NULL) return false;
    pthread_mutex_lock(&wm->mutex);
    bool result = list_get(&wm->worker_list, out_worker, index);
    if (!result) {
        LOG("Failed to get worker: index out of bounds");
    }
    pthread_mutex_unlock(&wm->mutex);
    return result;
}

void worker_manager_free(WorkerManager *wm) {
    if (wm != NULL) {
        pthread_mutex_lock(&wm->mutex);
        list_free(&wm->worker_list);
        pthread_mutex_unlock(&wm->mutex);
        pthread_mutex_destroy(&wm->mutex);
        wm->schedulerIndex = 0;
    }
}

bool worker_manager_launch_game(WorkerManager *wm, int white_id, const char white_username[30], int black_id, const char black_username[30], struct sockaddr_storage *out_worker) {
    if (wm == NULL || out_worker == NULL || white_username == NULL || black_username == NULL) {
        return false;
    }

    if (!worker_manager_schedule_next(wm, out_worker)) {
        LOG("worker_manager_launch_game: no worker available to launch game %d(%s) vs %d(%s)",
            white_id, white_username, black_id, black_username);
        return false;
    }

    LOG("Assigned worker for game %d(%s) vs %d(%s)", white_id, white_username, black_id, black_username);

    //TODO: Communication avec le worker
    return true;
}