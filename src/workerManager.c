#include "workerManager.h"
#include "list.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "utils.h"
#include <pthread.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static bool worker_addr_equals(const struct sockaddr_storage *a, const struct sockaddr_storage *b) {
    if (a == NULL || b == NULL || a->ss_family != b->ss_family) {
        return false;
    }

    if (a->ss_family == AF_INET) {
        const struct sockaddr_in *a4 = (const struct sockaddr_in *)a;
        const struct sockaddr_in *b4 = (const struct sockaddr_in *)b;
        return a4->sin_port == b4->sin_port && a4->sin_addr.s_addr == b4->sin_addr.s_addr;
    }

    if (a->ss_family == AF_INET6) {
        const struct sockaddr_in6 *a6 = (const struct sockaddr_in6 *)a;
        const struct sockaddr_in6 *b6 = (const struct sockaddr_in6 *)b;
        return a6->sin6_port == b6->sin6_port
            && memcmp(&a6->sin6_addr, &b6->sin6_addr, sizeof(struct in6_addr)) == 0;
    }

    return false;
}

static bool worker_manager_remove_by_address(WorkerManager *wm, const struct sockaddr_storage *worker_addr) {
    if (wm == NULL || worker_addr == NULL) {
        return false;
    }

    pthread_mutex_lock(&wm->mutex);

    for (size_t i = 0; i < wm->worker_list.length; i++) {
        struct sockaddr_storage current_addr;
        if (!list_get(&wm->worker_list, &current_addr, i)) {
            continue;
        }

        if (worker_addr_equals(&current_addr, worker_addr)) {
            bool removed = list_pop(&wm->worker_list, NULL, i);

            if (removed) {
                if (wm->worker_list.length == 0) {
                    wm->schedulerIndex = 0;
                } else if (wm->schedulerIndex >= (int)wm->worker_list.length) {
                    wm->schedulerIndex = 0;
                } else if (wm->schedulerIndex > (int)i) {
                    wm->schedulerIndex--;
                }
            }

            pthread_mutex_unlock(&wm->mutex);
            return removed;
        }
    }

    pthread_mutex_unlock(&wm->mutex);
    return false;
}

static void worker_addr_to_string(const struct sockaddr_storage *worker_addr, char *buffer, size_t buffer_size) {
    if (buffer == NULL || buffer_size == 0) {
        return;
    }

    buffer[0] = '\0';

    if (worker_addr == NULL) {
        snprintf(buffer, buffer_size, "unknown-worker");
        return;
    }

    char ip_buffer[INET6_ADDRSTRLEN] = {0};
    unsigned short port = 0;

    if (worker_addr->ss_family == AF_INET) {
        const struct sockaddr_in *addr4 = (const struct sockaddr_in *)worker_addr;
        inet_ntop(AF_INET, &addr4->sin_addr, ip_buffer, sizeof(ip_buffer));
        port = ntohs(addr4->sin_port);
    } else if (worker_addr->ss_family == AF_INET6) {
        const struct sockaddr_in6 *addr6 = (const struct sockaddr_in6 *)worker_addr;
        inet_ntop(AF_INET6, &addr6->sin6_addr, ip_buffer, sizeof(ip_buffer));
        port = ntohs(addr6->sin6_port);
    } else {
        snprintf(buffer, buffer_size, "unsupported-worker-family(%d)", worker_addr->ss_family);
        return;
    }

    snprintf(buffer, buffer_size, "%s:%u", ip_buffer[0] != '\0' ? ip_buffer : "unknown-ip", port);
}

