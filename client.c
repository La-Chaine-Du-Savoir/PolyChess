#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chessClient.h"
#include <stdbool.h>
#include <ctype.h>
#include "utils.h"
#include "chessBoard.h"
#include <unistd.h>
#include <pthread.h>
#include "gameroomUdpPackets.h"

// Déclarations des fonctions
void rejoindre_matchmaking(chessClient *client, PoolType type, int pool_id);
void lancer_partie(chessClient *client, const char *salon_ip, int salon_port);
void prochaine_etape_tournoi(chessClient *client);
void afficher_historique(chessClient *client);
void afficher_profil(chessClient *client);
void rejoindre_spectateur(chessClient *client);

// Structs et utilitaires
//------------------------

// Les arguments que l'on va passer au thread d'écoute
typedef struct {
    int udp_socket;
    ChessBoard *plateau;
    pthread_mutex_t *mutex_affichage;
    bool *partie_en_cours;
    Color player_color;
} ThreadArgsUDP;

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

// Threads UDP (Tchat et Plateau)
//------------------------

// Le thread qui écoute les messages des autres joueurs
void* ecouter_tchat_udp(void* arg) {
    int sock = *(int*)arg;
    UdpChatPacket paquet_recu;

    while (1) {
        // Attend un message UDP
        ssize_t bytes = recvfrom(sock, &paquet_recu, sizeof(UdpChatPacket), 0, NULL, NULL);
        if (bytes == sizeof(UdpChatPacket) && paquet_recu.type == UDP_TYPE_CHAT_MSG) {
            paquet_recu.text[sizeof(paquet_recu.text) - 1] = '\0'; // On s'assure que c'est une chaîne valide
            
            // "\r\033[K" efface la ligne actuelle (le "> " du joueur)
            // pour afficher le message reçu proprement, puis remet le "> " en dessous
            printf("\r\033[K%s\n> ", paquet_recu.text);
            fflush(stdout);
        }
    }
    return NULL;
}

// La boucle principale du terminal de Tchat
int lancer_client_tchat(const char* ip, int port, int user_id, const char* username) {
    int udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &server_addr.sin_addr);

    UdpHelloPacket hello_pkt = { .user_id = user_id };
    sendto(udp_sock, &hello_pkt, sizeof(hello_pkt), 0, (struct sockaddr*)&server_addr, sizeof(server_addr));

    pthread_t thread;
    pthread_create(&thread, NULL, ecouter_tchat_udp, &udp_sock);

    printf("=== TCHAT DU SALON ===\nTu es connecté ! Tape ton message et fais Entrée. (Tape 'quit' pour quitter)\n\n");

    char message[256];
    while (1) {
        printf("> ");
        fgets(message, sizeof(message), stdin);
        enlever_saut_ligne(message);
        if (strcmp(message, "quit") == 0) break;

        UdpChatPacket chat_pkt;
        chat_pkt.type = UDP_TYPE_CHAT_MSG;
        chat_pkt.sender_id = user_id;
        snprintf(chat_pkt.text, sizeof(chat_pkt.text), "[%.30s] : %.210s", username, message);
        sendto(udp_sock, &chat_pkt, sizeof(UdpChatPacket), 0, (struct sockaddr*)&server_addr, sizeof(server_addr));    
    }

    pthread_cancel(thread);
    pthread_join(thread, NULL);
    close(udp_sock);
    return 0;
}

