#include "chessRequest.h"

const char* request_type_to_string(chessRequestType type) {
    switch (type) {
        case REQ_REGISTER:   return "REGISTER";
        case REQ_LOGIN:      return "LOGIN";
        case REQ_JOIN_MATCH: return "JOIN_MATCH";
        case REQ_MOVEMENT:   return "MOVEMENT";
        default:         return "UNKNOWN_REQUEST";
    }
}