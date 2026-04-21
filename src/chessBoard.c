#include "chessBoard.h"

#include "chessPiece.h"
#include "utils.h"
#include <stdio.h>
#include <string.h>

#define PUSH_MOVE(_to, _capture, _is_castle, _is_ep, _prom, _prom_piece) \
    { \
        if(count < MAX_MOVES_PER_PIECE) { \
            buffer[count++] = (Move){ .from = pos, .to = (_to), .capture = (_capture), .is_castling = (_is_castle), .is_en_passant = (_is_ep), .promotion = (_prom), .promotion_piece = (_prom_piece) }; \
        } \
    }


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

    if(buffer) {
        *buffer = piece;
    }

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

    int from_idx = board_vec_to_idx(m->from);
    int to_idx = board_vec_to_idx(m->to);

    // Indique si le coup est un coup de pion ou une capture (règle des 50 coups)
    bool is_pawn_move = (piece.type == PIECE_PAWN);
    bool did_capture = false;

    // Gérer la prise en passant : le pion capturé se trouve sur la même rangée que la source
    if(m->is_en_passant){
        Vector2 cap_pos = (Vector2){ .x = m->to.x, .y = m->from.y };
        int cap_idx = board_vec_to_idx(cap_pos);
        ChessPiece cap;
        board_get_piece(b, cap_pos, &cap);
        if(cap.type == PIECE_PAWN && cap.color != piece.color){
            // supprimer le pion capturé
            b->board[cap_idx].type = PIECE_NONE;
            b->board[cap_idx].color = COLOR_NONE;
            did_capture = true;
        }
    }

    // Gérer le roque : déplacer la tour en conséquence
    if(m->is_castling && piece.type == PIECE_KING){
        Vector2 rook_from, rook_to;
        if(m->to.x > m->from.x){
            // roque côté roi (king-side)
            rook_from = (Vector2){7, m->from.y};
            rook_to   = (Vector2){5, m->from.y};
        } else {
            // roque côté dame (queen-side)
            rook_from = (Vector2){0, m->from.y};
            rook_to   = (Vector2){3, m->from.y};
        }
        int r_from_idx = board_vec_to_idx(rook_from);
        int r_to_idx = board_vec_to_idx(rook_to);
        b->board[r_to_idx] = b->board[r_from_idx];
        b->board[r_to_idx].has_moved = true;
        b->board[r_from_idx].type = PIECE_NONE;
        b->board[r_from_idx].color = COLOR_NONE;
    }

    // Si la destination contient une pièce ennemie (capture normale), la retirer
    ChessPiece dst = b->board[to_idx];
    if(dst.type != PIECE_NONE && dst.color != piece.color){
        did_capture = true;
        b->board[to_idx].type = PIECE_NONE;
        b->board[to_idx].color = COLOR_NONE;
    }

    // Déplacer la pièce vers la destination
    ChessPiece moved = piece;

    // Gérer la promotion
    if(m->promotion){
        moved.type = m->promotion_piece;
        moved.is_promoted = true;
    }

    moved.has_moved = true;
    moved.last_move_turn = b->move_count + 1;

    // Place moved piece
    b->board[to_idx] = moved;
    // Clear source
    b->board[from_idx].type = PIECE_NONE;
    b->board[from_idx].color = COLOR_NONE;

    // Mettre à jour la position du roi si nécessaire
    if(piece.type == PIECE_KING){
        if(piece.color == COLOR_WHITE) b->white_king_pos = m->to;
        else b->black_king_pos = m->to;
    }

    // Mettre à jour la cible d'en-passant : si le pion a avancé de deux cases, définir la cible
    if(is_pawn_move && (m->to.y == m->from.y + 2 || m->to.y == m->from.y - 2)){
        // case se situant derrière le pion (celle susceptible d'être prise en en-passant)
        int dir = (piece.color == COLOR_WHITE) ? 1 : -1;
        b->en_passant_target = (Vector2){ .x = m->from.x, .y = m->from.y + dir };
    } else {
        b->en_passant_target = (Vector2){ -1, -1 };
    }

    // Mettre à jour le compteur des cinquante coups
    if(is_pawn_move || did_capture){
        b->fifty_move_clock = 0;
    } else {
        b->fifty_move_clock++;
    }

    // Incrémenter le compteur de coups et changer de joueur
    b->move_count++;
    board_switch_turn(b);

    return 1;
}


