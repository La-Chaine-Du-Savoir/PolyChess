#ifndef CHESS_BOARD_H
#define CHESS_BOARD_H

#include <stdint.h>

#include "chessPiece.h"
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


// Retourne true si les deux mouvements sont égaux
bool move_equals(const Move *m1, const Move *m2);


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
// Return: 
//      - 1 si le mouvement a été appliqué avec succès
//      - 0 sinon (mouvement invalide)
//      - -1 si les coordonnées du mouvement sont invalides
//      - -2 si la pièce à déplacer n'appartient pas au joueur dont c'est le tour
//      - -3 si le mouvement met le roi du joueur en échec
int board_apply_move(ChessBoard* b, const Move* m);

// Change le tour du joueur
void board_switch_turn(ChessBoard* b);

// Affiche le plateau dans la console
void board_print(const ChessBoard* b);

// Vérifie si une case est vide
// Return: 1 si la case est vide, 0 si elle est occupée et -1 si la position est hors limites
int board_is_empty(const ChessBoard* b, Vector2 pos);

// Récupère la pièce se trouvant à la position donnée
// Return: 1 si une pièce a été copiée dans le buffer, 0 si la case est vide et -1 si la position est hors limites
int board_get_piece(const ChessBoard* b, Vector2 pos, ChessPiece *buffer);

// Retourne la couleur dont c'est le tour
Color board_get_turn(const ChessBoard* b);

// Génère les coups possibles d'une pièce, les stocke dans le buffer fourni et retourne le nombre de coups générés
int board_generate_moves(const ChessBoard* b, Vector2 pos, Move buffer[MAX_MOVES_PER_PIECE]);

// Retourne true si la pièce a au moins un coup possible
bool board_piece_has_moves(const ChessBoard* b, Vector2 pos);

// Retourne true si le mouvement donné en paramètre est valide
bool board_is_valid_move(const ChessBoard* b, const Move *m);

typedef enum {
    GAME_ONGOING = 0,
    GAME_CHECKMATE = 1,
    GAME_STALEMATE = 2,        // Pat (aucun coup légal, mais pas en échec)
    GAME_DRAW_50_MOVES = 3     // Nulle par la règle des 50 coups
} GameState;

// Retourne l'état actuel du plateau
GameState board_get_state(const ChessBoard* b);

// Retourne la couleur du gagnant, COLOR_NONE s'il y en a aucun
Color board_get_winner(const ChessBoard* b);

// Vérifie si une coordonnée est dans les limites du plateau (0-7).
static inline bool board_is_valid_pos(Vector2 pos) {
    return pos.x >= 0 && pos.x < 8 && pos.y >= 0 && pos.y < 8;
}

// Convertit un Vector2 en index linéaire 
static inline int board_vec_to_idx(Vector2 pos) {
    return pos.y * 8 + pos.x;
}

// Convertit un index linéaire en structure Vector2.
static inline Vector2 board_idx_to_vec(int index) {
    return (Vector2){ .x = index % 8, .y = index / 8 };
}

// Crée une signature unique hash pour le plateau
uint32_t calculate_board_hash(const ChessBoard *board);

#endif