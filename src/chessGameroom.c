#include "chessGameroom.h"
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/select.h>

#include "chessBoard.h"

#define SELECT_WAITING_TIME 15

void gameroom_socket_init(GameRoom *game_room) {
    const int dS = CHECK(socket(PF_INET, SOCK_STREAM, 0), "gameroom socket creation failed");
    struct sockaddr_in ad;
    ad.sin_family = AF_INET;
    ad.sin_addr.s_addr = INADDR_ANY ;
    ad.sin_port = htons(0) ;
    CHECK(bind(dS, (struct sockaddr*)&ad, sizeof(ad)), "gameroom socket bind failed");
    socklen_t len = sizeof(ad);
    CHECK(getsockname(dS, (struct sockaddr *)&ad, &len), "gameroom getsockname failed");
    game_room->address = ad;
    game_room->socket = dS;
    CHECK(listen(game_room->socket, 7), "gameroom socket listen failed") ;
}

void gameroom_udp_socket_init(int *udp_socket, struct sockaddr_in *udp_address, const char *error_msg) {
    int sock = CHECK(socket(PF_INET, SOCK_DGRAM, 0), error_msg);

    struct sockaddr_in ad;
    memset(&ad, 0, sizeof(ad));
    ad.sin_family = AF_INET;
    ad.sin_addr.s_addr = INADDR_ANY;
    ad.sin_port = htons(0);

    CHECK(bind(sock, (struct sockaddr*)&ad, sizeof(ad)), "UDP bind failed");

    socklen_t len = sizeof(ad);
    CHECK(getsockname(sock, (struct sockaddr *)&ad, &len), "UDP getsockname failed");

    *udp_socket = sock;
    *udp_address = ad;
}

void gameroom_init(GameRoom *game_room, Game *game_info) {
    memset(game_room, 0, sizeof(GameRoom));
    game_room->board = malloc(sizeof(ChessBoard));
    if (game_room->board == NULL) {
        LOG("ERREUR FATALE : Allocation mémoire du plateau échouée !");
        exit(EXIT_FAILURE);
    }
    board_setup_classic(game_room->board);

    game_room->chess_history = malloc(sizeof(ChessHistory));
    if (game_room->chess_history == NULL) {
        LOG("ERREUR FATALE : Allocation mémoire de l'historique échouée !");
        free(game_room->board);
        exit(EXIT_FAILURE);
    }


    chess_history_init(game_room->chess_history, game_info->white_id,game_info->white_username ,game_info->black_id, game_info->black_username);

    game_room->game_room_id = game_info->id;
    game_room->white_player_id = game_info->white_id;
    game_room->black_player_id = game_info->black_id;
    game_room->winner_id = -1;

    game_room->is_running = false;
    game_room->player_connected_counter = 0;
    // Liste dynamique des joueurs / spectateurs
    if (!list_init(&game_room->viewers, sizeof(ViewerInfo))) {
        LOG("ERREUR FATALE : Initialisation de la liste viewers échouée !");
        gameroom_terminate(game_room);
        exit(EXIT_FAILURE);
    }
    CHECK(pthread_mutex_init(&game_room->mutex, NULL), "Gameroom mutex init failed");

    // Initilisation des sockets
    game_room->player_connected_counter = 0;

    // Sockets TCP et UDP
    gameroom_socket_init(game_room);
    gameroom_udp_socket_init(&game_room->chat_udp_socket, &game_room->chat_broadcast_addr, "Chat UDP socket creation failed");
    gameroom_udp_socket_init(&game_room->board_udp_socket, &game_room->board_broadcast_addr, "Board UDP socket creation failed");
}

