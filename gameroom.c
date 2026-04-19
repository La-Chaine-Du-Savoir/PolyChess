#include "chessGameroom.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/select.h>


// --- THREAD UDP CHAT ---
void* udp_chat_thread_func(void* arg) {
    GameRoom* gr = (GameRoom*)arg;

    // Buffer assez grand pour contenir le plus gros paquet possible (UdpChatPacket)
    char buffer[512];

    while (gr->is_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(gr->chat_udp_socket, &readfds);

        // Timeout de 10 seconde. Cela permet au select() de rendre la main
        // régulièrement pour revérifier le booléen gr->is_running.
        struct timeval tv;
        tv.tv_sec = 10;
        tv.tv_usec = 0;

        int activity = select(gr->chat_udp_socket + 1, &readfds, NULL, NULL, &tv);

        // Si une donnée arrive sur le port UDP du Chat
        if (activity > 0 && FD_ISSET(gr->chat_udp_socket, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);

            ssize_t bytes_received = recvfrom(gr->chat_udp_socket, buffer, sizeof(buffer), 0,
                                              (struct sockaddr*)&client_addr, &addr_len);

            // On s'assure d'avoir au moins reçu la taille de l'Enum
            if (bytes_received >= (ssize_t)sizeof(UdpPacketType)) {

                UdpPacketType* packet_type = (UdpPacketType*)buffer;

                switch (*packet_type) {
                    case UDP_TYPE_HELLO:
                        if (bytes_received == sizeof(UdpHelloPacket)) {
                            UdpHelloPacket* hello = (UdpHelloPacket*)buffer;
                            gameroom_register_udp_client(gr, hello->user_id, &client_addr, CHANNEL_CHAT);
                        } else {
                            LOG("Paquet HELLO ignoré (taille incorrecte)");
                        }
                        break;

                    case UDP_TYPE_CHAT_MSG:
                        if (bytes_received == sizeof(UdpChatPacket)) {
                            UdpChatPacket* chat = (UdpChatPacket*)buffer;
                            gameroom_broadcast_chat_packet(gr, buffer, bytes_received, chat->sender_id);
                        } else {
                            LOG("Paquet CHAT ignoré (taille incorrecte)");
                        }
                        break;

                    default:
                        LOG("Paquet UDP inconnu reçu sur le port Chat");
                        break;
                }
            }
        }
    }

    LOG("Thread UDP Chat terminé.");
    pthread_exit(NULL);
}

// --- THREAD UDP BOARD ---
void* udp_board_thread_func(void* arg) {
    GameRoom* gr = (GameRoom*)arg;

    const int TICK_RATE_USEC = 200000;
    char buffer[256];

    while (gr->is_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(gr->board_udp_socket, &readfds);

        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = TICK_RATE_USEC;

        int activity = select(gr->board_udp_socket + 1, &readfds, NULL, NULL, &tv);

        // Si on a reçu quelque chose sur le port UDP
        if (activity > 0 && FD_ISSET(gr->board_udp_socket, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);

            // On effectue la lecture réseau ici
            ssize_t bytes_received = recvfrom(gr->board_udp_socket, buffer, sizeof(buffer), 0,
                                              (struct sockaddr*)&client_addr, &addr_len);

            if (bytes_received == sizeof(UdpHelloPacket)) {
                UdpHelloPacket* hello = (UdpHelloPacket*)buffer;

                gameroom_register_udp_client(gr, hello->user_id, &client_addr, CHANNEL_BOARD);
            }
            else if (bytes_received > 0) {
                LOG("Paquet UDP Plateau ignoré (taille incorrecte : %zd octets)", bytes_received);
            }
        }

        broadcast_board(gr);
    }

    LOG("Thread UDP Board terminé.");
    pthread_exit(NULL);
}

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

    bool game_finished = false;

    // Phase de Lobby (Bloque jusqu'à 2 joueurs ou Timeout)
    if (gameroom_wait_for_players(&game_room)) {

        LOG("GameRoom [%d] : Lancement des threads UDP...", room_id);

        // Lancement des threads de diffusion
        pthread_t chat_tid, board_tid;
        if (pthread_create(&chat_tid, NULL, udp_chat_thread_func, &game_room) != 0) {
            LOG("Erreur fatale: Impossible de lancer le thread Chat");
        }

        if (pthread_create(&board_tid, NULL, udp_board_thread_func, &game_room) != 0) {
            LOG("Erreur fatale: Impossible de lancer le thread Board");
        }

        game_finished = gameroom_run(&game_room);

        LOG("Attente de la fermeture des canaux UDP...");
        pthread_join(chat_tid, NULL);
        pthread_join(board_tid, NULL);
        LOG("Canaux UDP fermés.");
    }


    terminateGameRoomRequestContent final_report;
    final_report.game_id = room_id;

    // Boucle de jeu
    if (game_finished)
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
