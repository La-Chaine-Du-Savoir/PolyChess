#include "chessBoard.h"
#include "chessPiece.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

void board_init(ChessBoard* b) {
    for (int i = 0; i < 64; i++) {
        b->board[i].type = PIECE_NONE;
        b->board[i].color = COLOR_NONE;
    }
    b->turn = COLOR_WHITE;
    b->move_count = 0;
    b->fifty_move_clock = 0;
    b->white_king_pos = (Vector2){4, 0};
    b->black_king_pos = (Vector2){4, 7};
    b->en_passant_target = (Vector2){-1, -1};
    LOG("Board initialized: all squares set to NONE, turn set to WHITE.");
}



void board_setup_classic(ChessBoard* b) {
    board_init(b);

    PieceType back_rank[] = {
        PIECE_ROOK, PIECE_KNIGHT, PIECE_BISHOP, PIECE_QUEEN, PIECE_KING, PIECE_BISHOP, PIECE_KNIGHT, PIECE_ROOK
    };

    // 2. Placement des pièces blanches (Lignes 0 et 1)
    for (int x = 0; x < 8; x++) {
        // Pièces de la première ligne (Blancs)
        int idx_white_rank = board_vec_to_idx((Vector2){x, 0});
        b->board[idx_white_rank] = (ChessPiece){back_rank[x], COLOR_WHITE, false, 0, false};
        
        // Pions blancs (Ligne 1)
        int idx_white_pawns = board_vec_to_idx((Vector2){x, 1});
        b->board[idx_white_pawns] = (ChessPiece){PIECE_PAWN, COLOR_WHITE, false, 0, false};
        // Pions noirs (Ligne 6)
        int idx_black_pawns = board_vec_to_idx((Vector2){x, 6});
        b->board[idx_black_pawns] = (ChessPiece){PIECE_PAWN, COLOR_BLACK, false, 0, false};

        // Pièces de la dernière ligne (Noirs)
        int idx_black_rank = board_vec_to_idx((Vector2){x, 7});
        b->board[idx_black_rank] = (ChessPiece){back_rank[x], COLOR_BLACK, false, 0, false};
    }

    b->white_king_pos = (Vector2){4, 0};
    b->black_king_pos = (Vector2){4, 7};

    LOG("Board setup complete: 32 pieces placed.");
}

void board_free(ChessBoard* b) {
    board_init(b);
    LOG("Board freed: all squares reset to NONE.");
}


int board_get_piece(const ChessBoard* b, Vector2 pos, ChessPiece *buffer){
    if(!board_is_valid_pos(pos)){
        LOG("Invalid position : (%d, %d) is out of range", pos.x, pos.y); 
        return -1; 
    }

    ChessPiece piece = b->board[board_vec_to_idx(pos)];

    if(piece.type == PIECE_NONE){
        LOG("No piece at position : (%d, %d)", pos.x, pos.y); 
        return 0; 
    }

    *buffer = piece;
    return 1;
}


int board_apply_move(ChessBoard* b, const Move* m){
    if(!board_is_valid_pos(m->from) || !board_is_valid_pos(m->to)) {
        LOG("Invalid move: from (%d, %d) to (%d, %d)", m->from.x, m->from.y, m->to.x, m->to.y);
        return -1;
    }

    // Récupérer la pièce à déplacer
    ChessPiece piece;
    if(board_get_piece(b, m->from, &piece) != 1) {
        LOG("No piece at the source position: (%d, %d)", m->from.x, m->from.y);
        return -1;
    }

    // Vérifier que c'est bien le tour du joueur
    if(piece.color != b->turn) {
        LOG("Invalid move: it's %s's turn, but piece at (%d, %d) belongs to %s", 
            b->turn == COLOR_WHITE ? "WHITE" : "BLACK", m->from.x, m->from.y, 
            piece.color == COLOR_WHITE ? "WHITE" : "BLACK");
        return -2;
    }

    //TODO: Finaliser la logique d'appliquer un mouvement
}


void board_switch_turn(ChessBoard* b){
    b->turn = (b->turn == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    LOG("Turn switched: it's now %s's turn.", b->turn == COLOR_WHITE ? "WHITE" : "BLACK");
}


int board_is_empty(const ChessBoard* b, Vector2 pos){

    int found = board_get_piece(b, pos, NULL);

    if(found == -1){
        return -1;
    }

    return !found;
}


Color board_get_turn(const ChessBoard* b){
    return b->turn;
}



void board_print(const ChessBoard* b){
    ChessPiece piece;
    char *symb;
    char *fg;
    char bc[50];
    printf("    ");
    for(int i=0; i<8; i++){
        printf("%c  ", 'a'+i);
    }
    printf("\n");
    for(int i=7; i>=0; i--){
        printf(" %d ", i+1);
        for(int j=0; j<8; j++){
            piece = b->board[board_vec_to_idx((Vector2){.x = j, .y = i})];
            if((i+j)%2 == 0){
                strcpy(bc, "\033[48;5;222m");
            }else{
                strcpy(bc, "\033[48;5;52m");
            }
            symb = piece_to_symbol(&piece);
            fg = "\033[22m";
            if(piece.type != PIECE_NONE){
                if(piece.color == COLOR_WHITE) { fg = "\033[1;38;5;15m"; } 
                else { fg = "\033[1;38;5;16m"; }
            }
            printf("%s%s %s \033[0m", bc, fg, symb);
        }
        printf("\n");
    }
}