void gameroom_terminate(GameRoom *game_room) {
    CHECK(pthread_mutex_destroy(&game_room->mutex),"gameroom mutex destroy failed");
    list_free(&game_room->viewers);
    if(game_room->socket > -1) CHECK(close(game_room->socket), "gameroom socket closing failed");
    if(game_room->chat_udp_socket > -1) CHECK(close(game_room->chat_udp_socket),"gameroom chat UDP socket closing failed");
    if(game_room->board_udp_socket > -1) CHECK(close(game_room->board_udp_socket),"gameroom board UDP socket closing failed");

    // Nettoyage de la mémoire qu'on a allouée dans le init
    if (game_room->board != NULL) {
        free(game_room->board);
        game_room->board = NULL;
    }

    if (game_room->chess_history != NULL) {
        free(game_room->chess_history);
        game_room->chess_history = NULL;
    }
}

bool gameroom_add_viewer(GameRoom* game_room, const int* viewer_id) {
    if (gameroom_index_of_viewer(game_room, *viewer_id) != -1) return true;
    ViewerInfo new_viewer = {0};
    new_viewer.user_id = *viewer_id;
    pthread_mutex_lock(&game_room->mutex);
    bool result = list_append(&game_room->viewers, &new_viewer);
    pthread_mutex_unlock(&game_room->mutex);
    if (!result) {
        LOG("Failed to add viewer: could not append to the list");
    }
    return result;
}

bool gameroom_update_viewer(GameRoom* game_room, ViewerInfo* updated_viewer) {
    if (game_room == NULL || updated_viewer == NULL) return false;

    List *l = &game_room->viewers;
    size_t i = 0;
    bool found = false;

    while (i < l->length && !found) {
        ViewerInfo *current_viewer = (ViewerInfo *)((char *)l->tab + (i * l->element_size));

        if (current_viewer->user_id == updated_viewer->user_id) {
            *current_viewer = *updated_viewer;
            found = true;
        }

        i++;
    }

    if (!found) {
        LOG("Failed to update viewer: viewer_id %d not found", updated_viewer->user_id);
    }

    return found;
}

bool gameroom_remove_viewer(GameRoom* game_room, const int* viewer_id) {
    if (game_room == NULL || viewer_id == NULL) return false;
    pthread_mutex_lock(&game_room->mutex);
    List *l = &game_room->viewers;
    size_t i = 0;
    bool found = false;
    bool result = false;

    while (i < l->length && !found) {
        ViewerInfo *viewer = (ViewerInfo *)((char *)l->tab + (i * l->element_size));

        if (viewer->user_id == *viewer_id) {
            result = list_pop(l, NULL, (int)i);
            found = true;
        }
        i++;
    }
    pthread_mutex_unlock(&game_room->mutex);

    if (!found) {
        LOG("Failed to remove viewer: viewer_id %d not found", *viewer_id);
    }

    return result;
}

int gameroom_accept_request(GameRoom *game_room, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len){
    // Acceptation de la connexion
    int client_socket = accept(game_room->socket, client_addr, addr_len);

    if (client_socket < 0) {
        if (errno != EINTR && errno != EBADF) {
            LOG("Error accepting client connection: %s", strerror(errno));
        }
        return -1;
    }

    // Lecture de la requête
    ssize_t bytes = recv(client_socket, req, sizeof(chessRequest), MSG_WAITALL);

    if (bytes != sizeof(chessRequest)) {
        if (bytes == 0) {
            LOG("Client disconnected before sending a complete request.");
        } else {
            LOG("Incomplete request received (%zd/%zu bytes).", bytes, sizeof(chessRequest));
        }
        req->type = REQ_BAD_REQUEST;
        req->content = (chessRequestContent){0};
    }

    return client_socket;
}


int gameroom_index_of_viewer(GameRoom* game_room, int viewer_id) {
    if (game_room == NULL) return -1;

    List *l = &game_room->viewers;
    size_t i = 0;
    int found_index = -1;

    while (i < l->length && found_index == -1) {
        ViewerInfo *v = (ViewerInfo *)((char *)l->tab + (i * l->element_size));

        if (v->user_id == viewer_id) {
            found_index = (int)i;
        }
        i++;
    }

    return found_index;
}

