#include <stdio.h>
#include "chessBoard.h"
#include "chessPiece.h"

int main(){
    ChessBoard b;
    board_setup_classic(&b);
    board_print(&b);
    Move moves[MAX_MOVES_PER_PIECE];
    int n = board_generate_moves(&b, (Vector2){5, 0}, moves);
    printf("Moves for piece at f1:\n");
    for(int i=0; i<n; i++){
        printf("  Move to %c%d%s\n", 'a' + moves[i].to.x, moves[i].to.y + 1, moves[i].capture ? " (capture)" : "");
    }
    return 0;
}