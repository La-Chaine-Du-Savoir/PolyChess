#include "chessPiece.h"
#include "stdlib.h"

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

// Retourne le symbole UTF-8 correspondant à la pièce
const char* piece_to_symbol(const ChessPiece *piece){
    if(piece == NULL) return " ";
    switch (piece->type){
        case PIECE_KING:
            return "♚";
        case PIECE_QUEEN:
            return "♛";
        case PIECE_ROOK:
            return "♜";
        case PIECE_BISHOP:
            return "♝";
        case PIECE_KNIGHT:
            return "♞";
        case PIECE_PAWN:
            return "♟";
        default:
            return " ";
    }
}