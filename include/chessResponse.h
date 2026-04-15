#ifndef CHESS_RESPONSE_H
#define CHESS_RESPONSE_H

#include "chessRequest.h"
#include "storageManager.h"

typedef enum {
    RES_LOGIN,
    RES_REGISTER,
    RES_JOIN_GAME_ROOM,
    RES_ABANDON_GAME,
    RES_LEAVE_GAME_ROOM,
    RES_MOVE_PIECE,
    RES_TERMINATE_GAME_ROOM,
    RES_BAD_REQUEST,
    RES_UNSUPPORTED_ACTION,
} chessResponseType;

typedef struct  {
    bool success;
    char username[30];
    int user_id;
} registerResponseContent;

typedef registerResponseContent loginResponseContent;

typedef struct {
    bool success;
    int chat_udp_port;
    int board_udp_port;
} joinGameRoomResponseContent;

typedef enum {
    NO_MOVE,
    BAD_MOVE,
    MOVE_PLAYED,
    BAD_PLAYER,
} MoveResponseType;

typedef struct {
    bool success;
    MoveResponseType move_response;
} movePieceResponseContent;

typedef struct {
    bool success;
} abandonGameResponseContent;

typedef struct {
    bool success;
} leaveGameRoomResponseContent;

typedef union {
    registerResponseContent register_content;
    loginResponseContent login_content;
    joinGameRoomResponseContent join_game_content;
    leaveGameRoomResponseContent leave_game_content;
    movePieceResponseContent move_piece_content;
    abandonGameResponseContent abandon_game_content;
}chessResponseContent;

typedef struct {
    chessResponseType type;
    chessResponseContent content;
} chessResponse;

#endif