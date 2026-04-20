#include "chessRequest.h"

const char* request_type_to_string(chessRequestType type) {
    switch (type) {
        case REQ_REGISTER:   return "REGISTER";
        case REQ_LOGIN:      return "LOGIN";
        case REQ_JOIN_MATCHMAKING: return "JOIN_MATCHMATCHMAKING";
        case REQ_GET_ASSIGNED_GAME: return "GET_ASSIGNED_GAME";
        case REQ_CREATE_ROOM: return "CREATE_GAMEROOM";
        case REQ_DECLARE_WORKER: return "DECLARE_WORKER";
        case REQ_DECLARE_END_GAME: return "DECLARE_END_GAME";
        case REQ_GET_CHESS_HISTORY: return "GET_CHESS_HISTORY";
        case REQ_GET_CURRENT_GAMES: return "GET_CURRENT_GAMES";
        case REQ_GET_USER_INFO: return "GET_USER_INFO";
        case REQ_CREATE_TOURNAMENT: return "CREATE_TOURNAMENT";
        case REQ_LEAVE_MATCHMAKING: return "LEAVE_MATCHMAKING";
        case REQ_MOVEMENT:   return "MOVEMENT";
        case REQ_LEAVE_GAME_ROOM: return "LEAVE_GAME_ROOM";
        case REQ_MOVE_PIECE:   return "MOVE_PIECE";
        case REQ_JOIN_GAME_ROOM: return "JOIN_GAME_ROOM";
        case REQ_TERMINATE_GAME_ROOM: return "TERMINATE_GAME_ROOM";
        case REQ_ABANDON_GAME : return "ABANDON_GAME";
        default:         return "UNKNOWN_REQUEST";
    }
}