#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chessClient.h"
#include <stdbool.h>
#include <ctype.h>
#include "utils.h"
#include "chessBoard.h"

void enlever_saut_ligne(char *chaine) {
    chaine[strcspn(chaine, "\n")] = 0;
}

// Fonction pour vérifier si le coup tapé respecte le format (ex: "e2e4")
bool est_format_coup_valide(const char *coup) {
    if (strlen(coup) != 4) return false;
    if (coup[0] < 'a' || coup[0] > 'h') return false;
    if (coup[1] < '1' || coup[1] > '8') return false;
    if (coup[2] < 'a' || coup[2] > 'h') return false;
    if (coup[3] < '1' || coup[3] > '8') return false;
    return true;
}

// Convertit une lettre/chiffre en coordonnée ( 'e' -> 4, '2' -> 1)
Vector2 coord_depuis_texte(char lettre, char chiffre) {
    Vector2 v;
    v.x = lettre - 'a'; 
    v.y = chiffre - '1'; 
    return v;
}

// Cherche le coup complet correspondant à "e2e4"
bool construire_move_depuis_texte(const ChessBoard* plateau_local, const char* coup_texte, Move* move_complet) {
    Vector2 from = coord_depuis_texte(coup_texte[0], coup_texte[1]);
    Vector2 to = coord_depuis_texte(coup_texte[2], coup_texte[3]);

    // On vérifie qu'il y a bien une pièce à nous
    if (board_is_empty(plateau_local, from) == 1) {
        printf("Erreur : Il n'y a aucune pièce sur la case de départ.\n");
        return false;
    }

    // On génère tous les coups possibles pour cette pièce
    Move coups_possibles[MAX_MOVES_PER_PIECE];
    int nb_coups = board_generate_moves(plateau_local, from, coups_possibles);

    bool est_promotion = false;
    PieceType piece_choisie = PIECE_NONE;

    // On check si le coup mène à une promotion
    for (int i = 0; i < nb_coups; i++) {
        if (coups_possibles[i].to.x == to.x && coups_possibles[i].to.y == to.y) {
            if (coups_possibles[i].promotion) {
                est_promotion = true;
                break; // Dès qu'on voit que c'est une promotion, on sort pour afficher le menu
            }
        }
    }
    
    // Si promotion, on affiche le sous menu
    if (est_promotion) {
        int choix_promo = 0;
        printf("\n PROMOTION n");
        printf("Ton pion a atteint la dernière rangée \n");
        printf("En quelle pièce veux-tu le promouvoir ?\n");
        printf("1. Dame \n");
        printf("2. Tour \n");
        printf("3. Fou \n");
        printf("4. Cavalier \n");
        
        while (choix_promo < 1 || choix_promo > 4) {
            printf("Choix (1-4) : ");
            if (scanf("%d", &choix_promo) != 1) {
                while(getchar() != '\n'); // Vide le buffer en cas de mauvaise saisie
            }
        }
        while(getchar() != '\n'); // Vide le \n restant après le scanf

        switch(choix_promo) {
            case 1: 
                piece_choisie = PIECE_QUEEN; 
                break;
            case 2: 
                piece_choisie = PIECE_ROOK; 
                break;
            case 3: 
                piece_choisie = PIECE_BISHOP; 
                break;
            case 4: 
                piece_choisie = PIECE_KNIGHT; 
                break;
        }
    }

    // On récupère le bon coup
    for (int i = 0; i < nb_coups; i++) {
        if (coups_possibles[i].to.x == to.x && coups_possibles[i].to.y == to.y) {
            // S'il n'y a pas de promotion, ou si c'est la promotion avec la pièce qu'on a choisie
            if (!est_promotion || coups_possibles[i].promotion_piece == piece_choisie) {
                *move_complet = coups_possibles[i]; 
                return true;
            }
        }
    }

    printf("Erreur : Ce coup est illégal.\n");
    return false;
}

