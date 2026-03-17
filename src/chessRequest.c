#include "chessRequest.h"

const char* request_type_to_string(chessRequestType type) {
    switch (type) {
        case REGISTER:   return "REGISTER";
        case LOGIN:      return "LOGIN";
        case JOIN_MATCH: return "JOIN_MATCH";
        case MOVEMENT:   return "MOVEMENT";
        default:         return "UNKNOWN_REQUEST";
    }
}