void gameroom_register_udp_client(GameRoom *game_room, int user_id, struct sockaddr_in *client_addr, UdpChannel channel) {
    if (game_room == NULL || client_addr == NULL) return;

    pthread_mutex_lock(&game_room->mutex);
    int index = gameroom_index_of_viewer(game_room, user_id);
    if (index == -1) {
        LOG("Paquet UDP HELLO ignoré : joueur %d introuvable dans le salon", user_id);
        return;
    }

    ViewerInfo viewer;
    if (list_get(&game_room->viewers, &viewer, index)) {
        if (channel == CHANNEL_CHAT) {
            viewer.chat_udp_address = *client_addr;
            viewer.chat_ready = true;
            LOG("Canal CHAT prêt pour le joueur %d", user_id);
        }
        else if (channel == CHANNEL_BOARD) {
            viewer.board_udp_address = *client_addr;
            viewer.board_ready = true;
            LOG("Canal PLATEAU prêt pour le joueur %d", user_id);
            UdpBoardChannelPacket init_packet = {0};
            init_packet.type = UDP_TYPE_BOARD_PACKET;
            init_packet.payload.board_state.hash = calculate_board_hash(game_room->board);
            init_packet.payload.board_state.board = *game_room->board;
            sendto(game_room->board_udp_socket,
                       &init_packet,
                       sizeof(UdpBoardChannelPacket),
                       0,
                       (struct sockaddr*)&viewer.board_udp_address,
                       sizeof(viewer.board_udp_address));

        }

        list_set(&game_room->viewers, &viewer, index);
    }
    pthread_mutex_unlock(&game_room->mutex);
}


void gameroom_broadcast_chat_packet(GameRoom *game_room, const char *packet_data, size_t packet_size, int sender_id)
{
    if (game_room == NULL || packet_data == NULL) return;

    pthread_mutex_lock(&game_room->mutex);

    List *l = &game_room->viewers;
    ViewerInfo viewer;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &viewer, (int)i)) {
            if (viewer.chat_ready) {

                if (viewer.user_id == sender_id) {
                    continue;
                }

                ssize_t bytes_sent = sendto(game_room->chat_udp_socket,
                                            packet_data,
                                            packet_size,
                                            0,
                                            (struct sockaddr *)&viewer.chat_udp_address,
                                            sizeof(viewer.chat_udp_address));

                if (bytes_sent < 0) {
                    LOG("Avertissement : Échec d'envoi UDP (Chat) au joueur %d", viewer.user_id);
                }
            }
        }
    }

    pthread_mutex_unlock(&game_room->mutex);
}

// Fonction interne auxiliaire à broadcast
void gameroom_broadcast_board_packet_nolock(GameRoom *game_room)
{
    if (game_room == NULL || game_room->board == NULL) return;

    UdpBoardPayload payload;
    payload.hash = calculate_board_hash(game_room->board);
    payload.board = *game_room->board;

    UdpBoardChannelPacket packet = {0};
    packet.type = UDP_TYPE_BOARD_PACKET;
    packet.payload.board_state = payload;

    size_t data_size = sizeof(packet);

    List *l = &game_room->viewers;
    ViewerInfo viewer;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &viewer, (int)i)) {
            if (viewer.board_ready) {
                ssize_t bytes_sent = sendto(game_room->board_udp_socket,
                                            &packet,
                                            data_size,
                                            0,
                                            (struct sockaddr *)&viewer.board_udp_address,
                                            sizeof(viewer.board_udp_address));

                if (bytes_sent < 0) {
                    LOG("Avertissement : Échec d'envoi UDP (Plateau) au joueur %d", viewer.user_id);
                }
            }
        }
    }
}

void gameroom_broadcast_board_packet(GameRoom *game_room)
{
    if (game_room == NULL) return;
    pthread_mutex_lock(&game_room->mutex);
    gameroom_broadcast_board_packet_nolock(game_room);
    pthread_mutex_unlock(&game_room->mutex);
}

