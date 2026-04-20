#ifndef CHESS_HISTORY_H
#define CHESS_HISTORY_H

#include <stdbool.h>
#include "chessBoard.h"

#define HISTORY_MAX_MOVES 200

/**
 * @brief Stocke l'historique d'une partie (joueurs et mouvements).
 */
typedef enum {
    CANCELED,
    WHITE_WINS,
    BLACK_WINS,
    DRAW
} GameResult;

typedef struct {
    int white_id;
    char white_username[30];
    int black_id;
    char black_username[30];

    Move moves[HISTORY_MAX_MOVES];
    int count;
    GameResult result;
} ChessHistory;

/**
 * @brief Initialise une structure ChessHistory.
 *
 * @param h Pointeur vers la structure à initialiser.
 * @param white_id Identifiant du joueur blanc.
 * @param white_username Pseudo du joueur blanc.
 * @param black_id Identifiant du joueur noir.
 * @param black_username Pseudo du joueur noir.
 * @return true si l'initialisation a réussi, false sinon.
 */
bool chess_history_init(ChessHistory *h, int white_id, char white_username[30], int black_id, char black_username[30]);

/**
 * @brief Ajoute un mouvement à l'historique.
 *
 * Si la capacité maximale est atteinte, la fonction retourne false.
 *
 * @param h Pointeur vers l'historique.
 * @param m Pointeur vers le mouvement à ajouter.
 * @return true si le mouvement a été ajouté, false sinon.
 */
bool chess_history_add_move(ChessHistory *h, const Move *m);

/**
 * @brief Définit le résultat d'une partie dans l'historique.
 *
 * @param h Pointeur vers l'historique.
 * @param result Le résultat à appliquer.
 * @return true si l'opération a réussi, false sinon.
 */
bool chess_history_set_result(ChessHistory *h, GameResult result);

#endif
