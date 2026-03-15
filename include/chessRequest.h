#ifndef CHESS_REQUEST
#define CHESS_REQUEST

typedef enum {
    REGISTER,
    LOGIN,
    JOIN_MATCH,
    MOVEMENT
} chessRequestType;

typedef struct  {
    char username[30];
    char password[50];
} registerArgs;

typedef registerArgs loginArgs;

typedef union {
    registerArgs register_args;
    loginArgs login_args;
}chessRequestArgs;

typedef struct {
    chessRequestType type;
    chessRequestArgs args;
} chessRequest;

#endif