#ifndef CHESS_RESPONSE_H
#define CHESS_RESPONSE_H

#include "chessRequest.h"
#include "storageManager.h"
#include "gameRegistry.h"

typedef enum {
    // Serveur
    RES_LOGIN,
    RES_REGISTER,
    RES_JOIN_MATCHMAKING,
    RES_GET_ASSIGNED_GAME,

    // Worker
    RES_CREATE_GAMEROOM,
    RES_DECLARE_WORKER,
    RES_DECLARE_END_GAME,
    RES_GET_CHESS_HISTORY,
    RES_GET_CURRENT_GAMES,
    RES_GET_USER_INFO,
    RES_CREATE_TOURNAMENT,
    RES_LEAVE_MATCHMAKING,

    // Gameroom
    RES_JOIN_GAME_ROOM,
    RES_ABANDON_GAME,
    RES_LEAVE_GAME_ROOM,
    RES_MOVE_PIECE,
    RES_TERMINATE_GAME_ROOM,

    // Commune
    RES_BAD_REQUEST,
    RES_UNSUPPORTED_ACTION,
} chessResponseType;


// ------------------------------------------------------
// -------------------- Serveur -------------------------
// ------------------------------------------------------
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

// ------------------------------------------------------
// -------------------- Worker -------------------------
// ------------------------------------------------------

typedef struct {
    bool success;
    struct sockaddr_in gameroom_address;
} createGameRoomResponseContent;

typedef struct {
    bool success;
} declareWorkerResponseContent;

typedef struct {
    bool success;
} declareEndGameResponseContent;

typedef struct {
    bool success;
    ChessHistory history[50];
    size_t count;
} getChessHistoryResponseContent;

typedef struct {
    bool success;
    Game games[50];
    size_t count;
} getCurrentGamesResponseContent;

typedef struct {
    bool success;
    int id;
    char username[30];
    int wins;
    int losses;
    int draws;
    float ratio;
} getUserInfoResponseContent;

typedef struct {
    bool success;
    int tournament_id;
} createTournamentResponseContent;

typedef struct {
    bool success;
} leaveMatchmakingResponseContent;

// ------------------------------------------------------
// -------------------- Gameroom ------------------------
// ------------------------------------------------------
typedef struct {
    bool success;
    int chat_udp_port;
    int board_udp_port;
    Color player_color;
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
    joinMatchmakingResponseContent join_matchmaking_content;
    getAssignedGameResponseContent get_assigned_game_content;
    createGameRoomResponseContent create_game_content;
    declareWorkerResponseContent declare_worker_content;
    getChessHistoryResponseContent get_chess_history_content;
    getCurrentGamesResponseContent get_current_games_content;
    createTournamentResponseContent create_tournament_content;
    leaveMatchmakingResponseContent leave_matchmaking_content;
    joinGameRoomResponseContent join_game_content;
    leaveGameRoomResponseContent leave_game_content;
    movePieceResponseContent move_piece_content;
    abandonGameResponseContent abandon_game_content;
    declareEndGameResponseContent declare_end_game_content;
    getUserInfoResponseContent get_user_info_content;
}chessResponseContent;

typedef struct {
    chessResponseType type;
    chessResponseContent content;
} chessResponse;

#endif