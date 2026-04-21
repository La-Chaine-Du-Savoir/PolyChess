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
            int room_id = gameroom_manager_remove(&cw->gameroom_manager, pid);

            if (WIFEXITED(status)) {
                LOG("La GameRoom %d s'est arrêtée proprement.", pid);
            } else if (WIFSIGNALED(status)) {
                LOG("Alerte : La GameRoom %d a crashé.", pid);
                // Prévenir le serveur du crash
                chessRequest req;
                chessResponse res;
                memset(&req, 0, sizeof(chessRequest));
                req.type = REQ_DECLARE_END_GAME;
                req.content.declare_end_game_content.game_id = room_id;
                req.content.declare_end_game_content.history.result = CANCELED;
                req.content.declare_end_game_content.winner_id = -1;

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
    declareEndGameRequestContent report;

    LOG("Thread IPC démarré. En attente des rapports de GameRooms...");

    while (read(cw->game_report_pipe[0], &report, sizeof(declareEndGameRequestContent)) > 0) {
        LOG("Rapport IPC reçu de la GameRoom [%d]. Raison: %d, Gagnant: %d",
            report.game_id, report.history.result, report.winner_id);

        chessRequest req;
        chessResponse res;
        memset(&req, 0, sizeof(chessRequest));

        req.type = REQ_DECLARE_END_GAME;
        req.content.declare_end_game_content = report;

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
    if (pipe(cw->game_report_pipe) == -1) {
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

    int gameroom_init_pipe[2];
    CHECK(pipe(gameroom_init_pipe),"Erreur: Impossible de créer le pipe (gameroom init).");
    int game_info_pipe[2];
    CHECK(pipe(game_info_pipe), "Erreur: Impossible de créer le pipe (game info).");
    pid_t pid = fork();

    if (pid < 0) {
        LOG("Erreur: Impossible de fork.");
        close(gameroom_init_pipe[0]);
        close(gameroom_init_pipe[1]);
    }
    // === Initialisation d'un worker_gameroom ===
    else if (pid == 0) {
        close(gameroom_init_pipe[0]);
        close(game_info_pipe[1]);
        close(cw->game_report_pipe[0]);
        close(cw->socket);

        char str_game_info_pipe[16], str_gameroom_init_pipe[16], str_game_report_pipe[16];
        snprintf(str_game_info_pipe, sizeof(str_game_info_pipe), "%d", game_info_pipe[0]);
        snprintf(str_gameroom_init_pipe, sizeof(str_gameroom_init_pipe), "%d", gameroom_init_pipe[1]);
        snprintf(str_game_report_pipe, sizeof(str_game_report_pipe), "%d", cw->game_report_pipe[1]);

        char *args[] = {
            "./build/gameroom",
            str_game_info_pipe,
            str_gameroom_init_pipe,
            str_game_report_pipe,
            NULL
        };

        execv(args[0], args);

        // Si execv échoue
        LOG("ERREUR FATALE: execv a échoué.");
        exit(EXIT_FAILURE);
    }
    else {
        close(gameroom_init_pipe[1]);
        close(game_info_pipe[0]);

        write(game_info_pipe[1], &data->game_info, sizeof(Game));
        close(game_info_pipe[1]);

        struct sockaddr_in gameroom_addr;
        ssize_t bytes_read = read(gameroom_init_pipe[0], &gameroom_addr, sizeof(gameroom_addr));
        close(gameroom_init_pipe[0]);

        if (bytes_read == sizeof(gameroom_addr)) {
            GameRoomInfo game_room_info = {
                .game_room_id = data->game_info.id,
                .pid = pid
            };
            gameroom_manager_add_gameroom(&cw->gameroom_manager, &game_room_info);

            res->type = RES_CREATE_GAMEROOM;
            res->content.create_game_content.success = true;
            res->content.create_game_content.port = gameroom_addr.sin_port;

            LOG("GameRoom [%d] créée avec succès (PID: %d).", data->game_info.id, pid);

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

    if (cw->game_report_pipe[0] > 0) {
        close(cw->game_report_pipe[0]);
        cw->game_report_pipe[0] = -1;
    }
    if (cw->game_report_pipe[1] > 0) {
        close(cw->game_report_pipe[1]);
        cw->game_report_pipe[1] = -1;
    }

    gameroom_manager_free(&cw->gameroom_manager);
}