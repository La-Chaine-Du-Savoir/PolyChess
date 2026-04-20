#ifndef CHESS_REQUEST_H
#define CHESS_REQUEST_H
#include "chessBoard.h"
#include "poolType.h"
#include "chessHistory.h"

typedef enum {
    // Serveur
    REQ_REGISTER,
    REQ_LOGIN,
    REQ_JOIN_MATCHMAKING,
    REQ_GET_ASSIGNED_GAME,
    REQ_DECLARE_WORKER,
    REQ_DECLARE_END_GAME,
    REQ_GET_CHESS_HISTORY,
    REQ_GET_CURRENT_GAMES,
    REQ_GET_USER_INFO,
    REQ_CREATE_TOURNAMENT,
    REQ_LEAVE_MATCHMAKING,

    // Gameroom
    REQ_MOVEMENT,
    REQ_MOVE_PIECE,
    REQ_JOIN_GAME_ROOM,
    REQ_LEAVE_GAME_ROOM,
    REQ_TERMINATE_GAME_ROOM,
    REQ_ABANDON_GAME,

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
} declareWorkerRequestContent;

typedef enum {
    CANCELED,
    WHITE_WINS,
    BLACK_WINS,
    DRAW
} GameResult;

typedef struct {
    int game_id;
    GameResult result;
    int winner_id;
    ChessHistory history;
} declareEndGameRequestContent;

typedef struct {
    int user_id;
} getChessHistoryRequestContent;

typedef struct {
} getCurrentGamesRequestContent;

typedef struct {
    int user_id;
} getUserInfoRequestContent;

typedef struct {
    int user_id;
    int player_count;
} createTournamentRequestContent;

typedef struct {
    int user_id;
} leaveMatchmakingRequestContent;

// ------------------------------------------------------
// -------------------- Gameroom ------------------------
// ------------------------------------------------------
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
    joinMatchmakingRequestContent join_matchmaking_content;
    getAssignedGameRequestContent get_assigned_game_content;
    declareWorkerRequestContent declare_worker_content;
    declareEndGameRequestContent declare_end_game_content;
    getChessHistoryRequestContent get_chess_history_content;
    getCurrentGamesRequestContent get_current_games_content;
    createTournamentRequestContent create_tournament_content;
    leaveMatchmakingRequestContent leave_matchmaking_content;
    joinGameRoomRequestContent join_game_content;
    abandonGameRequestContent abandon_game_content;
    leaveGameRoomRequestContent leave_game_content;
    movePieceRequestContent move_piece_content;
    getUserInfoRequestContent get_user_info_content;
}chessRequestContent;

typedef struct {
    chessRequestType type;
    chessRequestContent content;
} chessRequest;

const char* request_type_to_string(chessRequestType type);

#endif