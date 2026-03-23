#include "workerManager.h"
#include "list.h"
#include "utils.h"

bool worker_manager_init(WorkerManager *wm) {
    if (wm == NULL) return false;

    if (!list_init(&wm->worker_list, sizeof(struct sockaddr_storage))) {
        LOG("Failed to initialize worker manager: internal list allocation failed");
        return false;
    }
    wm->schedulerIndex = 0;
    return true;
}

bool worker_manager_add(WorkerManager *wm, struct sockaddr_storage *worker_addr) {
    if (wm == NULL || worker_addr == NULL) return false;

    bool result = list_append(&wm->worker_list, worker_addr);
    if (!result) {
        LOG("Failed to add worker: could not append to the list");
    }
    return result;
}

bool worker_manager_remove(WorkerManager *wm, unsigned int index) {
    if (wm == NULL) return false;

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

    return result;
}

bool worker_manager_schedule_next(WorkerManager *wm, struct sockaddr_storage *out_worker) {
    if (wm == NULL || out_worker == NULL || wm->worker_list.length == 0) {
        LOG("Scheduling failed: no workers available or invalid parameters");
        return false;
    }

    if (!list_get(&wm->worker_list, out_worker, wm->schedulerIndex)) {
        LOG("Scheduling failed: could not retrieve worker from list");
        return false;
    }

    wm->schedulerIndex = (wm->schedulerIndex + 1) % wm->worker_list.length;

    return true;
}

int worker_manager_count(WorkerManager *wm) {
    if (wm == NULL) return 0;
    return (int)wm->worker_list.length;
}

bool worker_manager_get(WorkerManager *wm, int index, struct sockaddr_storage *out_worker) {
    if (wm == NULL || out_worker == NULL) return false;

    bool result = list_get(&wm->worker_list, out_worker, index);
    if (!result) {
        LOG("Failed to get worker: index out of bounds");
    }
    return result;
}

void worker_manager_free(WorkerManager *wm) {
    if (wm != NULL) {
        list_free(&wm->worker_list);
        wm->schedulerIndex = 0;
    }
}