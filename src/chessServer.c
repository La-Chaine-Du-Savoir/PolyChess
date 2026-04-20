#include "chessServer.h"
#include "utils.h"
#include "matchmakingManager.h"
#include "poolType.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>

bool chess_server_init(chessServer *cs, int port, char * user_storage_path, char * history_storage_path){
    if (!worker_manager_init(&cs->worker_manager)){ return false; }
    if (!storage_manager_init(&cs->storage_manager, user_storage_path, history_storage_path)){ return false; }
    if (!game_registry_init(&cs->game_registry)){ return false; }
    if (!matchmaking_manager_init(&cs->matchmaking_manager, &cs->worker_manager, &cs->game_registry)){ return false; }

    cs->address.sin_family = AF_INET;
    cs->address.sin_addr.s_addr = INADDR_ANY;
    cs->address.sin_port = htons(port <= 0 ? 0 : port);

    // Opening the socket
    cs->socket = CHECK(socket(PF_INET, SOCK_STREAM, 0), "Failed to open socket");

    // Binding the socket
    CHECK(bind(cs->socket, (struct sockaddr*) &cs->address, sizeof(cs->address)), 
          "Failed to bind socket to network address");

    // If port was 0 or lower, retrieve the assigned port number
    if (port <= 0) {
        socklen_t len = sizeof(cs->address);
        if (getsockname(cs->socket, (struct sockaddr *)&cs->address, &len) == -1) {
            perror("Failed to retrieve assigned port"); 
            return false;
        }
    }

    // Listening for connections
    CHECK(listen(cs->socket, 128), "Failed to listen on socket");

    return true;
}


