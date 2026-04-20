#include "gameRoom.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "utils.h"

#include "include/gameRoom.h"


int main(int argc, char *argv[]) {
    // Vérification du nombre d'arguments
    // argv[0] = "worker_gameroom", argv[1] = room_id, argv[2] = white_id, etc.
    if (argc < 5) {
        fprintf(stderr, "Usage: %s <room_id> <white_id> <black_id> <init_pipe_fd>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Récupération des données
    int room_id = atoi(argv[1]);
    int white_id = atoi(argv[2]);
    int black_id = atoi(argv[3]);
    int init_pipe_fd = atoi(argv[4]);
    int ipc_pipe_fd = atoi(argv[5]);


    LOG("ETAPE 1 : GameRoom [%d] binaire démarré (White: %d, Black: %d)", room_id, white_id, black_id);

    // Initialisation
    GameRoom game_room;
    LOG("ETAPE 2 : Appel de gameroom_init()...");
    gameroom_init(&game_room, white_id, black_id);
    game_room.game_room_id = room_id;

    LOG("ETAPE 3 : gameroom_init() a survécu ! Extraction de l'adresse...");

    // Récupération de l'adresse (celle avec les ports générés)
    struct sockaddr_in gameroom_addr = game_room.address;

    LOG("ETAPE 4 : Envoi des données dans le pipe FD %d...", init_pipe_fd);
    // Envoi de l'adresse au Worker père via le pipe hérité
    ssize_t bytes_written = write(init_pipe_fd, &gameroom_addr, sizeof(gameroom_addr));
    
    LOG("ETAPE 5 : Bytes écrits : %zd / %zu", bytes_written, sizeof(gameroom_addr));
    close(init_pipe_fd);

    if (bytes_written != sizeof(gameroom_addr)) {
        LOG("ERREUR FATALE : Échec de l'écriture dans le pipe.");
        gameroom_terminate(&game_room);
        return EXIT_FAILURE;
    }

    LOG("ETAPE 6 : Lancement de gameroom_run()...");
    terminateGameRoomRequestContent final_report;
    final_report.game_id = room_id;

    // Boucle de jeu
    if (gameroom_run(&game_room))
    {
        final_report.termination_type = GAME_FINISHED;
        final_report.winner_id = game_room.winner_id;
    }
    else
    {
        final_report.termination_type = game_room.player_connected_counter < 2 ? PLAYER_NOT_CONNECTED : GAMEROOM_FAILURE;
        final_report.winner_id = -1;
    }

    // On glisse le rapport dans le tuyau vers le Worker
    LOG("ETAPE 7 : Fin de partie. Envoi du rapport IPC...");
    write(ipc_pipe_fd, &final_report, sizeof(terminateGameRoomRequestContent));
    close(ipc_pipe_fd);

    gameroom_terminate(&game_room);
    LOG("ETAPE 8 : Fermeture propre de la GameRoom.");
    return EXIT_SUCCESS;
}