// La fonction qui sera exécutée par le thread en arrière-plan
void* ecouter_plateau_udp(void* arguments) {
    ThreadArgsUDP *args = (ThreadArgsUDP*)arguments;

    UdpBoardChannelPacket paquet_recu; // <-- NOUVELLE STRUCTURE
    uint32_t last_known_hash = 0;

    while (*(args->partie_en_cours)) {
        ssize_t bytes = recvfrom(args->udp_socket, &paquet_recu, sizeof(UdpBoardChannelPacket), 0, NULL, NULL);

        if (bytes == sizeof(UdpBoardChannelPacket)) {
            
            
            // Cas 1: Le serveur nous envoie une mise à jour du plateau
            if (paquet_recu.type == UDP_TYPE_BOARD_PACKET) {
                // On vérifie le hash pour ne pas réafficher le même plateau 100 fois
                if (paquet_recu.payload.board_state.hash != last_known_hash) {
                    last_known_hash = paquet_recu.payload.board_state.hash;

                    pthread_mutex_lock(args->mutex_affichage);
                    *(args->plateau) = paquet_recu.payload.board_state.board;

                    printf("\r\033[K\n=== ÉCHIQUIER ===\n");
                    if (args->player_color == COLOR_WHITE) {
                        printf("Tu joues les BLANCS (Tes pièces sont en bas)\n");
                    } else if (args->player_color == COLOR_BLACK) {
                        printf("Tu joues les NOIRS (Tes pièces sont en haut)\n");
                    } else {
                        printf("Mode Spectateur (Tu observes la partie)\n");
                    }
                    board_print(args->plateau);
                    
                    GameState state = board_get_state(args->plateau);
                    
                    if (state != GAME_ONGOING) {
                        *(args->partie_en_cours) = false; 
                        
                        if (state == GAME_CHECKMATE) {
                            Color gagnant = board_get_winner(args->plateau);
                            printf("\nÉCHEC ET MAT ! Les %s ont gagné.\n", gagnant == COLOR_WHITE ? "Blancs" : "Noirs");
                        } else {
                            printf("\nMATCH NUL (Égalité ou Pat).\n");
                        }
                        printf("-> Appuie sur Entrée pour quitter le salon...\n");
                    } else {
                        Color turn = board_get_turn(args->plateau);
                        printf("\n>> Tour des %s.\n", turn == COLOR_WHITE ? "BLANCS" : "NOIRS");
                        printf("Coup (ex: e2e4) ou 'quit' : ");
                    }

                    fflush(stdout); 
                    pthread_mutex_unlock(args->mutex_affichage);
                }
            }
            // Cas 2 : Le serveur nous prévient que l'adversaire a fui 
            else if (paquet_recu.type == UDP_TYPE_SERVER_ABANDON) {
                Color looser_color = paquet_recu.payload.abandon_payload.quitter_color;

                if (args->player_color == looser_color) {
                    continue; 
                }
                pthread_mutex_lock(args->mutex_affichage);
                
                // On signale à la boucle principale qu'il faut s'arrêter
                *(args->partie_en_cours) = false;

                const char* looser_str = (looser_color == COLOR_WHITE) ? "Blancs" : "Noirs";
                
                printf("\r\033[K\n[!] ATTENTION !\n");
                printf("Le joueur des %s a bandonné la partie !\n", looser_str);
                
                // On vérifie si on est le joueur adverse (le gagnant) ou un simple spectateur
                if (args->player_color != COLOR_NONE && args->player_color != looser_color) {
                    printf("Tu remportes la victoire par forfait.\n");
                } else if (args->player_color == COLOR_NONE) {
                    // Message pour les viewers
                    printf("Fin de la diffusion : Victoire par forfait des %s.\n", looser_color == COLOR_WHITE ? "Noirs" : "Blancs");
                }
                
                printf("-> Appuie sur Entrée pour quitter...\n");
                
                fflush(stdout); 
                pthread_mutex_unlock(args->mutex_affichage);
            }
        }
    }
    return NULL;
}

// Logique de jeu Gameroom
//------------------------

