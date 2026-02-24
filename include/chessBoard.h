#ifndef CHESS_BOARD_H
#define CHESS_BOARD_H

#include "ChessPiece.h"
#include "utils.h"

#define BOARD_SIZE 8

typedef struct {
    ChessPiece* board[64];

    Color turn;
    int move_count;
    int fifty_move_clock;

    Vector2 white_king_pos;
    Vector2 black_king_pos;
} ChessBoard;

// Initialise un plateau
void board_init(ChessBoard* b);

// Place les pièces dans leur configuration de départ
void board_setup_classic(ChessBoard* b);

// Libère toute la mémoire allouée pour les pièces du plateau
void board_free(ChessBoard* b);

// Déplace une pièce d'un index à un autre (gère capture et compteurs)
// Retourne true si le mouvement a été effectué
bool board_move_piece(ChessBoard* b, Vector2 from, Vector2 to);

// Change le tour du joueur (WHITE <-> BLACK)
void board_switch_turn(ChessBoard* b);

// Affiche le plateau dans la console pour le débogage
void board_print(const ChessBoard* b);

// Vérifie si une case est vide
bool board_is_empty(const ChessBoard* b, Vector2 pos);

#endif