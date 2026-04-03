#include "chessRequest.h"

const char* request_type_to_string(chessRequestType type) {
    switch (type) {
        case REQ_REGISTER:   return "REGISTER";
        case REQ_LOGIN:      return "LOGIN";
        case REQ_JOIN_MATCHMAKING: return "JOIN_MATCHMATCHMAKING";
        case REQ_MOVEMENT:   return "MOVEMENT";
        default:         return "UNKNOWN_REQUEST";
    }
}