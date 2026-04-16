#ifndef CHESS_REQUEST_H
#define CHESS_REQUEST_H
#include "chessBoard.h"

typedef enum {
    REQ_REGISTER,
    REQ_LOGIN,
    REQ_JOIN_GAME_ROOM,
    REQ_ABANDON_GAME,
    REQ_MOVE_PIECE,
    REQ_LEAVE_GAME_ROOM,
    REQ_TERMINATE_GAME_ROOM,
    REQ_BAD_REQUEST
} chessRequestType;

typedef struct  {
    char username[30];
    char password[50];
} registerRequestContent;

typedef registerRequestContent loginRequestContent;

typedef struct {
    int user_id;
} joinGameRoomRequestContent;

typedef struct{
    int user_id;
} abandonGameRequestContent;

typedef struct{
    int user_id;
} leaveGameRoomRequestContent;

typedef struct
{
    int user_id;
    Move move;
} movePieceRequestContent;

typedef enum {
    WORKER_FAILURE,
    PLAYER_NOT_CONNECTED,
    GAME_FINISHED,
} GameRoomTerminationType;

typedef struct {
    int game_id;
    GameRoomTerminationType termination_type;
    int winner_id;
} terminateGameRoomRequestContent;

typedef union {
    registerRequestContent register_content;
    loginRequestContent login_content;
    joinGameRoomRequestContent join_game_content;
    abandonGameRequestContent abandon_game_content;
    leaveGameRoomRequestContent leave_game_content;
    movePieceRequestContent move_piece_content;
}chessRequestContent;

typedef struct {
    chessRequestType type;
    chessRequestContent content;
} chessRequest;

const char* request_type_to_string(chessRequestType type);

#endif