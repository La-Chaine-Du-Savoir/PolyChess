#include <stdio.h>
#include "chessBoard.h"
#include "chessPiece.h"

int main(){
    ChessBoard b;
    board_setup_classic(&b);
    board_print(&b);
}