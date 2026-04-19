#include "chessWorker.h"
#include "utils.h"
#include "chessGameroom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <pthread.h>
#include <arpa/inet.h>

/**
 * @brief Établit une connexion éphémère au serveur principal, envoie une requête et lit la réponse.
 * @param cw Pointeur vers le Worker (contenant l'adresse du serveur).
 * @param req Pointeur vers la requête prête à être envoyée.
 * @param res Pointeur vers la structure où stocker la réponse du serveur.
 * @return true si l'échange réseau a réussi de bout en bout, false sinon.
 */
static bool chess_worker_send_to_server(chessWorker *cw, const chessRequest *req, chessResponse *res) {

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        LOG("Erreur : Impossible de créer le socket client vers le serveur.");
        return false;
    }

    if (connect(sock, (struct sockaddr *)&cw->server_addr, sizeof(cw->server_addr)) < 0) {
        LOG("Erreur : Connexion au serveur principal refusée.");
        close(sock);
        return false;
    }

    if (send(sock, req, sizeof(chessRequest), 0) < 0) {
        LOG("Erreur : Échec de l'envoi de la requête au serveur principal.");
        close(sock);
        return false;
    }

    ssize_t bytes_received = recv(sock, res, sizeof(chessResponse), MSG_WAITALL);

    close(sock);

    if (bytes_received != sizeof(chessResponse)) {
        LOG("Erreur : Réponse du serveur incomplète ou connexion coupée.");
        return false;
    }

    return true;
}

/**
 * @brief Thread d'arrière-plan chargé d'attendre la fin des processus fils (GameRooms).
 */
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
            int room_id = gameroom_manager_remove(&cw->gameroom_manager, pid);
            pthread_mutex_unlock(&cw->gameroom_manager.mutex);

            if (WIFEXITED(status)) {
                LOG("La GameRoom %d s'est arrêtée proprement.", pid);
            } else if (WIFSIGNALED(status)) {
                LOG("Alerte : La GameRoom %d a crashé.", pid);
                // Prévenir le serveur du crash
                chessRequest req;
                chessResponse res;
                memset(&req, 0, sizeof(chessRequest));
                req.type = REQ_TERMINATE_GAME_ROOM;
                req.content.terminate_game_room_request_content.game_id = room_id;
                req.content.terminate_game_room_request_content.termination_type = GAMEROOM_FAILURE;

                if (!chess_worker_send_to_server(cw, &req, &res)) {
                    LOG("Impossible de prévenir le serveur principal du crash de la salle.");
                }
            }
        }
    }
    pthread_exit(NULL);
}

/**
 * @brief Thread chargé d'écouter les rapports de fin de partie normaux envoyés par les processus fils.
 */
static void* gameroom_ipc_thread(void* arg) {
    chessWorker* cw = (chessWorker*)arg;
    terminateGameRoomRequestContent report;

    LOG("Thread IPC démarré. En attente des rapports de GameRooms...");

    while (read(cw->ipc_pipe[0], &report, sizeof(terminateGameRoomRequestContent)) > 0) {
        LOG("Rapport IPC reçu de la GameRoom [%d]. Raison: %d, Gagnant: %d",
            report.game_id, report.termination_type, report.winner_id);

        chessRequest req;
        chessResponse res;
        memset(&req, 0, sizeof(chessRequest));

        req.type = REQ_TERMINATE_GAME_ROOM;
        req.content.terminate_game_room_request_content = report;

        // On envoie au serveur avec notre fonction générique (qui s'occupe de l'ouverture/fermeture TCP)
        if (!chess_worker_send_to_server(cw, &req, &res)) {
            LOG("Erreur: Impossible de transmettre le rapport de la salle [%d] au serveur principal.", report.game_id);
        }
    }
    return NULL;
}

/**
 * @brief Initialise le socket d'écoute du worker.
 * @param cw Pointeur vers le Worker.
 * @param worker_port Port souhaité (0 pour dynamique).
 * @return true si la configuration réseau a réussi, false sinon.
 */
static bool init_worker_socket(chessWorker *cw, int worker_port) {
    cw->address.sin_family = AF_INET;
    cw->address.sin_addr.s_addr = INADDR_ANY;
    cw->address.sin_port = htons(worker_port <= 0 ? 0 : worker_port);

    // Ouverture du socket
    cw->socket = CHECK(socket(PF_INET, SOCK_STREAM, 0), "Failed to open socket");

    // Bind
    CHECK(bind(cw->socket, (struct sockaddr*) &cw->address, sizeof(cw->address)),
          "Failed to bind socket to network address");

    // Récupération du port si l'OS l'a assigné dynamiquement
    if (worker_port <= 0) {
        socklen_t len = sizeof(cw->address);
        if (getsockname(cw->socket, (struct sockaddr *)&cw->address, &len) == -1) {
            LOG("Failed to retrieve assigned port"); // Remplacé perror par LOG pour l'homogénéité
            return false;
        }
    }

    // Écoute
    CHECK(listen(cw->socket, 128), "Failed to listen on socket");

    return true;
}