void lancer_partie(chessClient *client, const char *salon_ip, int salon_port) {
    chessClient salon_client;
    chess_client_init(&salon_client, salon_ip, salon_port);
    salon_client.current_user_id = client->current_user_id;
    strcpy(salon_client.current_username, client->current_username);

    chessRequest join_req = { .type = REQ_JOIN_GAME_ROOM };
    join_req.content.join_game_content.user_id = client->current_user_id;
    chessResponse join_res;
    
    if (!send_request_and_get_response(&salon_client, &join_req, &join_res) || !join_res.content.join_game_content.success) {
        printf("[-] Impossible de rejoindre le salon.\n");
        return;
    }

    int port_tchat = join_res.content.join_game_content.chat_udp_port;
    int port_plateau = join_res.content.join_game_content.board_udp_port;
    
    printf("[+] Connecté au salon !\n\n=======================================================\n");
    printf("POUR REJOINDRE LE TCHAT :\n");
    printf("   ./build/client --chat %s %d %d \"%s\"\n", salon_ip, port_tchat, client->current_user_id, client->current_username);
    printf("=======================================================\n\n");
    
    // Init UDP Board
    int udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in server_board_addr = {0};
    server_board_addr.sin_family = AF_INET;
    server_board_addr.sin_port = htons(port_plateau);
    inet_pton(AF_INET, salon_ip, &server_board_addr.sin_addr);

    UdpHelloPacket hello_pkt = { .user_id = client->current_user_id };
    sendto(udp_sock, &hello_pkt, sizeof(hello_pkt), 0, (struct sockaddr*)&server_board_addr, sizeof(server_board_addr));
    printf("[ ] Paquet HELLO envoyé sur le canal UDP du plateau.\n");

    ChessBoard plateau_local; 
    board_setup_classic(&plateau_local);
    bool partie_en_cours = true;
    char coup_texte[10];
    
    pthread_mutex_t mutex_affichage;
    pthread_mutex_init(&mutex_affichage, NULL);

    Color myColor = join_res.content.join_game_content.player_color;
    ThreadArgsUDP thread_args = { udp_sock, &plateau_local, &mutex_affichage, &partie_en_cours, myColor };
    pthread_t udp_thread;
    pthread_create(&udp_thread, NULL, ecouter_plateau_udp, &thread_args);

    pthread_mutex_lock(&mutex_affichage);
    printf("\n=== LA PARTIE COMMENCE ===\n");
    board_print(&plateau_local);
    pthread_mutex_unlock(&mutex_affichage);

    // Boucle de frappe clavier
    while (partie_en_cours) {
        fgets(coup_texte, sizeof(coup_texte), stdin);
        enlever_saut_ligne(coup_texte);

        if (!partie_en_cours) break;

        if (strcmp(coup_texte, "quit") == 0 || strcmp(coup_texte, "quitter") == 0) {
            printf("\n[ ] Abandon en cours...\n");
            partie_en_cours = false;
            
            // Un spectateur "quitte" normalement, un joueur "abandonne"
            if (myColor == COLOR_NONE) {
                printf("\n[ ] Sortie du mode spectateur...\n");
                chessRequest leave_req = { .type = REQ_LEAVE_GAME_ROOM };
                leave_req.content.leave_game_content.user_id = client->current_user_id;
                chessResponse leave_res;
                send_request_and_get_response(&salon_client, &leave_req, &leave_res);
            } else {
                printf("\n[ ] Abandon en cours...\n");
                chessRequest abandon_req = { .type = REQ_ABANDON_GAME };
                abandon_req.content.abandon_game_content.user_id = client->current_user_id;
                chessResponse abandon_res;
                send_request_and_get_response(&salon_client, &abandon_req, &abandon_res);
            }
            break;
            
            // On rempêche au spectateur de toucher les pièces
            if (myColor == COLOR_NONE && strlen(coup_texte) > 0) {
                printf("[-] Chut ! Tu es spectateur, tu ne peux pas toucher aux pièces.\n");
                printf("-> (Tape tes messages normalement pour le tchat, ou 'quit' pour sortir)\n");
                continue;
            }
        }

        if (est_format_coup_valide(coup_texte)) {
            Move move_a_envoyer;
            pthread_mutex_lock(&mutex_affichage);
            bool coup_construit = construire_move_depuis_texte(&plateau_local, coup_texte, &move_a_envoyer);
            pthread_mutex_unlock(&mutex_affichage);

            if (coup_construit) {
                chessRequest move_req = { .type = REQ_MOVE_PIECE };
                move_req.content.move_piece_content.user_id = client->current_user_id;
                move_req.content.move_piece_content.move = move_a_envoyer;
                chessResponse move_res;
                
                if (send_request_and_get_response(&salon_client, &move_req, &move_res)) {
                    if (!move_res.content.move_piece_content.success) {
                        printf("[-] Coup refusé (Raison: %d)\nCoup : ", move_res.content.move_piece_content.move_response);
                        fflush(stdout);
                    }
                } else {
                    printf("[-] Connexion au salon rompue.\n");
                    partie_en_cours = false;
                    break;
                }
            }
        } else if (strlen(coup_texte) > 0) {
            printf("/!\\ Format invalide. (ex: 'e2e4').\nCoup : ");
            fflush(stdout);
        }
    }

    partie_en_cours = false;
    pthread_cancel(udp_thread);
    pthread_join(udp_thread, NULL);
    pthread_mutex_destroy(&mutex_affichage);
    close(udp_sock);
}

