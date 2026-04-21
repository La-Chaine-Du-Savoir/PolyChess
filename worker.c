#include "chessWorker.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <pthread.h>


static chessWorker worker;

void close_all() {
    printf("\nNettoyage et fermeture du Worker...\n");
    chess_worker_free(&worker);
    exit(EXIT_SUCCESS);
}

void term(int signum) {
    printf("\nSignal %d reçu. Fermeture du worker.\n", signum);
    close_all();
}

/**
 * @brief Thread d'arrière-plan chargé d'attendre la fin des processus fils (GameRooms).
 */
static void* worker_reaper_thread_func(void* arg) {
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
static void* worker_reports_thread_func(void* arg) {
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

int main(int argc, char *argv[]) {
    int worker_port = 0;
    int server_port = 8080;
    char server_ip[INET_ADDRSTRLEN] = "127.0.0.1";

    for (int i = 1; i < argc; i += 2) {

        if (i + 1 >= argc) {
            fprintf(stderr, "Erreur : Valeur manquante pour l'option '%s'.\n", argv[i]);
            return EXIT_FAILURE;
        }

        if (strcmp(argv[i], "-p") == 0) {
            worker_port = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "-sp") == 0) {
            server_port = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "-si") == 0) {
            strncpy(server_ip, argv[i + 1], INET_ADDRSTRLEN - 1);
            server_ip[INET_ADDRSTRLEN - 1] = '\0';
        }
        else {
            fprintf(stderr, "Erreur : Option inconnue '%s'\n", argv[i]);
            fprintf(stderr, "Usage: %s [-p port] [-sp server_port] [-si server_ip]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    printf("INITIALISATION DU WORKER\n");

    // Initialisation du worker (bind, listen, et lance le Reaper Thread)
    if (!chess_worker_init(&worker, worker_port, server_ip, server_port)) {
        fprintf(stderr, "Erreur lors de l'initialisation du Worker.\n");
        return EXIT_FAILURE;
    }

    struct sigaction sa;
    sa.sa_handler = term;
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    // Déclaration auprès du serveur principal
    if (!chess_worker_declare_to_server(&worker)) {
        LOG("Impossible de se déclarer auprès du serveur.");
        close_all();
        exit(EXIT_FAILURE);
    }

    printf("Worker prêt. Écoute sur le port %d. En attente d'ordres...\n", ntohs(worker.address.sin_port));
    printf("-------------------------------------------\n");

    // Lancement du thread IPC
    pthread_t ipc_tid;
    if (pthread_create(&ipc_tid, NULL, worker_reports_thread_func, (void*)&worker) != 0) {
        LOG("Erreur : Impossible de créer le thread IPC");
        return false;
    }
    pthread_detach(ipc_tid);

    // Lancement du thread Reaper
    pthread_t reaper_tid;
    if (pthread_create(&reaper_tid, NULL, worker_reaper_thread_func, (void*)&worker) != 0) {
        LOG("Erreur: Impossible de créer le reaper thread");
        return false;
    }
    pthread_detach(reaper_tid);

    socklen_t addr_len = sizeof(struct sockaddr_in);

    while (1) {
        chessRequest request;
        chessResponse response = {0};

        int server_socket = chess_worker_accept_request(&worker, &request, &addr_len);

        if (server_socket < 0) {
            continue; // Erreur réseau passagère, on attend la connexion suivante
        }

        chess_worker_process_request(&worker, &request, &response);
        send(server_socket, &response, sizeof(chessResponse), MSG_NOSIGNAL);
        close(server_socket);
    }
}