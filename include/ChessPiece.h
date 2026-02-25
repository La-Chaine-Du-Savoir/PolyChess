#ifndef CHESS_PIECE_H
#define CHESS_PIECE_H

#include <stdbool.h>


typedef enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, NONE } PieceType;
typedef enum { WHITE, BLACK, NONE } Color;

typedef struct {
    PieceType type;
    Color color;
    bool has_moved;
    int last_move_turn;
    bool is_promoted;
} ChessPiece;

#endif