void board_switch_turn(ChessBoard* b){
    b->turn = (b->turn == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    //LOG("Turn switched: it's now %s's turn.", b->turn == COLOR_WHITE ? "WHITE" : "BLACK");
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


int generate_all_moves(const ChessBoard* b, Vector2 pos, Move buffer[]){
    if(!board_is_valid_pos(pos)) return -1;

    ChessPiece p = b->board[board_vec_to_idx(pos)];
    if(p.type == PIECE_NONE) return 0;

    int count = 0;

    /* Pawn moves */
    if(p.type == PIECE_PAWN) {
        int dir = (p.color == COLOR_WHITE) ? 1 : -1;
        int start_rank = (p.color == COLOR_WHITE) ? 1 : 6;
        int promote_rank = (p.color == COLOR_WHITE) ? 7 : 0;

        Vector2 one = { pos.x, pos.y + dir };
        if(board_is_valid_pos(one)){
            ChessPiece dst = b->board[board_vec_to_idx(one)];
            if(dst.type == PIECE_NONE){
                bool prom = (one.y == promote_rank);
                if(prom){
                    PUSH_MOVE(one, false, false, false, true, PIECE_QUEEN);
                    PUSH_MOVE(one, false, false, false, true, PIECE_ROOK);
                    PUSH_MOVE(one, false, false, false, true, PIECE_BISHOP);
                    PUSH_MOVE(one, false, false, false, true, PIECE_KNIGHT);
                } else {
                    PUSH_MOVE(one, false, false, false, false, PIECE_NONE);
                }

                /* two squares on first move */
                Vector2 two = { pos.x, pos.y + 2*dir };
                if(pos.y == start_rank && board_is_valid_pos(two)){
                    ChessPiece dst2 = b->board[board_vec_to_idx(two)];
                    if(dst2.type == PIECE_NONE){
                        PUSH_MOVE(two, false, false, false, false, PIECE_NONE);
                    }
                }
            }
        }

        /* captures */
        for(int dx = -1; dx <= 1; dx += 2){
            Vector2 cap = { pos.x + dx, pos.y + dir };
            if(!board_is_valid_pos(cap)) continue;
            ChessPiece dst = b->board[board_vec_to_idx(cap)];
            if(dst.type != PIECE_NONE && dst.color != p.color){
                bool prom = (cap.y == promote_rank);
                if(prom){
                    PUSH_MOVE(cap, true, false, false, true, PIECE_QUEEN);
                    PUSH_MOVE(cap, true, false, false, true, PIECE_ROOK);
                    PUSH_MOVE(cap, true, false, false, true, PIECE_BISHOP);
                    PUSH_MOVE(cap, true, false, false, true, PIECE_KNIGHT);
                } else {
                    PUSH_MOVE(cap, true, false, false, false, PIECE_NONE);
                }
            } else {
                /* en-passant capture */
                if(board_is_valid_pos(b->en_passant_target) && b->en_passant_target.x == cap.x && b->en_passant_target.y == cap.y){
                    PUSH_MOVE(cap, true, false, true, false, PIECE_NONE);
                }
            }
        }

        return count;
    }

    /* Knight moves */
    if(p.type == PIECE_KNIGHT){
        const int kx[8] = {1,2,2,1,-1,-2,-2,-1};
        const int ky[8] = {2,1,-1,-2,-2,-1,1,2};
        for(int i=0;i<8;i++){
            Vector2 to = { pos.x + kx[i], pos.y + ky[i] };
            if(!board_is_valid_pos(to)) continue;
            ChessPiece dst = b->board[board_vec_to_idx(to)];
            if(dst.type == PIECE_NONE) {
                PUSH_MOVE(to, false, false, false, false, PIECE_NONE);
            } else if(dst.color != p.color) {
                PUSH_MOVE(to, true, false, false, false, PIECE_NONE);
            }
        }
        return count;
    }

    /* Sliding pieces: rook, bishop, queen */
    if(p.type == PIECE_ROOK || p.type == PIECE_BISHOP || p.type == PIECE_QUEEN){
        const int dx_rook[4] = {1,-1,0,0};
        const int dy_rook[4] = {0,0,1,-1};
        const int dx_bishop[4] = {1,1,-1,-1};
        const int dy_bishop[4] = {1,-1,1,-1};
        int dirx[8]; int diry[8];
        int nd = 0;
        if(p.type == PIECE_ROOK){ for(int i=0;i<4;i++){dirx[nd]=dx_rook[i]; diry[nd]=dy_rook[i]; nd++;}} 
        else if(p.type == PIECE_BISHOP){ for(int i=0;i<4;i++){dirx[nd]=dx_bishop[i]; diry[nd]=dy_bishop[i]; nd++;}} 
        else { for(int i=0;i<4;i++){dirx[nd]=dx_rook[i]; diry[nd]=dy_rook[i]; nd++;} for(int i=0;i<4;i++){dirx[nd]=dx_bishop[i]; diry[nd]=dy_bishop[i]; nd++;} }

        for(int d=0; d<nd; d++){
            int sx = dirx[d];
            int sy = diry[d];
            Vector2 cur = { pos.x + sx, pos.y + sy };
            while(board_is_valid_pos(cur)){
                ChessPiece dst = b->board[board_vec_to_idx(cur)];
                if(dst.type == PIECE_NONE){
                    PUSH_MOVE(cur, false, false, false, false, PIECE_NONE);
                } else {
                    if(dst.color != p.color) PUSH_MOVE(cur, true, false, false, false, PIECE_NONE);
                    break;
                }
                cur.x += sx; cur.y += sy;
            }
        }
        return count;
    }

    if(p.type == PIECE_KING){
        for(int dx=-1; dx<=1; dx++) for(int dy=-1; dy<=1; dy++){
            if(dx==0 && dy==0) continue;
            Vector2 to = { pos.x + dx, pos.y + dy };
            if(!board_is_valid_pos(to)) continue;
            ChessPiece dst = b->board[board_vec_to_idx(to)];
            if(dst.type == PIECE_NONE) {
                PUSH_MOVE(to, false, false, false, false, PIECE_NONE);
            } else if(dst.color != p.color) {
                PUSH_MOVE(to, true, false, false, false, PIECE_NONE);
            }
        }

        // Roque
        if(!p.has_moved){
            Vector2 rook_pos_k = {7, pos.y};
            ChessPiece rook_k = b->board[board_vec_to_idx(rook_pos_k)];
            if(rook_k.type == PIECE_ROOK && rook_k.color == p.color && !rook_k.has_moved){
                bool empty_between = true;
                for(int x = pos.x+1; x < 7; x++){
                    Vector2 s = {x, pos.y}; if(b->board[board_vec_to_idx(s)].type != PIECE_NONE) { empty_between = false; break; }
                }
                if(empty_between){ Vector2 to = {pos.x + 2, pos.y}; PUSH_MOVE(to, false, true, false, false, PIECE_NONE); }
            }
            Vector2 rook_pos_q = {0, pos.y};
            ChessPiece rook_q = b->board[board_vec_to_idx(rook_pos_q)];
            if(rook_q.type == PIECE_ROOK && rook_q.color == p.color && !rook_q.has_moved){
                bool empty_between = true;
                for(int x = pos.x-1; x > 0; x--){
                    Vector2 s = {x, pos.y}; if(b->board[board_vec_to_idx(s)].type != PIECE_NONE) { empty_between = false; break; }
                }
                if(empty_between){ Vector2 to = {pos.x - 2, pos.y}; PUSH_MOVE(to, false, true, false, false, PIECE_NONE); }
            }
        }

        return count;
    }

    return count;
}

bool is_square_attacked(const ChessBoard* b, Vector2 target, Color def_color) {
    Color opp_color = (def_color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    int p_dir = (def_color == COLOR_WHITE) ? 1 : -1;

    // Directions de parcours sur le plateau (Pions, Fous, Tours, Reine et Roi)
    const int dx[] = {0, 0, 1, -1, 1, 1, -1, -1};
    const int dy[] = {1, -1, 0, 0, 1, -1, 1, -1};

    for (int i = 0; i < 8; i++) {
        Vector2 cur = {target.x + dx[i], target.y + dy[i]};
        int step = 1;
        bool end = false;
        while (board_is_valid_pos(cur) && !end) {
            ChessPiece p = b->board[board_vec_to_idx(cur)];
            if (p.type != PIECE_NONE && p.color == opp_color) {
                // Vérifie si la pièce ennemie peut attaquer dans cette direction et à cette distance
                if (i < 4 && (p.type == PIECE_ROOK || p.type == PIECE_QUEEN)) return true;
                if (i >= 4 && (p.type == PIECE_BISHOP || p.type == PIECE_QUEEN)) return true;
                if (step == 1 && p.type == PIECE_KING) return true;
                if (step == 1 && i >= 4 && p.type == PIECE_PAWN && dy[i] == p_dir) return true;
                end = true; // Pièce rencontrée non dangereuse fin de la recherche dans cette direction
            }
            cur.x += dx[i]; cur.y += dy[i];
            step++;
        }
    }

    // Cavaliers
    const int kx[] = {1, 2, 2, 1, -1, -2, -2, -1};
    const int ky[] = {2, 1, -1, -2, -2, -1, 1, 2};
    for (int i = 0; i < 8; i++) {
        Vector2 pos = {target.x + kx[i], target.y + ky[i]};
        if (board_is_valid_pos(pos)) {
            ChessPiece p = b->board[board_vec_to_idx(pos)];
            if (p.type == PIECE_KNIGHT && p.color == opp_color) return true;
        }
    }
    return false;
}


int board_generate_moves(const ChessBoard* b, Vector2 pos, Move buffer[MAX_MOVES_PER_PIECE]) {
    Move temp_buffer[MAX_MOVES_PER_PIECE];
    int count = generate_all_moves(b, pos, temp_buffer);
    int valid = 0;

    if (count <= 0) return 0;
    
    ChessPiece p = b->board[board_vec_to_idx(pos)];

    for (int i = 0; i < count; i++) {
        Move m = temp_buffer[i];

        if (m.is_castling) {
            if (is_square_attacked(b, pos, p.color)) continue;
            Vector2 pass = {pos.x + (m.to.x > pos.x ? 1 : -1), pos.y};
            if (is_square_attacked(b, pass, p.color)) continue;
        }

        // On simule le coup
        ChessBoard sim = *b;
        sim.turn = p.color;
        board_apply_move(&sim, &m);

        Vector2 k_pos = (p.color == COLOR_WHITE) ? sim.white_king_pos : sim.black_king_pos;
        if (!is_square_attacked(&sim, k_pos, p.color)) {
            if (buffer != NULL) buffer[valid] = m;
            valid++;
        }
    }
    return valid;
}


bool board_piece_has_moves(const ChessBoard* b, Vector2 pos){
    Move buffer[MAX_MOVES_PER_PIECE];
    int count = board_generate_moves(b, pos, buffer);
    return count > 0;
}


bool board_is_valid_move(const ChessBoard* b,const Move *m){
    Move buffer[MAX_MOVES_PER_PIECE];
    int count = board_generate_moves(b, m->from, buffer);

    int i=0;
    while(i<count && !move_equals(m, &buffer[i])){
        i++;
    }

    return i<count;
}

GameState board_get_state(const ChessBoard* b) {
    if (b == NULL) return GAME_ONGOING;

    if (b->fifty_move_clock >= 100) {
        return GAME_DRAW_50_MOVES;
    }

    bool has_legal_moves = false;

    int x = 0;
    while (x < 8 && !has_legal_moves) {
        int y = 0;
        while (y < 8 && !has_legal_moves) {
            Vector2 pos = {x, y};
            ChessPiece p;
            if (board_get_piece(b, pos, &p) == 1 && p.color == b->turn) {
                if (board_piece_has_moves(b, pos)) {
                    has_legal_moves = true;
                }
            }
            y++;
        }
        x++;
    }

    if (has_legal_moves) {
        return GAME_ONGOING;
    }

    Vector2 king_pos = (b->turn == COLOR_WHITE) ? b->white_king_pos : b->black_king_pos;
    if (is_square_attacked(b, king_pos, b->turn)) {
        return GAME_CHECKMATE;
    }

    return GAME_STALEMATE;
}

Color board_get_winner(const ChessBoard* b) {
    if (board_get_state(b) == GAME_CHECKMATE) {
        return (b->turn == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    }
    return COLOR_NONE;
}

void board_print(const ChessBoard* b){
    ChessPiece piece;
    const char *symb;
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
        printf(" %d\n", i+1);
    }
    
    printf("    ");
    for(int i=0; i<8; i++){
        printf("%c  ", 'a'+i);
    }
    printf("\n");
}

bool move_equals(const Move *m1, const Move *m2) {
    if (m1 == NULL || m2 == NULL) return m1 == m2;

    return m1->from.x == m2->from.x &&
           m1->from.y == m2->from.y &&
           m1->to.x   == m2->to.x   &&
           m1->to.y   == m2->to.y   &&
           m1->capture == m2->capture &&
           m1->is_castling == m2->is_castling &&
           m1->is_en_passant == m2->is_en_passant &&
           m1->promotion == m2->promotion &&
           (!m1->promotion || m1->promotion_piece == m2->promotion_piece);
}

uint32_t calculate_board_hash(const ChessBoard *board) {
    uint32_t hash = 2166136261u; // Offset basis FNV
    const uint8_t *ptr = (const uint8_t *)board;

    for (size_t i = 0; i < sizeof(ChessBoard); i++) {
        hash ^= ptr[i];
        hash *= 16777619u; // FNV prime
    }

    return hash;
}