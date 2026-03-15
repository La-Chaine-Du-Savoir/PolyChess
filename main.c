#include <stdio.h>
#include <stdlib.h>
#include "chessBoard.h"
#include "chessPiece.h"
#include "storageManager.h" // N'oublie pas l'inclusion de ton nouveau manager

int main() {
    // ==========================================
    // 1. TEST DU STORAGE MANAGER (Nouvelle API)
    // ==========================================
    printf("--- Test du Storage Manager ---\n");

    StorageManager sm;
    // Initialisation avec le nom du fichier de test
    if (!storage_manager_init(&sm, "users.dat")) {
        fprintf(stderr, "Erreur fatale : impossible d'initialiser le stockage.\n");
        return 1;
    }

    User player;
    const char* testPlayerName = "MagnusCarlsen";

    // Test : On cherche si le joueur existe déjà
    if (storage_manager_get_user_by_pseudo(&sm, testPlayerName, &player)) {
        printf("Joueur existant trouve : %s (ID: %d) - Victoires : %d\n", 
               player.username, player.id, player.wins);
               
        // Test : On met à jour ses statistiques
        player.wins += 1;
        if (storage_manager_update_user(&sm, &player)) {
            printf("-> Mise a jour reussie. Nouvelles victoires : %d\n", player.wins);
        }
    } else {
        // Test : Création du joueur s'il n'existe pas
        printf("Joueur '%s' introuvable. Creation en cours...\n", testPlayerName);
        if (storage_manager_create_user(&sm, testPlayerName, "motdepasse123", &player)) {
            printf("-> Creation reussie ! Bienvenue %s, ton ID est %d.\n", 
                   player.username, player.id);
        } else {
            printf("-> Erreur lors de la creation du joueur.\n");
        }
    }

    // Très important : on libère les ressources (mutex + mémoire du chemin)
    storage_manager_free(&sm);
    printf("Stockage ferme et memoire liberee proprement.\n\n");


    // ==========================================
    // 2. TEST DE L'ECHIQUIER (Ton code)
    // ==========================================
    printf("--- Test de l'Echiquier ---\n");
    
    ChessBoard b;
    board_setup_classic(&b);
    board_print(&b);
    
    Move moves[MAX_MOVES_PER_PIECE];
    
    // Note : (6, 1) correspond à g2 si y=0 est la ligne 1, ou g1 si la grille a une disposition spécifique.
    int n = board_generate_moves(&b, (Vector2){6, 1}, moves); 
    
    printf("Moves for piece at (6, 1):\n");
    if (n == 0) {
        printf("  Aucun mouvement possible.\n");
    }
    
    for(int i = 0; i < n; i++) {
        printf("  Move to %c%d%s\n", 
               'a' + moves[i].to.x, 
               moves[i].to.y + 1, 
               moves[i].capture ? " (capture)" : "");
    }

    return 0;
}