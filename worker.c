#include "chessWorker.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "utils.h" // Supposé contenir LOG, CHECK_NULL, etc.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <signal.h>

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

int main(int argc, char *argv[]) {
    int worker_port = 0;
    int server_port = 8080;
    char server_ip[INET_ADDRSTRLEN] = "127.0.0.1";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            worker_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-sp") == 0 && i + 1 < argc) {
            server_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-si") == 0 && i + 1 < argc) {
            strncpy(server_ip, argv[++i], INET_ADDRSTRLEN - 1);
            server_ip[INET_ADDRSTRLEN - 1] = '\0';
        }
    }

    printf("INITIALISATION DU WORKER\n");

    // Initialisation du worker (qui va aussi lancer le Reaper Thread)
    if (!chess_worker_init(&worker, worker_port, server_ip, server_port)) {
        fprintf(stderr, "Erreur lors de l'initialisation du Worker.\n");
        return EXIT_FAILURE;
    }

    // Gestion des signaux pour quitter proprement
    signal(SIGTERM, term);
    signal(SIGINT, term);

    // Déclaration auprès du serveur principal
    if (!chess_worker_declare_to_server(&worker)) {
        LOG("Impossible de se déclarer auprès du serveur.");
        close_all();
    }

    printf("Worker prêt. En attente d'ordres du serveur principal...\n");
    printf("-------------------------------------------\n");

    socklen_t addr_len = sizeof(struct sockaddr_in);
    chessRequest request;
    while (1) {
        chessResponse response = {0};

        int client_socket = chess_worker_accept_request(&worker, &request, &addr_len);
        if (client_socket < 0) {
            continue;
        }

        chess_worker_process_request(&worker, &request, &response);

        send(client_socket, &response, sizeof(chessResponse), MSG_NOSIGNAL);

        close(client_socket);
    }

    return 0;
}