static void handle_join_game_room(GameRoom *game_room, const joinGameRoomRequestContent *data, chessResponse *res)
{
    // Ajout à la liste de diffusion lors de la connexion initial au salon de jeu
    res->content.join_game_content.success = gameroom_add_viewer(game_room, &data->user_id);
    res->content.join_game_content.player_color = COLOR_NONE;
    if (res->content.join_game_content.success)
    {
        if (data->user_id == game_room->white_player_id || data->user_id == game_room->black_player_id)
        {
            game_room->player_connected_counter ++;
            res->content.join_game_content.player_color = data->user_id == game_room->white_player_id ? COLOR_WHITE : COLOR_BLACK;
        }

        res->content.join_game_content.chat_udp_port = ntohs(game_room->chat_broadcast_addr.sin_port);
        res->content.join_game_content.board_udp_port = ntohs(game_room->board_broadcast_addr.sin_port);

        LOG("Joueur %d a rejoint.",
            data->user_id);

    }
    res->type = RES_JOIN_GAME_ROOM;
}

static void gameroom_broadcast_abandon_packet(GameRoom *game_room, int quitter_id, Color quitter_color) {
    if (game_room == NULL) return;

    UdpAbandonPayload payload;
    payload.quitter_id = quitter_id;
    payload.quitter_color = quitter_color;

    UdpBoardChannelPacket packet = {0};
    packet.type = UDP_TYPE_SERVER_ABANDON;
    packet.payload.abandon_payload = payload;

    pthread_mutex_lock(&game_room->mutex);

    List *l = &game_room->viewers;
    ViewerInfo viewer;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &viewer, (int)i)) {
            if (viewer.board_ready) {
                sendto(game_room->board_udp_socket,
                       &packet,
                       sizeof(UdpBoardChannelPacket),
                       0,
                       (struct sockaddr *)&viewer.board_udp_address,
                       sizeof(viewer.board_udp_address));
            }
        }
    }

    pthread_mutex_unlock(&game_room->mutex);
}

static void handle_abandon_game(GameRoom *game_room, const abandonGameRequestContent *data, chessResponse *res)
{
    pthread_mutex_lock(&game_room->mutex);
    Color quitter_color;

    if (data->user_id == game_room->white_player_id) {
        game_room->winner_id = game_room->black_player_id;
        quitter_color = COLOR_WHITE;
    }
    else if (data->user_id == game_room->black_player_id) {
        game_room->winner_id = game_room->white_player_id;
        quitter_color = COLOR_BLACK;
    }
    else {
        LOG("Avertissement : Le spectateur %d a essayé d'abandonner.", data->user_id);
        res->type = RES_BAD_REQUEST;
        pthread_mutex_unlock(&game_room->mutex);
        return;
    }

    game_room->is_running = false;
    // Abandonner au début de partie revient à un draw
    if (game_room->chess_history->count == 0) {game_room->winner_id = 0;}
    pthread_mutex_unlock(&game_room->mutex);
    gameroom_broadcast_abandon_packet(game_room, data->user_id, quitter_color);

    res->type = RES_ABANDON_GAME;
    res->content.abandon_game_content.success = true;

}

static void handle_leave_game_room(GameRoom *game_room, const leaveGameRoomRequestContent *data, chessResponse *res)
{
    if (data->user_id == game_room->white_player_id || data->user_id == game_room->black_player_id) {
        LOG("Avertissement : Un des joueurs %d a essayé d'abandonner.", data->user_id);
        res->type = RES_BAD_REQUEST;
        return;
    }

    res->type = RES_LEAVE_GAME_ROOM;
    res->content.leave_game_content.success = gameroom_remove_viewer(game_room,&data->user_id);
}

