#include "gameRoom.h"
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

void gameroom_init(GameRoom *game_room, int white_player_id, int black_player_id) {
    memset(game_room, 0, sizeof(GameRoom));
    game_room->board = malloc(sizeof(ChessBoard));
    if (game_room->board == NULL) {
        LOG("ERREUR FATALE : Allocation mémoire du plateau échouée !");
        exit(EXIT_FAILURE);
    }
    board_setup_classic(game_room->board);
    // Liste dynamique des joueurs / spectateurs
    if (!list_init(&game_room->viewers, sizeof(ViewerInfo))) {
        LOG("ERREUR FATALE : Initialisation de la liste viewers échouée !");
        exit(EXIT_FAILURE);
    }
    game_room->white_player_id = white_player_id;
    game_room->black_player_id = black_player_id;
    game_room->winner_id = -1;
    game_room->player_connected_counter = 0;

    // Sockets TCP et UDP
    gameroom_socket_init(game_room);

    gameroom_udp_socket_init(&game_room->chat_udp_socket, &game_room->chat_broadcast_addr, "Chat UDP socket creation failed");
    gameroom_udp_socket_init(&game_room->board_udp_socket, &game_room->board_broadcast_addr, "Board UDP socket creation failed");
}

void gameroom_terminate(GameRoom *game_room) {
    if(game_room->socket > -1) CHECK(close(game_room->socket), "gameroom socket closing failed");
    if(game_room->chat_udp_socket > -1) CHECK(close(game_room->chat_udp_socket),"gameroom chat UDP socket closing failed");
    if(game_room->board_udp_socket > -1) CHECK(close(game_room->board_udp_socket),"gameroom board UDP socket closing failed");

    // Nettoyage de la mémoire qu'on a allouée dans le init 
    list_free(&game_room->viewers);
    if (game_room->board != NULL) {
        free(game_room->board);
        game_room->board = NULL;
    }
}

bool gameroom_add_viewer(GameRoom* game_room, const int* viewer_id) {
    if (gameroom_index_of_viewer(game_room, *viewer_id) != -1) return true;
    ViewerInfo new_viewer = {0};
    new_viewer.user_id = *viewer_id;
    bool result = list_append(&game_room->viewers, &new_viewer);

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

void gameroom_handle_udp_hello(GameRoom *game_room, int udp_socket, UdpChannel channel) {
    if (game_room == NULL || udp_socket < 0) return;

    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    UdpHelloPacket hello_pkt;

    ssize_t bytes_received = CHECK(recvfrom(udp_socket, &hello_pkt, sizeof(hello_pkt), 0,
                                      (struct sockaddr*)&client_addr, &addr_len), "UDP port recvfrom failed");

    if (bytes_received == sizeof(UdpHelloPacket)) {
        int index = CHECK(gameroom_index_of_viewer(game_room, hello_pkt.user_id),"Paquet HELLO ignoré : joueur introuvable (index -1)");

        ViewerInfo viewer;
        if (list_get(&game_room->viewers, &viewer, index)) {
            if (channel == CHANNEL_CHAT) {
                viewer.chat_udp_address = client_addr;
                viewer.chat_ready = true;
                LOG("Canal CHAT prêt pour le joueur %d", viewer.user_id);
            }
            else if (channel == CHANNEL_BOARD) {
                viewer.board_udp_address = client_addr;
                viewer.board_ready = true;
                LOG("Canal PLATEAU prêt pour le joueur %d", viewer.user_id);
            }

            list_set(&game_room->viewers, &viewer, index);
        }
        else {
            LOG("Failed to find a viewer with index %d", index);
        }
    } else if (bytes_received > 0) {
        LOG("Paquet UDP ignoré (taille incorrecte)");
    }
}


static void broadcast_message(GameRoom *game_room, char *msg)
{
    if (game_room == NULL || msg == NULL) return;

    size_t msg_len = strlen(msg);
    List *l = &game_room->viewers;
    ViewerInfo viewer;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &viewer, (int)i)) {
            if (viewer.chat_ready) {
                ssize_t bytes_sent = sendto(game_room->chat_udp_socket, msg, msg_len, 0,
                                            (struct sockaddr *)&viewer.chat_udp_address,
                                            sizeof(viewer.chat_udp_address));

                if (bytes_sent < 0) {
                    LOG("Avertissement : Échec d'envoi UDP (Chat) au joueur %d", viewer.user_id);
                }
            }
        }
    }
}