static bool worker_manager_reset_socket(WorkerManager *wm, int family) {
    if (wm->socket_fd != -1) {
        close(wm->socket_fd);
        wm->socket_fd = -1;
    }

    wm->socket_fd = socket(family, SOCK_STREAM, 0);
    if (wm->socket_fd < 0) {
        LOG("Failed to create worker manager socket");
        return false;
    }

    return true;
}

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

    wm->socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (wm->socket_fd < 0) {
        list_free(&wm->worker_list);
        pthread_mutex_destroy(&wm->mutex);
        LOG("Failed to initialize worker manager socket");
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
        if (wm->socket_fd != -1) {
            close(wm->socket_fd);
            wm->socket_fd = -1;
        }
        pthread_mutex_unlock(&wm->mutex);
        pthread_mutex_destroy(&wm->mutex);
        wm->schedulerIndex = 0;
    }
}

bool worker_manager_start_game(WorkerManager *wm, Game *game){
    if (wm == NULL || game == NULL) return false;

    int attempts_left = worker_manager_count(wm);
    if (attempts_left <= 0) {
        LOG("Failed to start game: no available workers");
        return false;
    }

    while (attempts_left-- > 0) {
        struct sockaddr_storage worker_addr;
        if (!worker_manager_schedule_next(wm, &worker_addr)) {
            LOG("Failed to start game %d: no available workers", game->id);
            return false;
        }

        char worker_label[INET6_ADDRSTRLEN + 16];
        worker_addr_to_string(&worker_addr, worker_label, sizeof(worker_label));
        LOG("Starting game %d on worker %s", game->id, worker_label);

        int family = worker_addr.ss_family;
        if (family != AF_INET && family != AF_INET6) {
            LOG("Removing worker %s: unsupported address family", worker_label);
            worker_manager_remove_by_address(wm, &worker_addr);
            continue;
        }

        socklen_t worker_addr_len = (family == AF_INET)
            ? sizeof(struct sockaddr_in)
            : sizeof(struct sockaddr_in6);

        bool network_error = false;
        chessResponse res = {0};

        pthread_mutex_lock(&wm->mutex);

        if (wm->socket_fd == -1 && !worker_manager_reset_socket(wm, family)) {
            LOG("Failed to create socket for worker %s", worker_label);
            pthread_mutex_unlock(&wm->mutex);
            return false;
        }

        if (connect(wm->socket_fd, (struct sockaddr *)&worker_addr, worker_addr_len) < 0) {
            LOG("Network error while connecting to worker %s for game %d", worker_label, game->id);
            network_error = true;
        } else {
            chessRequest req = {0};
            req.type = REQ_CREATE_ROOM;
            req.content.create_game_room_request_content.game_info = *game;

            ssize_t sent = send(wm->socket_fd, &req, sizeof(req), MSG_NOSIGNAL);
            if (sent != sizeof(req)) {
                LOG("Network error while sending create room request to worker %s for game %d", worker_label, game->id);
                network_error = true;
            } else {
                ssize_t received = recv(wm->socket_fd, &res, sizeof(res), MSG_WAITALL);
                if (received != sizeof(res)) {
                    LOG("Network error while receiving create room response from worker %s for game %d", worker_label, game->id);
                    network_error = true;
                }
            }
        }

        if (!worker_manager_reset_socket(wm, family)) {
            pthread_mutex_unlock(&wm->mutex);
            return false;
        }

        pthread_mutex_unlock(&wm->mutex);

        if (network_error) {
            LOG("Network error with worker %s: removing it and trying next one", worker_label);
            worker_manager_remove_by_address(wm, &worker_addr);
            continue;
        }

        if (res.type == RES_CREATE_GAMEROOM && res.content.create_game_content.success) {
            memset(&game->game_room_address, 0, sizeof(game->game_room_address));
            memcpy(&game->game_room_address,
                   &res.content.create_game_content.gameroom_address,
                   sizeof(struct sockaddr_in));
            LOG("Game %d started on worker %s", game->id, worker_label);
            return true;
        }

        LOG("Worker %s refused to create room for game %d", worker_label, game->id);
        return false;
    }

    LOG("Failed to start game %d: no reachable workers available", game->id);
    return false;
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