/**
 * @brief Prépare les canaux de communication et lance les threads d'arrière-plan.
 * @param cw Pointeur vers le Worker.
 * @return true si les threads sont lancés avec succès, false sinon.
 */
static bool init_worker_threads(chessWorker *cw) {
    // Création du pipe IPC global
    if (pipe(cw->ipc_pipe) == -1) {
        LOG("Erreur fatale : Impossible de créer le pipe IPC");
        return false;
    }

    // Lancement du thread IPC
    pthread_t ipc_tid;
    if (pthread_create(&ipc_tid, NULL, gameroom_ipc_thread, (void*)cw) != 0) {
        LOG("Erreur : Impossible de créer le thread IPC");
        return false;
    }
    pthread_detach(ipc_tid);

    // Lancement du thread Reaper
    pthread_t reaper_tid;
    if (pthread_create(&reaper_tid, NULL, gameroom_reaper_thread, (void*)cw) != 0) {
        LOG("Erreur: Impossible de créer le reaper thread");
        return false;
    }
    pthread_detach(reaper_tid);

    return true;
}

bool chess_worker_init(chessWorker *cw, int worker_port, const char* server_ip, int server_port) {
    memset(cw, 0, sizeof(chessWorker));

    // Configuration des informations du Serveur Principal
    cw->server_addr.sin_family = AF_INET;
    cw->server_addr.sin_port = htons(server_port);
    inet_pton(AF_INET, server_ip, &cw->server_addr.sin_addr);

    // Initialisation du gestionnaire de GameRooms (et de son mutex)
    if (!gameroom_manager_init(&cw->gameroom_manager)) {
        return false;
    }

    // Configuration du réseau et du socket d'écoute
    if (!init_worker_socket(cw, worker_port)) {
        return false;
    }

    // Lancement des processus d'arrière-plan (Threads & Pipe)
    if (!init_worker_threads(cw)) {
        return false;
    }

    return true;
}

bool chess_worker_declare_to_server(chessWorker *cw) {
    LOG("Tentative de déclaration auprès du serveur principal...");

    chessRequest req = {0};
    chessResponse res = {0};

    req.type = REQ_DECLARE_WORKER;
    req.content.declare_worker_content.listen_port = ntohs(cw->address.sin_port);

    if (!chess_worker_send_to_server(cw, &req, &res)) {
        return false;
    }

    if (res.type == RES_DECLARE_WORKER && res.content.declare_worker_content.success) {
        LOG("Succès : Le Worker est officiellement enregistré !");
        return true;
    }

    LOG("Échec : Le serveur a refusé l'enregistrement du Worker.");
    return false;
}

int chess_worker_accept_request(chessWorker *cw, chessRequest *req, socklen_t *addr_len) {
    struct sockaddr_in client_addr;
    int server_socket = accept(cw->socket, (struct sockaddr*)&client_addr, addr_len);

    if (server_socket >= 0) {
        ssize_t bytes = recv(server_socket, req, sizeof(chessRequest), MSG_WAITALL);
        if (bytes != sizeof(chessRequest)) {
            req->type = REQ_BAD_REQUEST;
        }
    }
    return server_socket;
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
    // === Initialisation d'un worker_gameroom ===
    else if (pid == 0) {
        close(pipefd[0]);
        close(cw->ipc_pipe[0]);
        close(cw->socket);

        char str_room_id[16], str_white_id[16], str_black_id[16], str_pipe_fd[16], str_ipc_pipe[16];
        snprintf(str_room_id, sizeof(str_room_id), "%d", room_id);
        snprintf(str_white_id, sizeof(str_white_id), "%d", data->game_info.white_id);
        snprintf(str_black_id, sizeof(str_black_id), "%d", data->game_info.black_id);
        snprintf(str_pipe_fd, sizeof(str_pipe_fd), "%d", pipefd[1]);
        snprintf(str_ipc_pipe, sizeof(str_ipc_pipe), "%d", cw->ipc_pipe[1]);

        char *args[] = {
            "./gameroom",
            str_room_id,
            str_white_id,
            str_black_id,
            str_pipe_fd,
            str_ipc_pipe,
            NULL
        };

        execv(args[0], args);

        // Si execv échoue
        LOG("ERREUR FATALE: execv a échoué.");
        exit(EXIT_FAILURE);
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
        cw->socket = -1;
    }

    if (cw->ipc_pipe[0] > 0) {
        close(cw->ipc_pipe[0]);
        cw->ipc_pipe[0] = -1;
    }
    if (cw->ipc_pipe[1] > 0) {
        close(cw->ipc_pipe[1]);
        cw->ipc_pipe[1] = -1;
    }

    gameroom_manager_free(&cw->gameroom_manager);
}