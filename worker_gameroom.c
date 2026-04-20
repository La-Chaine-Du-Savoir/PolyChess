#include "gameRoom.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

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

    LOG("GameRoom [%d] binaire démarré (White: %d, Black: %d)", room_id, white_id, black_id);

    // Initialisation
    GameRoom game_room;
    gameroom_init(&game_room, white_id, black_id);
    game_room.game_room_id = room_id;

    // Récupération de l'adresse (celle avec les ports générés)
    struct sockaddr_in gameroom_addr = game_room.address;

    // Envoi de l'adresse au Worker père via le pipe hérité
    ssize_t bytes_written = write(init_pipe_fd, &gameroom_addr, sizeof(gameroom_addr));
    close(init_pipe_fd);

    if (bytes_written != sizeof(gameroom_addr)) {
        gameroom_terminate(&game_room);
        return EXIT_FAILURE;
    }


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
    write(ipc_pipe_fd, &final_report, sizeof(terminateGameRoomRequestContent));
    close(ipc_pipe_fd);

    gameroom_terminate(&game_room);
    return EXIT_SUCCESS;
}