void prochaine_etape_tournoi(chessClient *client) {
    printf("\n[ ] En attente du prochain match du tournoi...\n");
    fflush(stdout);

    struct sockaddr_storage adresse_salon;
    while (true) {
        sleep(2);
        printf(".");
        fflush(stdout);
        
        if (chess_client_get_assigned_game(client, &adresse_salon)) {
            printf("\n\n[+] PROCHAIN MATCH TROUVÉ !\n");
            char salon_ip[INET_ADDRSTRLEN] = "";
            int salon_port = 0;

            if (adresse_salon.ss_family == AF_INET) {
                struct sockaddr_in *s = (struct sockaddr_in *)&adresse_salon;
                inet_ntop(AF_INET, &s->sin_addr, salon_ip, sizeof(salon_ip));
                salon_port = ntohs(s->sin_port);
            }
            
            // Fix Localhost
            if (strcmp(salon_ip, "0.0.0.0") == 0) strcpy(salon_ip, "127.0.0.1");

            printf("[ ] Redirection vers le salon de jeu sur %s:%d...\n", salon_ip, salon_port);
            lancer_partie(client, salon_ip, salon_port);
            break;
        }
    }
}

void creer_tournoi(chessClient *client) {
    printf("\n[ ] Création d'un nouveau tournoi...\n");
    
    int player_count;
    printf("Nombre de joueurs (puissance de 2 : 2, 4, 8, 16, 32, ...) : ");
    if (scanf("%d", &player_count) != 1) {
        printf("[-] Entrée invalide.\n");
        while(getchar() != '\n');
        return;
    }
    while(getchar() != '\n');
    
    // Vérification que c'est une puissance de 2 et >= 2
    if (player_count < 2 || (player_count & (player_count - 1)) != 0) {
        printf("[-] Le nombre doit être une puissance de 2 (2, 4, 8, 16, ...).\n");
        return;
    }
    
    int tournament_id = -1;
    if (!chess_client_create_tournament(client, player_count, &tournament_id)) {
        printf("[-] La création du tournoi a échoué.\n");
        return;
    }
    
    printf("[+] Tournoi créé avec succès ! ID du tournoi : %d\n", tournament_id);
    printf("[ ] Rejoignez automatiquement ce tournoi...\n");
    rejoindre_matchmaking(client, POOL_TOURNAMENT, tournament_id);
}

void rejoindre_matchmaking(chessClient *client, PoolType type, int pool_id) {
    printf("\n[ ] Inscription au matchmaking...\n");
    if (!chess_client_join_matchmaking(client, type, pool_id)) {
        printf("[-] Impossible de rejoindre le matchmaking.\n");
        return;
    }
    
    printf("[+] Inscrit ! En attente d'un adversaire...\n");
    fflush(stdout); 

    struct sockaddr_storage adresse_salon;
    while (true) {
        sleep(2); 
        printf("."); fflush(stdout);
        
        if (chess_client_get_assigned_game(client, &adresse_salon)) {
            printf("\n\n[+] ADVERSAIRE TROUVÉ !\n");
            char salon_ip[INET_ADDRSTRLEN] = "";
            int salon_port = 0;

            if (adresse_salon.ss_family == AF_INET) {
                struct sockaddr_in *s = (struct sockaddr_in *)&adresse_salon;
                inet_ntop(AF_INET, &s->sin_addr, salon_ip, sizeof(salon_ip));
                salon_port = ntohs(s->sin_port);
            }
            
            // Fix Localhost
            if (strcmp(salon_ip, "0.0.0.0") == 0) strcpy(salon_ip, "127.0.0.1");

            printf("[ ] Redirection vers le salon de jeu sur %s:%d...\n", salon_ip, salon_port);
            lancer_partie(client, salon_ip, salon_port);
            break;
        }
    }
}

// Stats et historique
//------------------------o nommée

