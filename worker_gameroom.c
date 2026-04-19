#include "gameRoom.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "include/gameRoom.h"


// --- THREAD UDP CHAT ---
void* udp_chat_thread_func(void* arg) {
    GameRoom* gr = (GameRoom*)arg;

    // Un buffer assez grand pour recevoir n'importe quel type de paquet
    char buffer[1024];

    while (gr->winner_id == -1) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(gr->chat_udp_socket, &readfds);

        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;

        int activity = select(gr->chat_udp_socket + 1, &readfds, NULL, NULL, &tv);

        if (activity > 0 && FD_ISSET(gr->chat_udp_socket, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);

            ssize_t bytes_received = recvfrom(gr->chat_udp_socket, buffer, sizeof(buffer), 0,
                                              (struct sockaddr*)&client_addr, &addr_len);

            if (bytes_received >= sizeof(UdpPacketType)) {
                UdpPacketType* packet_type = (UdpPacketType*)buffer;

                // 3. Routage selon le type
                if (*packet_type == UDP_TYPE_HELLO && bytes_received == sizeof(UdpHelloPacket)) {
                    UdpHelloPacket* hello = (UdpHelloPacket*)buffer;

                    // TODO: Tu vas devoir modifier un peu ta fonction gameroom_handle_udp_hello
                    // pour lui passer hello->user_id et client_addr au lieu qu'elle fasse
                    // elle-même le recvfrom.
                    gameroom_register_udp_client(gr, hello->user_id, &client_addr, CHANNEL_CHAT);

                }
                else if (*packet_type == UDP_TYPE_CHAT_MSG && bytes_received == sizeof(UdpChatPacket)) {
                    UdpChatPacket* chat_msg = (UdpChatPacket*)buffer;

                    // TODO: Ton ancienne broadcast_message prenait un char*.
                    // Maintenant, il vaut mieux lui passer le UdpChatPacket complet (buffer)
                    // pour le renvoyer tel quel à tous les viewers (sauf à l'expéditeur si tu veux).
                    broadcast_chat_packet(gr, buffer, bytes_received, chat_msg->sender_id);
                }
            }
        }
    }
    LOG("Thread UDP Chat terminé.");
    return NULL;
}

// --- THREAD UDP BOARD ---
void* udp_board_thread_func(void* arg) {
    GameRoom* gr = (GameRoom*)arg;

    const int TICK_RATE_USEC = 200000;
    char buffer[256];

    while (gr->winner_id == -1) {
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