int chess_server_accept_request(chessServer *cs, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len){
    // Acceptation de la connexion
    int client_socket = accept(cs->socket, client_addr, addr_len);
    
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

static void handle_login(chessServer *cs, const loginRequestContent *data, chessResponse *res){
    User user;
    bool success = storage_manager_get_user_by_pseudo(&cs->storage_manager, 
        data->username, &user);
    
    res->type = RES_LOGIN;
    res->content.login_content.success = success && strcmp(data->password, user.password) == 0;
    if(res->content.login_content.success){
        res->content.login_content.user_id = user.id;

        size_t max_len = sizeof(res->content.login_content.username) - 1;
        strncpy(res->content.login_content.username, user.username, max_len);
        res->content.login_content.username[max_len] = '\0';
    }
}

static void handle_register(chessServer *cs, const registerRequestContent *data, chessResponse *res){
    User new_user;
    bool success = storage_manager_create_user(&cs->storage_manager, 
        data->username, data->password, &new_user);

    res->type = RES_REGISTER;
    res->content.register_content.success = success;
    if(success){
        res->content.register_content.user_id = new_user.id;
        
        size_t max_len = sizeof(res->content.register_content.username) - 1;
        strncpy(res->content.register_content.username, new_user.username, max_len);
        res->content.register_content.username[max_len] = '\0';
    }
}

static void handle_join_matchmaking(chessServer *cs, const joinMatchmakingRequestContent *data, chessResponse *res){
    res->type = RES_JOIN_MATCHMAKING;

    if(game_registry_get_by_player_id(&cs->game_registry, NULL, data->user_id)){
        res->content.join_matchmaking_content.success = false;
        return;
    }

    bool isOK;
    PlayerInfo player = {.id = data->user_id};
    strncpy(player.username, data->username, sizeof(player.username) - 1);
    player.username[sizeof(player.username) - 1] = '\0';
    if(data->pool_type == POOL_OPEN){
        isOK = matchmaking_manager_add_player(&cs->matchmaking_manager, player, cs->matchmaking_manager.default_pool_id);
    }else{
        isOK = matchmaking_manager_add_player(&cs->matchmaking_manager, player, data->pool_id);
    }

    res->content.join_matchmaking_content.success = isOK;
}

static void handle_get_assigned_game(chessServer *cs, const getAssignedGameRequestContent *data, chessResponse *res){
    res->type = RES_GET_ASSIGNED_GAME;
    Game game;
    bool isOK = game_registry_get_by_player_id(&cs->game_registry, &game, data->user_id);
    
    if(isOK){
        res->content.get_assigned_game_content.game_room_address = game.game_room_address;
    }
    res->content.get_assigned_game_content.success = isOK;
}

static void handle_declare_worker(chessServer *cs, const declareWorkerRequestContent *data, struct sockaddr_storage *client_addr, chessResponse *res){
    res->type = RES_DECLARE_WORKER;
    struct sockaddr_storage worker_addr;
    worker_addr = *client_addr;

    if (worker_addr.ss_family == AF_INET) {
        ((struct sockaddr_in *)&worker_addr)->sin_port = htons(data->listen_port);
    } else if (worker_addr.ss_family == AF_INET6) {
        ((struct sockaddr_in6 *)&worker_addr)->sin6_port = htons(data->listen_port);
    }

    res->content.declare_worker_content.success = worker_manager_add(
        &cs->worker_manager, 
        &worker_addr
    );
    if (res->content.declare_worker_content.success) {
        char ip_str[INET6_ADDRSTRLEN] = {0};
        in_port_t port;
        if (worker_addr.ss_family == AF_INET) {
            struct sockaddr_in *addr_in = (struct sockaddr_in *)&worker_addr;
            inet_ntop(AF_INET, &(addr_in->sin_addr), ip_str, INET_ADDRSTRLEN);
            port = ntohs(addr_in->sin_port);
        } else if (worker_addr.ss_family == AF_INET6) {
            struct sockaddr_in6 *addr_in6 = (struct sockaddr_in6 *)&worker_addr;
            inet_ntop(AF_INET6, &(addr_in6->sin6_addr), ip_str, INET6_ADDRSTRLEN);
            port = ntohs(addr_in6->sin6_port);
        } else {
            strcpy(ip_str, "unknown");
            port = 0;
        }

        LOG("Worker declared at %s:%d", ip_str, port);
    }
}

static void handle_declare_end_game(chessServer *cs, const declareEndGameRequestContent *data, chessResponse *res){
    res->type = RES_DECLARE_END_GAME;
    Game game;
    bool found = game_registry_remove_by_id(&cs->game_registry, &game, data->game_id);
    
    res->content.declare_end_game_content.success = found;

    if (!found || data->history.result == CANCELED) {
        return;
    }

    // Récupérer les stats des deux joueurs
    User white_player, black_player;
    if (!storage_manager_get_user_by_id(&cs->storage_manager, game.white_id, &white_player) ||
        !storage_manager_get_user_by_id(&cs->storage_manager, game.black_id, &black_player)) {
        return;
    }

    // Mettre à jour les stats en fonction du résultat
    switch (data->history.result) {
        case WHITE_WINS:
            white_player.wins++;
            black_player.losses++;
            break;
        case BLACK_WINS:
            black_player.wins++;
            white_player.losses++;
            break;
        case DRAW:
            white_player.draws++;
            black_player.draws++;
            break;
        default:
            return;
    }

    // Recalculer les ratios
    int white_total = white_player.wins + white_player.losses + white_player.draws;
    white_player.ratio = white_total > 0 ? (float)white_player.wins / white_total : 0.0f;

    int black_total = black_player.wins + black_player.losses + black_player.draws;
    black_player.ratio = black_total > 0 ? (float)black_player.wins / black_total : 0.0f;

    // Sauvegarder les stats mises à jour
    storage_manager_update_user(&cs->storage_manager, &white_player);
    storage_manager_update_user(&cs->storage_manager, &black_player);

    // Enregistrer l'historique de la partie
    storage_manager_add_history(&cs->storage_manager, &data->history);

    // Dans le cas d'un tournoi on le prévient de la fin de partie
    if (game.pool_type == POOL_TOURNAMENT) {
        matchmaking_manager_add_winner(&cs->matchmaking_manager, data->winner_id, game.pool_id);
    }
}

static void handle_get_chess_history(chessServer *cs, const getChessHistoryRequestContent *data, chessResponse *res){
    res->type = RES_GET_CHESS_HISTORY;
    int count = storage_manager_get_last_histories_by_user(&cs->storage_manager, data->user_id, res->content.get_chess_history_content.history, 50);
    res->content.get_chess_history_content.success = count >= 0;
    res->content.get_chess_history_content.count = count >= 0 ? count : 0;
}

static void handle_get_current_games(chessServer *cs, chessResponse *res){
    res->type = RES_GET_CURRENT_GAMES;
    int count = game_registry_get_n_lasts(&cs->game_registry, res->content.get_current_games_content.games, 50);
    res->content.get_current_games_content.success = count >= 0;
    res->content.get_current_games_content.count = count >= 0 ? count : 0;
}

static void handle_get_user_info(chessServer *cs, const getUserInfoRequestContent *data, chessResponse *res){
    res->type = RES_GET_USER_INFO;
    User user;
    bool success = storage_manager_get_user_by_id(&cs->storage_manager, data->user_id, &user);
    
    res->content.get_user_info_content.success = success;
    if(success){
        res->content.get_user_info_content.id = user.id;
        size_t max_len = sizeof(res->content.get_user_info_content.username) - 1;
        strncpy(res->content.get_user_info_content.username, user.username, max_len);
        res->content.get_user_info_content.username[max_len] = '\0';
        res->content.get_user_info_content.wins = user.wins;
        res->content.get_user_info_content.losses = user.losses;
        res->content.get_user_info_content.draws = user.draws;
        res->content.get_user_info_content.ratio = user.ratio;
    }
}

static void handle_create_tournament(chessServer *cs, const createTournamentRequestContent *data, chessResponse *res){
    res->type = RES_CREATE_TOURNAMENT;
    int pool_id = matchmaking_manager_create_pool(&cs->matchmaking_manager, POOL_TOURNAMENT, data->player_count, 3600); //temps arbitraire car non implémenté pour l'instant
    res->content.create_tournament_content.success = pool_id != -1;
    res->content.create_tournament_content.tournament_id = pool_id;
}

static void handle_leave_matchmaking(chessServer *cs, const leaveMatchmakingRequestContent *data, chessResponse *res){
    res->type = RES_LEAVE_MATCHMAKING;
    res->content.leave_matchmaking_content.success = matchmaking_manager_remove_player(&cs->matchmaking_manager, data->user_id);
}

static void handle_bad_request(chessResponse *res) {
    res->type = RES_BAD_REQUEST; 
}

static void handle_unsuported_action(chessResponse *res) {
    res->type = RES_UNSUPPORTED_ACTION;
}

void chess_server_process_request(chessServer *cs, struct sockaddr_storage *client_addr, const chessRequest *req, chessResponse *res){
    LOG("Processing %s request", request_type_to_string(req->type));

    memset(res, 0, sizeof(chessResponse));

    switch (req->type){
    case REQ_LOGIN:
        handle_login(cs, &req->content.login_content, res);
        break;
    case REQ_REGISTER:
        handle_register(cs, &req->content.register_content, res);
        break;
    case REQ_JOIN_MATCHMAKING:
        handle_join_matchmaking(cs, &req->content.join_matchmaking_content, res);
        break;
    case REQ_GET_ASSIGNED_GAME:
        handle_get_assigned_game(cs, &req->content.get_assigned_game_content, res);
        break;
    case REQ_DECLARE_WORKER:
        handle_declare_worker(cs, &req->content.declare_worker_content, client_addr, res);
        break;
    case REQ_DECLARE_END_GAME:
        handle_declare_end_game(cs, &req->content.declare_end_game_content, res);
        break;
    case REQ_GET_CHESS_HISTORY:
        handle_get_chess_history(cs, &req->content.get_chess_history_content, res);
        break;
    case REQ_GET_CURRENT_GAMES:
        handle_get_current_games(cs, res);
        break;
    case REQ_GET_USER_INFO:
        handle_get_user_info(cs, &req->content.get_user_info_content, res);
        break;
    case REQ_CREATE_TOURNAMENT:
        handle_create_tournament(cs, &req->content.create_tournament_content, res);
        break;
    case REQ_LEAVE_MATCHMAKING:
        handle_leave_matchmaking(cs, &req->content.leave_matchmaking_content, res);
        break;
    case REQ_BAD_REQUEST:
        handle_bad_request(res);
        break;
    default:
        handle_unsuported_action(res);
        break;
    }
}


void chess_server_free(chessServer *cs){
    worker_manager_free(&cs->worker_manager);
    storage_manager_free(&cs->storage_manager);

    if(cs->socket != -1){
        CHECK(close(cs->socket), "Failed to close socket");
        cs->socket = -1;
    }
}