#include "chessServer.h"
#include "utils.h"
#include "matchmakingManager.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>

bool chess_server_init(chessServer *cs, int port, char * user_storage_path){
    if (!worker_manager_init(&cs->worker_manager)){ return false; }
    if (!storage_manager_init(&cs->storage_manager, user_storage_path)){ return false; }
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

    //TODO vérification si le joueur est dans une partie ou un tournoi
    if(game_registry_get_by_player_id(&cs->game_registry, NULL, data->user_id)){
        res->content.join_matchmaking_content.success = false;
        return;
    }

    bool isOK;
    PlayerInfo player = {.id = data->user_id};
    strncpy(player.username, data->username, sizeof(data->username)-1);
    player.username[30] = 0;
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