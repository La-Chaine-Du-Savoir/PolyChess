#include "chessWorker.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/types.h>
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