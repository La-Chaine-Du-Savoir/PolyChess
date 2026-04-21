#include <stdio.h>
#include <stdlib.h>
#include "storageManager.h"
#include "chessHistory.h"

// Petite fonction pour générer les coups plus facilement
Move create_move(int x_from, int y_from, int x_to, int y_to) {
    Move m = {0};
    m.from.x = x_from;
    m.from.y = y_from;
    m.to.x = x_to;
    m.to.y = y_to;
    return m;
}

int main() {
    StorageManager sm;
    
    if (!storage_manager_init(&sm, "users.data", "histories.data")) {
        printf("Erreur d'initialisation du StorageManager.\n");
        return 1;
    }

    printf("Génération de fausses parties en cours...\n");

    // FAUSSE PARTIE 1 : Le coup du berger
    ChessHistory h1;
    // On met ID (6) en Blancs
    char pseudo_blanc1[30] = "AZE";
    char pseudo_noir1[30] = "Garry_Kasparov";
    chess_history_init(&h1, 6, pseudo_blanc1, 99, pseudo_noir1);
    
    Move berger[] = {
        create_move(4, 1, 4, 3), // 1. Blanc: e2-e4
        create_move(4, 6, 4, 4), // 1. Noir:  e7-e5
        create_move(5, 0, 2, 3), // 2. Blanc: f1-c4 (Fou)
        create_move(1, 7, 2, 5), // 2. Noir:  b8-c6 (Cavalier)
        create_move(3, 0, 7, 4), // 3. Blanc: d1-h5 (Dame)
        create_move(6, 7, 5, 5), // 3. Noir:  g8-f6 (Cavalier)
        create_move(7, 4, 5, 6)  // 4. Blanc: h5-f7 (Dame mate)
    };

    for(int i = 0; i < 7; i++) {
        chess_history_add_move(&h1, &berger[i]);
    }
    chess_history_set_result(&h1, WHITE_WINS);
    storage_manager_add_history(&sm, &h1);
    printf("- Partie 1 ajoutée : Toi vs Garry_Kasparov (Coup du berger, 7 coups)\n");


    //  FAUSSE PARTIE 2 : ouverture Ruy Lopez 
    ChessHistory h2;
    // On met ID (6) en Noirs
    char pseudo_blanc2[30] = "AZE";
    char pseudo_noir2[30] = "Magnus_Carlsen";
    chess_history_init(&h2, 10, pseudo_blanc2, 6, pseudo_noir2); 
    
    Move ruy_lopez[] = {
        create_move(4, 1, 4, 3), // 1. Blanc: e2-e4
        create_move(4, 6, 4, 4), // 1. Noir:  e7-e5
        create_move(6, 0, 5, 2), // 2. Blanc: g1-f3
        create_move(1, 7, 2, 5), // 2. Noir:  b8-c6
        create_move(5, 0, 1, 4), // 3. Blanc: f1-b5 (L'espagnole)
        create_move(0, 6, 0, 5), // 3. Noir:  a7-a6
        create_move(1, 4, 0, 3), // 4. Blanc: b5-a4
        create_move(6, 7, 5, 5), // 4. Noir:  g8-f6
        create_move(3, 1, 3, 2), // 5. Blanc: d2-d3
        create_move(1, 6, 1, 4), // 5. Noir:  b7-b5
        create_move(0, 3, 1, 2), // 6. Blanc: a4-b3
        create_move(5, 7, 2, 4)  // 6. Noir:  f8-c5
    };

    for(int i = 0; i < 12; i++) {
        chess_history_add_move(&h2, &ruy_lopez[i]);
    }

    chess_history_set_result(&h2, DRAW);
    storage_manager_add_history(&sm, &h2);
    printf("- Partie 2 ajoutée : Magnus_Carlsen vs Toi (Ouverture Ruy Lopez, 12 coups)\n");

    // Les stats
    User player;
    int player_id = 6; 
    
    printf("Recherche du joueur ID %d...\n", player_id);
    
    if (storage_manager_get_user_by_id(&sm, player_id, &player)) {
        // On modifie les stats 
        player.wins = 452;
        player.losses = 12;
        player.draws = 34;
        
        // Calcul du ratio
        int total = player.wins + player.losses + player.draws;
        player.ratio = (float)player.wins / total;
        
        // On sauvegarde dans le fichier
        if (storage_manager_update_user(&sm, &player)) {
            printf("[+] Succès ! Le joueur '%s' a maintenant %d victoires.\n", player.username, player.wins);
        } else {
            printf("[-] Erreur lors de la sauvegarde.\n");
        }
    } else {
        printf("[-] Joueur introuvable. Vérifie que l'ID est correct.\n");
    }

    // Nettoyage
    storage_manager_free(&sm);
    printf("Terminé ! Le fichier histories.data est rempli de vrais matchs.\n");

    return 0;
}