void afficher_historique(chessClient *client) {
    printf("\n[ ] Récupération de l'historique...\n");
    chessRequest req = { .type = REQ_GET_CHESS_HISTORY };
    req.content.get_chess_history_content.user_id = client->current_user_id;
    chessResponse res;

    if (!send_request_and_get_response(client, &req, &res) || !res.content.get_chess_history_content.success) {
        printf("[-] Erreur de récupération de l'historique.\n");
        return;
    }

    int nb = res.content.get_chess_history_content.count;
    if (nb == 0) {
        printf("\nTu n'as joué aucune partie pour le moment.\n");
        return;
    }

    printf("\n=== TON HISTORIQUE (%d dernières parties) ===\n", nb);
    for (int i = 0; i < nb; i++) {
        ChessHistory *h = &res.content.get_chess_history_content.history[i];
        char resultat_str[30] = "Inconnu";
        if (h->result == WHITE_WINS) strcpy(resultat_str, "Victoire Blancs");
        else if (h->result == BLACK_WINS) strcpy(resultat_str, "Victoire Noirs");
        else if (h->result == DRAW) strcpy(resultat_str, "Match Nul");
        else if (h->result == CANCELED) strcpy(resultat_str, "Annulée");
        printf("%d) [Blancs] %s  VS  [Noirs] %s - %d coups (%s)\n", 
               i + 1, h->white_username, h->black_username, h->count, resultat_str);
    }
    printf("=============================================\n");

    int choix;
    printf("\nEntrez le numéro de la partie à revoir (0 pour quitter) : ");
    if (scanf("%d", &choix) != 1) { while(getchar() != '\n'); choix = 0; }
    while(getchar() != '\n'); 

    if (choix > 0 && choix <= nb) {
        ChessHistory *h = &res.content.get_chess_history_content.history[choix - 1];
        int current_move = 0;
        char action[10];

        while(true) {
            ChessBoard replay;
            board_setup_classic(&replay);
            for(int i = 0; i < current_move; i++) board_apply_move(&replay, &h->moves[i]);

            printf("\n\n--- REPLAY : Coup %d / %d ---\n", current_move, h->count);

            if (current_move == h->count) {
                if (h->result == WHITE_WINS) printf("FIN : Victoire des BLANCS (%s) !\n", h->white_username);
                else if (h->result == BLACK_WINS) printf("FIN : Victoire des NOIRS (%s) !\n", h->black_username);
                else if (h->result == DRAW) printf("FIN : Match NUL.\n");
                else if (h->result == CANCELED) printf("FIN : Partie ANNULÉE.\n");
            }

            board_print(&replay);

            printf("\nAction : [S]uivant, [P]récédent, [Q]uitter : ");
            fgets(action, sizeof(action), stdin);
            enlever_saut_ligne(action);

            if (action[0] == 'q' || action[0] == 'Q') break;
            else if ((action[0] == 's' || action[0] == 'S' || action[0] == '\0') && current_move < h->count) current_move++;
            else if ((action[0] == 'p' || action[0] == 'P') && current_move > 0) current_move--;
        }
    }
}

void afficher_profil(chessClient *client) {
    printf("\n[ ] Récupération des statistiques...\n");
    chessRequest req = { .type = REQ_GET_USER_INFO };
    req.content.get_user_info_content.user_id = client->current_user_id;
    chessResponse res;

    if (send_request_and_get_response(client, &req, &res) && res.content.get_user_info_content.success) {
        printf("\n=== PROFIL DE %s ===\n", res.content.get_user_info_content.username);
        printf("  Victoires : %d\n", res.content.get_user_info_content.wins);
        printf("  Défaites  : %d\n", res.content.get_user_info_content.losses);
        printf("  Nuls      : %d\n", res.content.get_user_info_content.draws);
        printf("  Ratio     : %.2f %%\n", res.content.get_user_info_content.ratio * 100.0f);
        printf("=======================\n");
    } else {
        printf("[-] Le serveur n'a pas trouvé tes statistiques.\n");
    }
}

void rejoindre_spectateur(chessClient *client) {
    printf("\n[ ] Récupération des parties en cours...\n");
    chessRequest req = { .type = REQ_GET_CURRENT_GAMES };
    chessResponse res;

    // Envoi de la requête au Serveur Central
    if (!send_request_and_get_response(client, &req, &res) || !res.content.get_current_games_content.success) {
        printf("[-] Impossible de récupérer la liste des parties.\n");
        return;
    }

    int nb = res.content.get_current_games_content.count;
    if (nb == 0) {
        printf("\nAucune partie en cours actuellement. Reviens plus tard !\n");
        return;
    }

    // Affichage des salons
    printf("\n=== SALONS EN COURS (%d) ===\n", nb);
    for (int i = 0; i < nb; i++) {
        // On utilise 'id', 'white_id' et 'black_id' pour correspondre à la structure Game
        printf("%d) Partie #%d : [ID Blancs : %d]  VS  [ID Noirs : %d]\n",
               i + 1,
               res.content.get_current_games_content.games[i].id,
               res.content.get_current_games_content.games[i].white_id,
               res.content.get_current_games_content.games[i].black_id);
    }
    printf("==============================\n");

    int choix;
    printf("\nEntrez le numéro du salon à regarder (0 pour annuler) : ");
    if (scanf("%d", &choix) != 1) { while(getchar() != '\n'); return; }
    while(getchar() != '\n');

    // Si le joueur a choisi un salon valide
    if (choix > 0 && choix <= nb) {
        // On récupère l'adresse du salon
        struct sockaddr_storage adresse_salon = res.content.get_current_games_content.games[choix - 1].game_room_address;

        char salon_ip[INET_ADDRSTRLEN] = "";
        int salon_port = 0;

        if (adresse_salon.ss_family == AF_INET) {
            struct sockaddr_in *s = (struct sockaddr_in *)&adresse_salon;
            inet_ntop(AF_INET, &s->sin_addr, salon_ip, sizeof(salon_ip));
            salon_port = ntohs(s->sin_port);
        }

        // Fix Localhost
        if (strcmp(salon_ip, "0.0.0.0") == 0) strcpy(salon_ip, "127.0.0.1");

        printf("[ ] Redirection vers le salon de jeu en tant que spectateur...\n");
        
        lancer_partie(client, salon_ip, salon_port);
    }
}

