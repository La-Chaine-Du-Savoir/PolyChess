#ifndef CHESS_REQUEST_H
#define CHESS_REQUEST_H

#include "matchmakingManager.h"

typedef enum {
    // Serveur
    REQ_REGISTER,
    REQ_LOGIN,
    REQ_JOIN_MATCHMAKING,
    REQ_GET_ASSIGNED_GAME,
    REQ_DECLARE_WORKER,

    // Gameroom
    REQ_MOVEMENT,

    // Commune
    REQ_BAD_REQUEST
} chessRequestType;

// ------------------------------------------------------
// -------------------- Serveur -------------------------
// ------------------------------------------------------
typedef struct  {
    char username[30];
    char password[50];
} registerRequestContent;

typedef registerRequestContent loginRequestContent;

typedef struct  {
    int user_id;
    char username[30];
    PoolType pool_type;
    int pool_id;
} joinMatchmakingRequestContent;

typedef struct {
    int user_id;
} getAssignedGameRequestContent;

typedef struct {
    struct sockaddr_storage worker_address;
} declareWorkerRequestContent;

typedef union {
    registerRequestContent register_content;
    loginRequestContent login_content;
    joinMatchmakingRequestContent join_matchmaking_content;
    getAssignedGameRequestContent get_assigned_game_content;
    declareWorkerRequestContent declare_worker_content;
}chessRequestContent;

typedef struct {
    chessRequestType type;
    chessRequestContent content;
} chessRequest;

const char* request_type_to_string(chessRequestType type);

#endif