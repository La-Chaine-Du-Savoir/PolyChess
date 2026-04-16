#ifndef CHESS_RESPONSE_H
#define CHESS_RESPONSE_H

#include "chessRequest.h"
#include "storageManager.h"

typedef enum {
    // Serveur
    RES_LOGIN,
    RES_REGISTER,
    RES_JOIN_MATCHMAKING,
    RES_GET_ASSIGNED_GAME,
    RES_DECLARE_WORKER,

    // Commune
    RES_BAD_REQUEST,
    RES_UNSUPPORTED_ACTION
} chessResponseType;

typedef struct  {
    bool success;
    char username[30];
    int user_id;
} registerResponseContent;

typedef registerResponseContent loginResponseContent;

typedef struct  {
    bool success;
} joinMatchmakingResponseContent;

typedef struct  {
    bool success;
    struct sockaddr_storage game_room_address;
} getAssignedGameResponseContent;

typedef struct {
    bool success;
} declareWorkerResponseContent;

typedef union {
    registerResponseContent register_content;
    loginResponseContent login_content;
    joinMatchmakingResponseContent join_matchmaking_content;
    getAssignedGameResponseContent get_assigned_game_content;
    declareWorkerResponseContent declare_worker_content;
}chessResponseContent;

typedef struct {
    chessResponseType type;
    chessResponseContent content;
} chessResponse;

#endif