static void check_game_state(GameRoom *game_room) {
    switch (board_get_state(game_room->board)) {
        case GAME_CHECKMATE:
            game_room->winner_id = board_get_winner(game_room->board) == COLOR_WHITE ? game_room->white_player_id : game_room->black_player_id;
            break;
        case GAME_STALEMATE:
        case GAME_DRAW_50_MOVES:
            game_room->winner_id = 0;
            break;
        default:
            break;
    }
}

static void handle_move_piece(GameRoom *game_room, const movePieceRequestContent *data, chessResponse *res) {
    // Initialisation par défaut de la réponse
    res->type = RES_MOVE_PIECE;
    res->content.move_piece_content.success = false;
    res->content.move_piece_content.move_response = BAD_MOVE;

    LOG("GameRoom [%d] : Mouvement demandé : de (%d,%d) vers (%d,%d)",
        game_room->game_room_id, data->move.from.x, data->move.from.y, data->move.to.x, data->move.to.y);

    pthread_mutex_lock(&game_room->mutex);

    Color current_turn = board_get_turn(game_room->board);
    // Vérification de l'identité du joueur selon le tour
    if ((current_turn == COLOR_WHITE && data->user_id != game_room->white_player_id) ||
        (current_turn == COLOR_BLACK && data->user_id != game_room->black_player_id)) {

        LOG("GameRoom [%d] : REFUSÉ (BAD_PLAYER) - Le joueur %d n'a pas le droit de jouer pour les %s !",
            game_room->game_room_id, data->user_id, current_turn == COLOR_WHITE ? "Blancs" : "Noirs");

        res->content.move_piece_content.move_response = BAD_PLAYER;

        pthread_mutex_unlock(&game_room->mutex);
        return;
    }
    // -----------------------------------

    LOG("GameRoom [%d] : Joueur autorisé. Vérification des règles...", game_room->game_room_id);

    // Logique de mouvement
    if (board_piece_has_moves(game_room->board, data->move.from)) {
        if (board_is_valid_move(game_room->board, &data->move)) {

            int apply_result = board_apply_move(game_room->board, &data->move);
            LOG("GameRoom [%d] : Résultat de board_apply_move() = %d", game_room->game_room_id, apply_result);

            switch (apply_result) {
                case 1:
                    res->content.move_piece_content.success = true;
                    res->content.move_piece_content.move_response = MOVE_PLAYED;
                    chess_history_add_move(game_room->chess_history, &data->move);
                    LOG("GameRoom [%d] : Mouvement VALIDE et APPLIQUÉ ! Envoi du plateau...", game_room->game_room_id);

                    // On envoie manuellement le plateau après chaque coup en plus de la routine UDP
                    gameroom_broadcast_board_packet_nolock(game_room);
                    check_game_state(game_room);
                    break;
                case -2 :
                    res->content.move_piece_content.move_response = BAD_PLAYER;
                    LOG("GameRoom [%d] : Mouvement REFUSÉ (BAD_PLAYER) par apply_move", game_room->game_room_id);
                    break;
                default:
                    res->content.move_piece_content.move_response = BAD_MOVE;
                    LOG("GameRoom [%d] : Mouvement REFUSÉ (BAD_MOVE) par apply_move", game_room->game_room_id);
                    break;
            }
        } else {
            LOG("GameRoom [%d] : Mouvement REFUSÉ (board_is_valid_move = false)", game_room->game_room_id);
        }
    }
    else {
        res->content.move_piece_content.move_response = NO_MOVE;
        LOG("GameRoom [%d] : Mouvement REFUSÉ (Aucun mouvement possible pour cette pièce)", game_room->game_room_id);
    }

    // FIN DE LA SECTION CRITIQUE
    pthread_mutex_unlock(&game_room->mutex);
    LOG("GameRoom [%d] : Fin du traitement de la requête de mouvement.", game_room->game_room_id);
}

static void handle_bad_request(chessResponse *res) {
    res->type = RES_BAD_REQUEST;
}

static void handle_unsuported_action(chessResponse *res) {
    res->type = RES_UNSUPPORTED_ACTION;
}

