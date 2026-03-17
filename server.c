#include "chessServer.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>


static chessServer server;
static pthread_t *threads = NULL;
static int worker_count = -1;

void *request_handler(){

}

void close_all(){
    if(threads != NULL){
        for(int i=0; i<worker_count; i++){
            pthread_join(threads[i], NULL);
        }
    }
    free(threads);
    chess_server_free(&server);
}

void *term(){
    printf("Fermeture du serveur\n");
    close_all();
}

int main(int argc, char *argv[]) {
    int port = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            worker_count = atoi(argv[++i])-1;
        }

        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
        }
    }

    if( worker_count == -1 || port == -1){
        printf("You need to specify the following arguments : -n {worker_count} -p {port}\n");
    }

    chess_server_init(&server, port, "users.data");

    threads = CHECK_NULL(malloc(sizeof(pthread_t)*worker_count), 
        "Une erreur est survenu lors de l'allocation de la mémoire de stockage des threads");

    for(int i=0; i< worker_count; i++){
        pthread_create(threads[i], NULL, request_handler, NULL);
    }

    signal(SIGTERM, term);

    request_handler();
    
    close_all();
    return 0;
}
