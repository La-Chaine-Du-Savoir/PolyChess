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

        gameroom_broadcast_board_packet(gr);
    }

    LOG("Thread UDP Board terminé.");
    pthread_exit(NULL);
}

int main(int argc, char *argv[]) {
    // Vérification du nombre d'arguments
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <game_info_pipe_fd> <gameroom_init_pipe_fd> <game_report_pipe_fd>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Récupération des descripteurs
    int game_info_pipe_fd = atoi(argv[1]);
    int gameroom_init_pipe_fd = atoi(argv[2]);
    int game_report_pipe_fd = atoi(argv[3]);

    Game game_info;
    ssize_t bytes_read = read(game_info_pipe_fd, &game_info, sizeof(Game));
    close(game_info_pipe_fd);

    if (bytes_read != sizeof(Game)) {
        LOG("Erreur fatale : Impossible de lire la structure Game depuis le Worker.");
        return EXIT_FAILURE;
    }

    LOG("ETAPE 1 : GameRoom [%d] binaire démarré (White: %d, Black: %d)", game_info.id, game_info.white_id, game_info.black_id);

    // Initialisation
    GameRoom game_room;
    LOG("ETAPE 2 : Appel de gameroom_init()...");
    gameroom_init(&game_room, &game_info);

    LOG("ETAPE 3 : gameroom_init() a survécu ! Extraction de l'adresse...");
    struct sockaddr_in gameroom_addr = game_room.address;

    LOG("ETAPE 4 : Envoi des données dans le pipe FD %d...", gameroom_init_pipe_fd);
    ssize_t bytes_written = write(gameroom_init_pipe_fd, &gameroom_addr, sizeof(gameroom_addr));

    LOG("ETAPE 5 : Bytes écrits : %zd / %zu", bytes_written, sizeof(gameroom_addr));
    close(gameroom_init_pipe_fd);

    if (bytes_written != sizeof(gameroom_addr)) {
        LOG("ERREUR FATALE : Échec de l'écriture dans le pipe.");
        gameroom_terminate(&game_room);
        return EXIT_FAILURE;
    }

    bool game_finished = false;

    LOG("ETAPE 6 : Attente des joueurs (Phase Lobby)...");
    if (gameroom_wait_for_players(&game_room)) {

        LOG("ETAPE 6.1 : Les joueurs sont là. Lancement des threads UDP...");
        pthread_t chat_tid, board_tid;
        if (pthread_create(&chat_tid, NULL, udp_chat_thread_func, &game_room) != 0) {
            LOG("ERREUR FATALE : Impossible de lancer le thread Chat");
        }
        if (pthread_create(&board_tid, NULL, udp_board_thread_func, &game_room) != 0) {
            LOG("ERREUR FATALE : Impossible de lancer le thread Board");
        }

        LOG("ETAPE 6.2 : Lancement de la boucle de jeu TCP (gameroom_run)...");
        game_finished = gameroom_run(&game_room);

        LOG("ETAPE 6.3 : Fin TCP. Attente de la fermeture des canaux UDP...");
        pthread_join(chat_tid, NULL);
        pthread_join(board_tid, NULL);
        LOG("Canaux UDP fermés.");
    }

    LOG("ETAPE 7 : Fin de partie. Préparation du rapport IPC...");
    declareEndGameRequestContent end_report;
    end_report.game_id = game_room.game_room_id;

    if (game_finished) {
        if (game_room.winner_id == 0)
        {
            chess_history_set_result(game_room.chess_history, DRAW);
        }
        else if (game_room.winner_id == game_room.white_player_id)
        {
            chess_history_set_result(game_room.chess_history, WHITE_WINS);
        }
        else
        {
            chess_history_set_result(game_room.chess_history, BLACK_WINS);
        }

        end_report.winner_id = game_room.winner_id;

    } else {
        chess_history_set_result(game_room.chess_history, CANCELED);
        end_report.winner_id = -1;
    }

    end_report.history = *game_room.chess_history;

    write(game_report_pipe_fd, &end_report, sizeof(declareEndGameRequestContent));
    close(game_report_pipe_fd);

    gameroom_terminate(&game_room);
    LOG("ETAPE 8 : Fermeture propre de la GameRoom.");
    return EXIT_SUCCESS;
}