void gameroom_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res) {
    LOG("Processing %d : %s request", req->type, request_type_to_string(req->type));

    memset(res, 0, sizeof(chessResponse));

    switch (req->type){
        case REQ_JOIN_GAME_ROOM:
            handle_join_game_room(game_room, &req->content.join_game_content, res);
            break;
        case REQ_LEAVE_GAME_ROOM:
            handle_leave_game_room(game_room, &req->content.leave_game_content, res);
            break;
        case REQ_ABANDON_GAME:
            handle_abandon_game(game_room, &req->content.abandon_game_content, res);
            break;
        case REQ_MOVE_PIECE:
            handle_move_piece(game_room, &req->content.move_piece_content, res);
            break;
        case REQ_BAD_REQUEST:
            handle_bad_request(res);
            break;
        default:
            handle_unsuported_action(res);
            break;
    }
}

bool gameroom_wait_for_players(GameRoom *game_room) {
    LOG("GameRoom [%d] : En attente des joueurs...", game_room->game_room_id);
    time_t start_time = time(NULL);

    bool wait_aborted = false;

    // La boucle s'arrête si on a nos 2 joueurs OU si on doit annuler l'attente
    while (game_room->player_connected_counter < 2 && !wait_aborted) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(game_room->socket, &readfds);

        struct timeval tv;
        tv.tv_sec = SELECT_WAITING_TIME;
        tv.tv_usec = 0;

        int activity = select(game_room->socket + 1, &readfds, NULL, NULL, &tv);

        if (activity < 0) {
            LOG("GameRoom [%d] : Erreur select() pendant l'attente.", game_room->game_room_id);
            wait_aborted = true;
        }
        else if (activity == 0) {
            // Vérification du Timeout
            if (difftime(time(NULL), start_time) > GAMEROOM_CONNECTION_TIMEOUT) {
                LOG("GameRoom [%d] : Timeout, les joueurs ne se sont pas connectés à temps.", game_room->game_room_id);
                wait_aborted = true;
            }
        }
        else if (FD_ISSET(game_room->socket, &readfds)) {
            chessRequest req;
            struct sockaddr_storage client_addr;
            socklen_t addr_len = sizeof(client_addr);

            int client_socket = gameroom_accept_request(game_room, &req, (struct sockaddr *)&client_addr, &addr_len);

            if (client_socket >= 0) {
                chessResponse res;
                gameroom_process_request(game_room, &req, &res);
                send(client_socket, &res, sizeof(chessResponse), MSG_NOSIGNAL);
                close(client_socket);
            }
        }
    }


    if (wait_aborted) {
        return false;
    }

    game_room->is_running = true;
    return true;
}

bool gameroom_run(GameRoom *game_room) {
    if (game_room == NULL) return false;

    LOG("GameRoom [%d] : Les deux joueurs sont là. La partie commence !", game_room->game_room_id);

    while (game_room->is_running && game_room->winner_id == -1) {
        chessRequest req;
        struct sockaddr_storage client_addr;
        socklen_t addr_len = sizeof(client_addr);

        int client_socket = gameroom_accept_request(game_room, &req, (struct sockaddr *)&client_addr, &addr_len);

        if (client_socket >= 0) {
            chessResponse res;
            gameroom_process_request(game_room, &req, &res);
            send(client_socket, &res, sizeof(chessResponse), MSG_NOSIGNAL);
            close(client_socket);
        } else {
            LOG("GameRoom [%d] : Erreur critique sur accept().", game_room->game_room_id);
            game_room->is_running = false;
        }
    }

    LOG("GameRoom [%d] : Fin de la boucle de jeu TCP.", game_room->game_room_id);

    // Arrêt propre pour les threads UDP
    game_room->is_running = false;

    // Retourne true si la partie a désigné un vainqueur/égalité, false si ça a crashé
    return game_room->winner_id != -1;
}