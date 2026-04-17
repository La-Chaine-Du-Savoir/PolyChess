#include "chessWorker.h"
#include "utils.h"
#include "gameRoom.h" // Nécessaire pour instancier la gameroom dans le fils
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <pthread.h>
#include <arpa/inet.h>

// Thread d'arrière-plan chargé d'attendre la fin des processus fils (GameRooms)
static void* gameroom_reaper_thread(void* arg) {
    chessWorker* cw = (chessWorker*)arg;
    pid_t pid;
    int status;

    LOG("Reaper thread démarré. En attente de la fin des parties...");

    while (1) {
        pid = waitpid(-1, &status, 0);

        if (pid > 0) {
            LOG("GameRoom terminée détectée (PID: %d)", pid);

            // Verrouillage pour éviter un conflit avec le père qui ajoute une GameRoom
            pthread_mutex_lock(&cw->gameroom_manager.mutex);
            gameroom_manager_remove(&cw->gameroom_manager, pid);
            pthread_mutex_unlock(&cw->gameroom_manager.mutex);

            if (WIFEXITED(status)) {
                LOG("La GameRoom %d s'est arrêtée proprement.", pid);
            } else if (WIFSIGNALED(status)) {
                LOG("Alerte : La GameRoom %d a crashé.", pid);
            }
        }
    }
}

bool chess_worker_init(chessWorker *cw, int worker_port, const char* server_ip, int server_port) {
    memset(cw, 0, sizeof(chessWorker));

    cw->server_addr.sin_family = AF_INET;
    cw->server_addr.sin_port = htons(server_port);
    inet_pton(AF_INET, server_ip, &cw->server_addr.sin_addr);

    if (!gameroom_manager_init(&cw->gameroom_manager)) {
        return false;
    }

    cw->address.sin_family = AF_INET;
    cw->address.sin_addr.s_addr = INADDR_ANY;
    cw->address.sin_port = htons(worker_port <= 0 ? 0 : worker_port);

    // Opening the socket
    cw->socket = CHECK(socket(PF_INET, SOCK_STREAM, 0), "Failed to open socket");

    // Binding the socket
    CHECK(bind(cw->socket, (struct sockaddr*) &cw->address, sizeof(cw->address)),
          "Failed to bind socket to network address");

    // If port was 0 or lower, retrieve the assigned port number
    if (worker_port <= 0) {
        socklen_t len = sizeof(cw->address);
        if (getsockname(cw->socket, (struct sockaddr *)&cw->address, &len) == -1) {
            perror("Failed to retrieve assigned port");
            return false;
        }
    }

    // Listening for connections
    CHECK(listen(cw->socket, 128), "Failed to listen on socket");

    pthread_t reaper_tid;
    if (pthread_create(&reaper_tid, NULL, gameroom_reaper_thread, (void*)cw) != 0) {
        LOG("Erreur: Impossible de créer le reaper thread");
        return false;
    }
    pthread_detach(reaper_tid);

    return true;
}

bool chess_worker_declare_to_server(chessWorker *cw) {
    // Code pour se connecter au serveur principal, lui envoyer l'IP/Port d'écoute 
    // de ce worker, et attendre son accusé de réception (ACK).
    LOG("Envoi de la requête de déclaration au serveur...");
    return true; // À implémenter avec tes requêtes réseaux
}

int chess_worker_accept_request(chessWorker *cw, chessRequest *req, socklen_t *addr_len) {
    struct sockaddr_in client_addr;
    int client_socket = accept(cw->socket, (struct sockaddr*)&client_addr, addr_len);
    
    if (client_socket >= 0) {
        ssize_t bytes = recv(client_socket, req, sizeof(chessRequest), MSG_WAITALL);
        if (bytes != sizeof(chessRequest)) {
            req->type = REQ_BAD_REQUEST;
        }
    }
    return client_socket;
}

static void handle_create_gameroom(chessWorker *cw, const createGameRoomRequestContent *data, chessResponse *res){
    int room_id = data->game_info.id;

    int pipefd[2];
    CHECK(pipe(pipefd),"Erreur: Impossible de créer le pipe.");

    pid_t pid = fork();

    if (pid < 0) {
        LOG("Erreur: Impossible de fork.");
        close(pipefd[0]);
        close(pipefd[1]);
    }
    else if (pid == 0) {
        close(pipefd[0]);
        close(cw->socket);

        GameRoom game_room;
        gameroom_init(&game_room, data->game_info.white_id, data->game_info.black_id);
        game_room.game_room_id = room_id;

        struct sockaddr_in gameroom_addr = game_room.address;

        write(pipefd[1], &gameroom_addr, sizeof(gameroom_addr));

        close(pipefd[1]);

        LOG("GameRoom [%d] initialisée. Lancement...", room_id);

        // TODO boucle de jeu

        gameroom_terminate(&game_room);
        exit(0);
    }
    else {
        close(pipefd[1]);

        struct sockaddr_in gameroom_addr;
        ssize_t bytes_read = read(pipefd[0], &gameroom_addr, sizeof(gameroom_addr));

        close(pipefd[0]);

        if (bytes_read == sizeof(gameroom_addr)) {
            pthread_mutex_lock(&cw->gameroom_manager.mutex);
            GameRoomInfo game_room_info = {
                .game_room_id = room_id,
                .pid = pid
            };
            gameroom_manager_add_gameroom(&cw->gameroom_manager, &game_room_info);
            pthread_mutex_unlock(&cw->gameroom_manager.mutex);

            res->type = RES_CREATE_GAMEROOM;
            res->content.create_game_content.success = true;
            res->content.create_game_content.gameroom_address = gameroom_addr;

            LOG("GameRoom [%d] créée avec succès (PID: %d).", room_id, pid);

        } else {
            LOG("Erreur: Le fils n'a pas pu envoyer les ports via le pipe.");
            res->type = RES_BAD_REQUEST;
        }
    }
}

static void handle_bad_request(chessResponse *res) {
    res->type = RES_BAD_REQUEST;
}

static void handle_unsuported_action(chessResponse *res) {
    res->type = RES_UNSUPPORTED_ACTION;
}

void chess_worker_process_request(chessWorker *cw, const chessRequest *req, chessResponse *res) {
    LOG("Processing %s request", request_type_to_string(req->type));

    memset(res, 0, sizeof(chessResponse));

    switch (req->type){
    case REQ_CREATE_ROOM:
        handle_create_gameroom(cw, &req->content.create_game_room_request_content, res);
        break;
    case REQ_BAD_REQUEST:
        handle_bad_request(res);
        break;
    default:
        handle_unsuported_action(res);
        break;
    }

}

void chess_worker_free(chessWorker *cw) {
    if (cw->socket > 0) {
        close(cw->socket);
    }
    gameroom_manager_free(&cw->gameroom_manager);
}