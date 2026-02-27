#include "chessPiece.h"

char piece_to_char(ChessPiece *piece){
    char c;
    switch (piece->type){
        case PIECE_KING:
            c = 'K';
            break;
        case PIECE_QUEEN:
            c = 'Q';
            break;
        case PIECE_BISHOP:
            c = 'b';
            break;
        case PIECE_KNIGHT:
            c = 'k';
            break;
        case PIECE_ROOK:
            c = 'r';
            break;
        case PIECE_PAWN:
            c = 'p';
            break;
        default:
            c = ' ';
            break;
    }    
    return c;
}