int main(int argc, char *argv[]) {
    chessClient client;
    int port_serveur = 8080;
    char ip_serveur[] = "127.0.0.1"; // localhost

    // Vérification des arguments passés dans le terminal
    if (argc == 3) {
        // L'utilisateur a fourni une IP et un port
        strncpy(ip_serveur, argv[1], sizeof(ip_serveur) - 1);
        ip_serveur[sizeof(ip_serveur) - 1] = '\0'; // Sécurité pour s'assurer que la chaîne se termine bien
        port_serveur = atoi(argv[2]); // Convertit le texte du port en entier (int)
    }

    printf("TEST DU CLIENT\n");
    
    // Initialisation du client
    chess_client_init(&client, ip_serveur, port_serveur);
    printf("Client configuré pour pointer vers %s:%d\n\n", ip_serveur, port_serveur);

    int choix;
    char pseudo[30];
    char mdp[50];
    int user_id = -1; // Variable pour récupérer l'ID

    // Menu interactif
    printf("Que veux-tu faire ?\n");
    printf("1. S'inscrire (Register)\n");
    printf("2. Se connecter (Login)\n");
    printf("Choix (1 ou 2) : ");
    
    if (scanf("%d", &choix) != 1) return 1;
    getchar(); // Permet de consommer le saut de ligne restant après le scanf

    // Saisie des identifiants
    printf("Pseudo : ");
    fgets(pseudo, sizeof(pseudo), stdin);
    enlever_saut_ligne(pseudo);

    printf("Mot de passe : ");
    fgets(mdp, sizeof(mdp), stdin);
    enlever_saut_ligne(mdp);

    bool succes = false;

    // Exécution de la logique réseau
    if (choix == 1) {
        printf("\n[ ] Tentative d'inscription...\n");
        succes = chess_client_register(&client, pseudo, mdp, &user_id);
    } 
    else if (choix == 2) {
        printf("\n[ ] Tentative de connexion...\n");
        succes = chess_client_login(&client, pseudo, mdp, &user_id);
    } 
    else {
        printf("Choix invalide.\n");
        return 1;
    }

    // Affichage du résultat final
    if (succes) {
        printf("\nSUCCÈS ! L'opération a fonctionné.\n");
        printf("-> ID récupéré : %d\n", user_id);
        
        // Boucle de jeu
        // TODO : init du plateau avec les données reçues du serveur
        ChessBoard plateau_local; 
        board_setup_classic(&plateau_local); // Pour tester, on met le plateau de base

        char coup_texte[10];
        bool online = true;

        printf("\n=== LA PARTIE COMMENCE ===\n");
        board_print(&plateau_local); // Affiche l'échiquier dans le terminal 

        while (online) {
            int choix_menu;
            printf("\n=== MENU PRINCIPAL ===\n");
            printf("1) Partie Rapide\n");
            printf("2) Rejoindre un salon\n");
            printf("3) Consulter l'historique\n");
            printf("4) Se déconnecter\n");
            printf("Choix (1-4) : ");

            if (scanf("%d", &choix_menu) != 1) {
                while(getchar() != '\n'); // Vide le buffer
                continue;
            }
            while(getchar() != '\n'); // Consomme le saut de ligne

            switch (choix_menu) {
                case 1:
                    printf("\n[ ] Recherche de Partie Rapide... (En cours de développement)\n");
                    // TODO: Envoyer REQ_JOIN_GAME_ROOM (matchmaking), recevoir ports UDP, puis lancer la boucle de jeu
                    break;
                case 2:
                    printf("\n[ ] Rejoindre un salon... (En cours de développement)\n");
                    // TODO: Demander ID du salon, envoyer REQ_JOIN_GAME_ROOM, recevoir ports UDP, puis lancer boucle de jeu
                    break;
                case 3:
                    printf("\n[ ] Historique des parties... (En cours de développement)\n");
                    // TODO: Envoyer une requête HTTP ou TCP pour récupérer la liste des parties jouées
                    break;
                case 4:
                    printf("\nDéconnexion en cours...\n");
                    // TODO: Optionnel : prévenir le serveur de la déconnexion
                    printf("À bientôt !\n");
                    online = false; // Fait sortir de la boucle et terminer le programme
                    break;
                default:
                    printf("\n/!\\ Choix invalide. Veuillez sélectionner une option entre 1 et 4.\n");
                    break;
            }
        }

    } else {
        printf("\nÉCHEC.\n");
    }

    return 0;
}