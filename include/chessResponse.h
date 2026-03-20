#ifndef CHESS_RESPONSE_H
#define CHESS_RESPONSE_H

#include "chessRequest.h"
#include "storageManager.h"

typedef enum {
    RES_LOGIN,
    RES_REGISTER,
    RES_BAD_REQUEST,
    RES_UNSUPPORTED_ACTION
} chessResponseType;

typedef struct  {
    bool success;
    char username[30];
    int user_id;
} registerResponseContent;

typedef registerResponseContent loginResponseContent;

typedef union {
    registerResponseContent register_content;
    loginResponseContent login_content;
}chessResponseContent;

typedef struct {
    chessResponseType type;
    chessResponseContent content;
} chessResponse;

#endif