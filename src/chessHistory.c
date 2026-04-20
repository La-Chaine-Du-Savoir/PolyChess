#include "chessHistory.h"
#include <string.h>
#include "utils.h"

bool chess_history_init(ChessHistory *h, int white_id, char white_username[30], int black_id, char black_username[30]) {
    if (h == NULL || white_username == NULL || black_username == NULL) return false;

    h->white_id = white_id;
    h->black_id = black_id;

    strncpy(h->white_username, white_username, sizeof(h->white_username) - 1);
    h->white_username[sizeof(h->white_username) - 1] = '\0';

    strncpy(h->black_username, black_username, sizeof(h->black_username) - 1);
    h->black_username[sizeof(h->black_username) - 1] = '\0';

    h->count = 0;
    memset(h->moves, 0, sizeof(h->moves));
    h->result = CANCELED;

    return true;
}

bool chess_history_add_move(ChessHistory *h, const Move *m) {
    if (h == NULL || m == NULL) return false;
    if (h->count >= HISTORY_MAX_MOVES) return false;

    h->moves[h->count] = *m;
    h->count++;
    return true;
}

bool chess_history_set_result(ChessHistory *h, GameResult result) {
    if (h == NULL) return false;

    switch (result) {
        case CANCELED:
        case WHITE_WINS:
        case BLACK_WINS:
        case DRAW:
            h->result = result;
            return true;
        default:
            return false;
    }
}
