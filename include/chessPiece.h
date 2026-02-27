#ifndef CHESS_PIECE_H
#define CHESS_PIECE_H

#include <stdbool.h>

typedef enum { 
    PIECE_PAWN, 
    PIECE_KNIGHT, 
    PIECE_BISHOP, 
    PIECE_ROOK, 
    PIECE_QUEEN, 
    PIECE_KING, 
    PIECE_NONE
} PieceType;

typedef enum { 
    COLOR_WHITE, 
    COLOR_BLACK, 
    COLOR_NONE
} Color;

typedef struct {
    PieceType type;
    Color color;
    bool has_moved;
    int last_move_turn;
    bool is_promoted;
} ChessPiece;

//Retourne la représentation au format char de la pièce
char piece_to_char(ChessPiece *piece);

// Retourne la représentation UTF-8 (chaîne) de la pièce en fonction de son type et de sa couleur
const char* piece_to_symbol(const ChessPiece *piece);

#endif