// Main et menu principal
//------------------------

int main(int argc, char *argv[]) {
    // Check pour la fenêtre de tchat
    if (argc >= 5 && strcmp(argv[1], "--chat") == 0) {
        return lancer_client_tchat(argv[2], atoi(argv[3]), atoi(argv[4]), (argc == 6) ? argv[5] : "Joueur");
    }

    char ip_serveur[INET_ADDRSTRLEN] = "127.0.0.1";
    int port_serveur = 8080;

    if (argc == 3) {
        strncpy(ip_serveur, argv[1], sizeof(ip_serveur) - 1);
        ip_serveur[sizeof(ip_serveur) - 1] = '\0';
        port_serveur = atoi(argv[2]); 
    }

    chessClient client;
    chess_client_init(&client, ip_serveur, port_serveur);
    printf("Client configuré vers %s:%d\n\n", ip_serveur, port_serveur);

    int choix;
    char pseudo[30], mdp[50];
    int user_id = -1;

    printf("Que veux-tu faire ?\n1. S'inscrire\n2. Se connecter\nChoix (1-2) : ");
    if (scanf("%d", &choix) != 1) return 1;
    getchar();

    printf("Pseudo : "); fgets(pseudo, sizeof(pseudo), stdin); enlever_saut_ligne(pseudo);
    printf("Mot de passe : "); fgets(mdp, sizeof(mdp), stdin); enlever_saut_ligne(mdp);

    bool succes = false;
    if (choix == 1) succes = chess_client_register(&client, pseudo, mdp, &user_id);
    else if (choix == 2) succes = chess_client_login(&client, pseudo, mdp, &user_id);
    
    if (!succes) {
        printf("\nÉCHEC. Opération annulée.\n");
        return 1;
    }

    printf("\nSUCCÈS ! (ID: %d)\n", user_id);

    bool online = true;
    while (online) {
        int menu;
        printf("\n=== MENU PRINCIPAL ===\n1) Partie Rapide\n2) Créer un tournoi\n3) Rejoindre un tournoi\n4) Prochaine étape du tournoi\n5) Rejoindre un salon (Spécifique)\n6) Historique\n7) Profil\n8) Déconnexion\nChoix : ");
        if (scanf("%d", &menu) != 1) { while(getchar() != '\n'); continue; }
        while(getchar() != '\n');

        switch (menu) {
            case 1: 
                rejoindre_matchmaking(&client, POOL_OPEN, 1); 
                break;
            case 2: 
                creer_tournoi(&client); 
                break;
            case 3: 
                printf("ID du tournoi : ");
                int id;
                if (scanf("%d", &id) == 1) rejoindre_matchmaking(&client, POOL_TOURNAMENT, id);
                while(getchar() != '\n');
                break;
            case 4:
                printf("ID du tournoi : ");
                int tournament_id;
                if (scanf("%d", &tournament_id) == 1) prochaine_etape_tournoi(&client);
                while(getchar() != '\n');
                break;
            case 5: 
                rejoindre_spectateur(&client);
                break;
            case 6: 
                afficher_historique(&client); 
                break;
            case 7: 
                afficher_profil(&client); 
                break;
            case 8: 
                printf("À bientôt !\n"); 
                online = false; 
                break;
            default: 
                printf("/!\\ Choix invalide.\n"); 
                break;
        }
    }
    return 0;
}