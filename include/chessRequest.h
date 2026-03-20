#ifndef CHESS_REQUEST_H
#define CHESS_REQUEST_H

typedef enum {
    REQ_REGISTER,
    REQ_LOGIN,
    REQ_JOIN_MATCH,
    REQ_MOVEMENT,
    REQ_BAD_REQUEST
} chessRequestType;

typedef struct  {
    char username[30];
    char password[50];
} registerRequestContent;

typedef registerRequestContent loginRequestContent;

typedef union {
    registerRequestContent register_content;
    loginRequestContent login_content;
}chessRequestContent;

typedef struct {
    chessRequestType type;
    chessRequestContent content;
} chessRequest;

const char* request_type_to_string(chessRequestType type);

#endif