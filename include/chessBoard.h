#ifndef CHESS_BOARD_H
#define CHESS_BOARD_H

#include "ChessPiece.h"
#include "utils.h"

// Taille maximale de coups générés pour une pièce
#define MAX_MOVES_PER_PIECE 32

typedef struct {
    Vector2 from;
    Vector2 to;
    bool capture;        
    bool is_castling;
    bool is_en_passant;
    bool promotion;
    PieceType promotion_piece;
} Move;

typedef struct {
    ChessPiece board[64];

    Color turn;
    int move_count;
    int fifty_move_clock;

    Vector2 white_king_pos;
    Vector2 black_king_pos;
    Vector2 en_passant_target; // Position de la case cible pour une prise en passant ({x=-1, y=-1} si aucune)
} ChessBoard;


// Initialise un plateau
void board_init(ChessBoard* b);

// Place les pièces dans leur configuration de départ
void board_setup_classic(ChessBoard* b);

// Libère toute la mémoire allouée pour les pièces du plateau
void board_free(ChessBoard* b);

// Effectue un mouvement
bool board_apply_move(ChessBoard* b, const Move* m);

// Change le tour du joueur
void board_switch_turn(ChessBoard* b);

// Affiche le plateau dans la console
void board_print(const ChessBoard* b);

// Vérifie si une case est vide
bool board_is_empty(const ChessBoard* b, Vector2 pos);

// Récupère la pièce se trouvant à la position donnée
// Return: 1 si une pièce a été copiée dans le buffer, 0 si la case est vide et -1 si la position est hors limites
int board_get_piece(const ChessBoard* b, Vector2 pos, ChessPiece *buffer);

// Retourne la couleur dont c'est le tour
Color board_get_turn(const ChessBoard* b);

// Génère les coups possibles d'une pièce, les stocke dans le buffer fourni et retourne le nombre de coups générés
int board_generate_moves(const ChessBoard* b, Vector2 pos, Move buffer[]);

// Retourne true si la pièce a au moins un coup possible
bool board_piece_has_moves(const ChessBoard* b, Vector2 pos);

#endif