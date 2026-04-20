#include "chessServer.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>


static chessServer server;
static pthread_t *threads = NULL;
static int worker_count = 4; // Par défaut, on crée 4 workers (5 threads au total avec le thread principal)

void *request_handler(){
    // Variables nécessaires à la connexion avec le client
    int client_socket;
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    // Variables nécessaires à la réception et l'envoie de requêtes au client
    chessRequest request;
    chessResponse response;
    while(1){
        // Réception de la requête du client
        addr_len = sizeof(client_addr);
        client_socket = chess_server_accept_request(&server, &request, (struct sockaddr*) &client_addr, &addr_len);
        if(client_socket < 0){
            continue;
        }
        
        chess_server_process_request(&server, (struct sockaddr_storage *) &client_addr, &request, &response);

        send(client_socket, &response, sizeof(response), MSG_NOSIGNAL);

        close(client_socket);
    }
}

void close_all(){
    if(threads != NULL){
        for(int i=0; i<worker_count; i++){
            pthread_cancel(threads[i]);
        }
    }
    free(threads);
    chess_server_free(&server);
    exit(EXIT_SUCCESS);
}

void term(){
    printf("Fermeture du serveur\n");
    close_all();
}

int main(int argc, char *argv[]) {
    int port = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            worker_count = atoi(argv[++i])-1;
        }

        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
        }
    }

    chess_server_init(&server, port, "users.data", "histories.data");

    printf("Serveur d'échecs initialisé.\n");
    printf("Écoute sur l'adresse : %s\n", inet_ntoa(server.address.sin_addr));
    printf("Port : %d\n", ntohs(server.address.sin_port));
    printf("Nombre de workers : %d\n", worker_count + 1);
    printf("-------------------------------------------\n");

    LOG("Server ready to accept connections.");

    threads = CHECK_NULL(malloc(sizeof(pthread_t)*worker_count), 
        "Une erreur est survenu lors de l'allocation de la mémoire de stockage des threads");

    for(int i=0; i< worker_count; i++){
        pthread_create(&threads[i], NULL, request_handler, NULL);
    }

    signal(SIGTERM, term);
    signal(SIGINT, term);

    request_handler();
    return 0;
}