static void broadcast_board(GameRoom *game_room)
{
    if (game_room == NULL || game_room->board == NULL) return;

    size_t data_size = sizeof(ChessBoard);

    List *l = &game_room->viewers;
    ViewerInfo viewer;

    for (size_t i = 0; i < l->length; i++) {
        if (list_get(l, &viewer, (int)i)) {
            if (viewer.board_ready) {
                ssize_t bytes_sent = sendto(game_room->board_udp_socket,
                                            game_room->board,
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

static void handle_join_game_room(GameRoom *game_room, const joinGameRoomRequestContent *data, chessResponse *res)
{
    // Ajout à la liste de diffusion lors de la connexion initial au salon de jeu
    res->content.join_game_content.success = gameroom_add_viewer(game_room, &data->user_id);

    if (res->content.join_game_content.success)
    {
        if (data->user_id == game_room->white_player_id || data->user_id == game_room->black_player_id)
        {
            game_room->player_connected_counter ++;
        }

        res->content.join_game_content.chat_udp_port = ntohs(game_room->chat_broadcast_addr.sin_port);
        res->content.join_game_content.board_udp_port = ntohs(game_room->board_broadcast_addr.sin_port);

        LOG("Joueur %d a rejoint. Ports assignés -> ChatUDP:%d, BoardUDP:%d",
            data->user_id,
            res->content.join_game_content.chat_udp_port,
            res->content.join_game_content.board_udp_port);

    }
    res->type = RES_JOIN_GAME_ROOM;
}

static void handle_abandon_game(GameRoom *game_room, const abandonGameRequestContent *data, chessResponse *res)
{
    if (data->user_id == game_room->white_player_id) {
        game_room->winner_id = game_room->black_player_id;
    }
    else if (data->user_id == game_room->black_player_id) {
        game_room->winner_id = game_room->white_player_id;
    }
    else {
        LOG("Avertissement : Le spectateur %d a essayé d'abandonner.", data->user_id);
        res->type = RES_BAD_REQUEST;
        return;
    }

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
    res->type = RES_MOVE_PIECE;
    res->content.move_piece_content.success = false;
    res->content.move_piece_content.move_response = BAD_MOVE;
    // --- CORRECTION DU FREAKY FRIDAY ---
    Color current_turn = board_get_turn(game_room->board);
    
    // Si c'est au tour des Blancs mais que le joueur n'est pas le joueur Blanc
    if (current_turn == COLOR_WHITE && data->user_id != game_room->white_player_id) {
        res->content.move_piece_content.move_response = BAD_PLAYER;
        return;
    }
    // Si c'est au tour des Noirs mais que le joueur n'est pas le joueur Noir
    if (current_turn == COLOR_BLACK && data->user_id != game_room->black_player_id) {
        res->content.move_piece_content.move_response = BAD_PLAYER;
        return;
    }
    // -----------------------------------

    if (board_piece_has_moves(game_room->board, data->move.from)) {
        if (board_is_valid_move(game_room->board, &data->move)) {
            switch (board_apply_move(game_room->board, &data->move)) {
                case 1:
                    res->content.move_piece_content.success = true;
                    res->content.move_piece_content.move_response = MOVE_PLAYED;
                    broadcast_board(game_room);
                    check_game_state(game_room);
                    break;
                case -2 :
                    res->content.move_piece_content.move_response = BAD_PLAYER;
                    break;
                default:
                    res->content.move_piece_content.move_response = BAD_MOVE;
                    break;
            }
        }
    }
    else {
        res->content.move_piece_content.move_response = NO_MOVE;
    }
}

static void handle_bad_request(chessResponse *res) {
    res->type = RES_BAD_REQUEST;
}

static void handle_unsuported_action(chessResponse *res) {
    res->type = RES_UNSUPPORTED_ACTION;
}

void gameroom_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res) {
    LOG("Processing %s request", request_type_to_string(req->type));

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

bool gameroom_run(GameRoom *game_room) {
    if (game_room == NULL) return false;

    LOG("GameRoom [%d] : Début de la boucle de jeu TCP.", game_room->game_room_id);
    bool game_room_terminated = false;
    time_t start_time = time(NULL);


    fd_set readfds;
    struct timeval tv;

    // Calcul du plus grand file descriptor pour select() 
    int max_sd = game_room->socket;
    if (game_room->chat_udp_socket > max_sd) max_sd = game_room->chat_udp_socket;
    if (game_room->board_udp_socket > max_sd) max_sd = game_room->board_udp_socket;

    // La boucle tourne tant qu'il n'y a pas de gagnant déclaré (ou d'égalité) et d'erreurs
    while (game_room->winner_id == -1 && !game_room_terminated) {
        tv.tv_sec = SELECT_WAITING_TIME;
        tv.tv_usec = 0;
        FD_SET(game_room->socket, &readfds);
        FD_SET(game_room->chat_udp_socket, &readfds);
        FD_SET(game_room->board_udp_socket, &readfds);

        int activity = select(max_sd + 1, &readfds, NULL, NULL, &tv);

        if (activity < 0) {
            LOG("GameRoom [%d] : Erreur sur le select().", game_room->game_room_id);
            game_room_terminated = true;
        }
        else if (activity == 0) {
            // Le select a expiré (Timeout régulier de SELECT_WAITING_TIME)
            if (game_room->player_connected_counter < 2) {
                if (difftime(time(NULL), start_time) > GAMEROOM_CONNECTION_TIMEOUT) {
                    LOG("GameRoom [%d] : Timeout, les joueurs ne se sont pas connectés à temps.", game_room->game_room_id);
                    game_room_terminated = true;
                }
            }
        }
        else {
            // REQUÊTES TCP (Mouvements, Rejoindre)
            if (FD_ISSET(game_room->socket, &readfds)){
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

            // REQUÊTES UDP CHAT (Paquet HELLO ou Message texte)
            if (FD_ISSET(game_room->chat_udp_socket, &readfds)) {
                char buffer[512];
                struct sockaddr_in client_addr;
                socklen_t addr_len = sizeof(client_addr);
                ssize_t bytes = recvfrom(game_room->chat_udp_socket, buffer, sizeof(buffer)-1, 0, (struct sockaddr*)&client_addr, &addr_len);
                
                if (bytes == sizeof(UdpHelloPacket)) {
                    // C'est le paquet HELLO d'initialisation 
                    UdpHelloPacket *hello = (UdpHelloPacket*)buffer;
                    int index = gameroom_index_of_viewer(game_room, hello->user_id);
                    if (index != -1) {
                        ViewerInfo viewer;
                        list_get(&game_room->viewers, &viewer, index);
                        viewer.chat_udp_address = client_addr;
                        viewer.chat_ready = true;
                        list_set(&game_room->viewers, &viewer, index);
                        LOG("Canal CHAT prêt pour le joueur %d", viewer.user_id);
                    }
                } else if (bytes > 0) {
                    // C'est un vrai message donc on le diffuse à tout le monde.
                    buffer[bytes] = '\0';
                    broadcast_message(game_room, buffer);
                }
            }

            // REQUÊTES UDP PLATEAU (Paquet HELLO uniquement)
            if (FD_ISSET(game_room->board_udp_socket, &readfds)) {
                UdpHelloPacket hello;
                struct sockaddr_in client_addr;
                socklen_t addr_len = sizeof(client_addr);
                ssize_t bytes = recvfrom(game_room->board_udp_socket, &hello, sizeof(hello), 0, (struct sockaddr*)&client_addr, &addr_len);
                
                if (bytes == sizeof(UdpHelloPacket)) {
                    int index = gameroom_index_of_viewer(game_room, hello.user_id);
                    if (index != -1) {
                        ViewerInfo viewer;
                        list_get(&game_room->viewers, &viewer, index);
                        viewer.board_udp_address = client_addr;
                        viewer.board_ready = true;
                        list_set(&game_room->viewers, &viewer, index);
                        LOG("Canal PLATEAU prêt pour le joueur %d", viewer.user_id);
                        
                        // Sécurité : On envoie tout de suite l'état actuel de l'échiquier au joueur qui vient de se connecter
                        sendto(game_room->board_udp_socket, game_room->board, sizeof(ChessBoard), 0, (struct sockaddr*)&client_addr, addr_len);
                    }
                }
            }
        }
    }

    LOG("GameRoom [%d] : Fin de la boucle de jeu TCP.", game_room->game_room_id);

    return !game_room_terminated;
}