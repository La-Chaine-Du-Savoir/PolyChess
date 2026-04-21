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

// Les arguments que l'on va passer au thread d'écoute
typedef struct {
    int udp_socket;
    ChessBoard *plateau;
    pthread_mutex_t *mutex_affichage;
    bool *partie_en_cours;
} ThreadArgsUDP;

// La fonction qui sera exécutée par le thread en arrière-plan
void* ecouter_plateau_udp(void* arguments) {
    ThreadArgsUDP *args = (ThreadArgsUDP*)arguments;

    UdpBoardPacket paquet_recu;
    uint32_t last_known_hash = 0;

    while (*(args->partie_en_cours)) {
        ssize_t bytes = recvfrom(args->udp_socket, &paquet_recu, sizeof(UdpBoardPacket), 0, NULL, NULL);

        // On vérifie la taille et le hash
        if (bytes == sizeof(UdpBoardPacket) && paquet_recu.hash != last_known_hash) {
            // On met à jour notre mémoire avec le nouveau hash
            last_known_hash = paquet_recu.hash;

            pthread_mutex_lock(args->mutex_affichage);
            *(args->plateau) = paquet_recu.board;

            // Le \r\033[K permet d'effacer proprement ce que le joueur était en train de taper
            printf("\r\033[K\n=== ÉCHIQUIER ===\n");
            board_print(args->plateau);
            
            // --- GESTION DE LA FIN DE PARTIE ET DU TOUR ---
            GameState state = board_get_state(args->plateau);
            
            if (state != GAME_ONGOING) {
                *(args->partie_en_cours) = false; // Signale à la boucle principale que c'est fini
                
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
            // ----------------------------------------------

            fflush(stdout); 
            pthread_mutex_unlock(args->mutex_affichage);
        }
    }
    return NULL;
}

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

    // Envoi du paquet HELLO pour ouvrir le canal UDP
    UdpHelloPacket hello_pkt = { .type = UDP_TYPE_HELLO, .user_id = user_id };
    sendto(udp_sock, &hello_pkt, sizeof(hello_pkt), 0, (struct sockaddr*)&server_addr, sizeof(server_addr));

    // Lancement du thread d'écoute
    pthread_t thread;
    pthread_create(&thread, NULL, ecouter_tchat_udp, &udp_sock);

    printf("=== TCHAT DU SALON ===\n");
    printf("Tu es connecté ! Tape ton message et fais Entrée. (Tape 'quit' pour quitter)\n\n");

    char message[256];

    // Boucle de saisie du joueur
    while (1) {
        printf("> ");
        fgets(message, sizeof(message), stdin);
        enlever_saut_ligne(message);

        if (strcmp(message, "quit") == 0) {
            break;
        }

        UdpChatPacket chat_pkt;
        chat_pkt.type = UDP_TYPE_CHAT_MSG;
        chat_pkt.sender_id = user_id;

        // On formate le message pour que les autres sachent qui parle
        snprintf(chat_pkt.text, sizeof(chat_pkt.text), "[%s] : %s", username, message);
        // On l'envoie au serveur, qui se chargera de le "broadcast" à tous les autres 
        sendto(udp_sock, &chat_pkt, sizeof(UdpChatPacket), 0, (struct sockaddr*)&server_addr, sizeof(server_addr));    }

    pthread_cancel(thread);
    pthread_join(thread, NULL);
    close(udp_sock);
    return 0;
}

int main(int argc, char *argv[]) {
    // Check pour la fenêtre de tchat
    if (argc >= 5 && strcmp(argv[1], "--chat") == 0) {
        char *chat_ip = argv[2];
        int chat_port = atoi(argv[3]);
        int user_id = atoi(argv[4]);
        char *username = (argc == 6) ? argv[5] : "Joueur";
        
        // Lance le tchat et quitte le programme
        return lancer_client_tchat(chat_ip, chat_port, user_id, username);
    }
    // -----------------------------------------
    chessClient client;
    int port_serveur = 8080;
    char ip_serveur[INET_ADDRSTRLEN] = "127.0.0.1"; // localhost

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
        
        bool online = true;


        while (online) {
            int choix_menu;
            printf("\n=== MENU PRINCIPAL ===\n");
            printf("1) Partie Rapide\n");
            printf("2) Rejoindre un tournoi\n");
            printf("3) Rejoindre un salon (Specifique)\n");
            printf("4) Consulter l'historique\n");
            printf("5) Voir mon profil (Statistiques)\n");
            printf("6) Se déconnecter\n");
            printf("Choix (1-6) : ");

            if (scanf("%d", &choix_menu) != 1) {
                while(getchar() != '\n'); // Vide le buffer
                continue;
            }
            while(getchar() != '\n'); // Consomme le saut de ligne

            switch (choix_menu) {
                case 1:
                    printf("\n[ ] Recherche de Partie Rapide en cours...\n");
                    
                    // On demande au serv de nous mettre en file d'attente
                    if (chess_client_join_matchmaking(&client, POOL_OPEN, 1)) {
                        printf("[+] Inscrit dans la file d'attente !\n");
                        printf("[ ] En attente d'un adversaire...\n");
                        fflush(stdout); // Force l'affichage immédiat du texte sans saut de ligne

                        bool salon_trouve = false;
                        struct sockaddr_storage adresse_salon;
                        
                        // Boucle d'attente
                        while (!salon_trouve) {
                            sleep(2); 
                            printf("."); 
                            fflush(stdout);
                            
                            if (chess_client_get_assigned_game(&client, &adresse_salon)) {
                                printf("\n\n[+] ADVERSAIRE TROUVÉ !\n");
                                salon_trouve = true;
                                
                                // Extraction de l'IP et du Port
                                char salon_ip[INET_ADDRSTRLEN] = "";
                                int salon_port = 0;

                                if (adresse_salon.ss_family == AF_INET) {
                                    struct sockaddr_in *s = (struct sockaddr_in *)&adresse_salon;
                                    inet_ntop(AF_INET, &s->sin_addr, salon_ip, sizeof(salon_ip));
                                    salon_port = ntohs(s->sin_port);
                                }

                                printf("[ ] Redirection vers le salon de jeu sur %s:%d...\n", salon_ip, salon_port);
                                
                                // Connexion au salon
                                chessClient salon_client;
                                chess_client_init(&salon_client, salon_ip, salon_port);
                                // On transfère l'identité
                                salon_client.current_user_id = client.current_user_id;
                                strcpy(salon_client.current_username, client.current_username);

                                // Envoie de REQ_JOIN_GAME_ROOM
                                chessRequest join_req;
                                join_req.type = REQ_JOIN_GAME_ROOM;
                                join_req.content.join_game_content.user_id = client.current_user_id;
                                
                                chessResponse join_res;
                                if (send_request_and_get_response(&salon_client, &join_req, &join_res)) {
                                    if (join_res.type == RES_JOIN_GAME_ROOM && join_res.content.join_game_content.success) {
                                        int port_tchat = join_res.content.join_game_content.chat_udp_port;
                                        int port_plateau = join_res.content.join_game_content.board_udp_port;
                                        printf("[+] Connecté au salon !\n");
                                        printf("\n=======================================================\n");
                                        printf("POUR REJOINDRE LE TCHAT :\n");
                                        printf("   Ouvre un autre terminal et copie-colle cette commande :\n");
                                        printf("   ./build/client --chat %s %d %d \"%s\"\n", salon_ip, port_tchat, client.current_user_id, client.current_username);
                                        printf("=======================================================\n\n");
                                        
                                        // Initialisation UDP
                                        int udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
                                        struct sockaddr_in server_board_addr;
                                        memset(&server_board_addr, 0, sizeof(server_board_addr));
                                        server_board_addr.sin_family = AF_INET;
                                        server_board_addr.sin_port = htons(join_res.content.join_game_content.board_udp_port);
                                        inet_pton(AF_INET, salon_ip, &server_board_addr.sin_addr);

                                        // Envoi du paquet HELLO pour ouvrir le canal NAT côté serveur
                                        UdpHelloPacket hello_pkt = { .type = UDP_TYPE_HELLO, .user_id = client.current_user_id };
                                        sendto(udp_sock, &hello_pkt, sizeof(hello_pkt), 0, 
                                               (struct sockaddr*)&server_board_addr, sizeof(server_board_addr));
                                        printf("[ ] Paquet HELLO envoyé sur le canal UDP du plateau.\n");

                                        // Initialisation du jeu et des threads
                                        ChessBoard plateau_local; 
                                        board_setup_classic(&plateau_local);
                                        bool partie_en_cours = true;
                                        char coup_texte[10];
                                        
                                        pthread_mutex_t mutex_affichage;
                                        pthread_mutex_init(&mutex_affichage, NULL);

                                        // Lancement du thread qui écoute l'UDP
                                        ThreadArgsUDP thread_args = { udp_sock, &plateau_local, &mutex_affichage, &partie_en_cours };
                                        pthread_t udp_thread;
                                        pthread_create(&udp_thread, NULL, ecouter_plateau_udp, &thread_args);

                                        // Premier affichage du plateau
                                        pthread_mutex_lock(&mutex_affichage);
                                        printf("\n=== LA PARTIE COMMENCE ===\n");
                                        board_print(&plateau_local);
                                        pthread_mutex_unlock(&mutex_affichage);

                                        // Boucle principale de jeu
                                        while (partie_en_cours) {
                                            // Le thread gère l'affichage, on se contente de lire le clavier
                                            fgets(coup_texte, sizeof(coup_texte), stdin);
                                            enlever_saut_ligne(coup_texte);

                                            // Si le joueur a appuyé sur Entrée et que le thread a déclaré la fin :
                                            if (!partie_en_cours) {
                                                break;
                                            }

                                            if (strcmp(coup_texte, "quit") == 0 || strcmp(coup_texte, "quitter") == 0) {
                                                printf("Tu as quitté la partie.\n");
                                                partie_en_cours = false;
                                                // Requête d'abandon
                                                chessRequest abandon_req;
                                                abandon_req.type = REQ_ABANDON_GAME;
                                                abandon_req.content.abandon_game_content.user_id = client.current_user_id;
                                                chessResponse abandon_res;
                                                if (send_request_and_get_response(&salon_client, &abandon_req, &abandon_res)) {
                                                    if (abandon_res.type == RES_ABANDON_GAME && abandon_res.content.abandon_game_content.success) {
                                                        printf("[+] L'abandon a été enregistré. Ton adversaire remporte la victoire.\n");
                                                    }
                                                }
                                                break;
                                            }

                                            if (est_format_coup_valide(coup_texte)) {
                                                Move move_a_envoyer;
                                                
                                                pthread_mutex_lock(&mutex_affichage);
                                                bool coup_construit = construire_move_depuis_texte(&plateau_local, coup_texte, &move_a_envoyer);
                                                pthread_mutex_unlock(&mutex_affichage);

                                                if (coup_construit) {
                                                    chessRequest move_req;
                                                    move_req.type = REQ_MOVE_PIECE;
                                                    move_req.content.move_piece_content.user_id = client.current_user_id;
                                                    move_req.content.move_piece_content.move = move_a_envoyer;
                                                    
                                                    chessResponse move_res;
                                                    if (send_request_and_get_response(&salon_client, &move_req, &move_res)) {
                                                        if (!move_res.content.move_piece_content.success) {
                                                            // On affiche l'erreur si le coup est refusé par le serveur
                                                            if (move_res.content.move_piece_content.move_response == 3) {
                                                                printf("[-] Coup refusé : Ce n'est pas ton tour (ou tes pièces) !\nCoup : ");
                                                            } else {
                                                                printf("[-] Coup refusé (Raison: %d)\nCoup : ", move_res.content.move_piece_content.move_response);
                                                            }
                                                            fflush(stdout);
                                                        }
                                                    } else {
                                                        printf("[-] Erreur de communication avec le salon.\n");
                                                    }
                                                }
                                            } else if (strlen(coup_texte) > 0) {
                                                printf("/!\\ Format invalide. (ex: 'e2e4').\nCoup : ");
                                                fflush(stdout);
                                            }
                                        }

                                        // Nettoyage de fin de la partie
                                        partie_en_cours = false;
                                        pthread_cancel(udp_thread); // On force l'arrêt du thread bloqué sur recvfrom
                                        pthread_join(udp_thread, NULL);
                                        pthread_mutex_destroy(&mutex_affichage);
                                        close(udp_sock);
                                        
                                    } else {
                                        printf("[-] Le Worker a refusé l'accès au salon.\n");
                                    }
                                } else {
                                    printf("[-] Impossible de contacter le Worker.\n");
                                }
                            }
                        }

                    } else {
                        printf("[-] Impossible de rejoindre le matchmaking.\n");
                    }
                    break;
                case 2:
                    printf("\n=== REJOINDRE UN TOURNOI ===\n");
                    int id_tournoi;
                    printf("Entrez l'ID du tournoi : ");
                    if (scanf("%d", &id_tournoi) != 1) {
                        while(getchar() != '\n'); 
                        printf("ID invalide.\n");
                        break;
                    }
                    while(getchar() != '\n'); // clean

                    printf("[ ] Inscription au tournoi %d...\n", id_tournoi);
                    
                    // On utilise POOL_TOURNAMENT (à adapter selon votre poolType.h) et l'ID saisi
                    if (chess_client_join_matchmaking(&client, POOL_TOURNAMENT, id_tournoi)) {
                        printf("[+] Inscrit au tournoi ! En attente d'un adversaire...\n");

                        bool salon_trouve = false;
                        struct sockaddr_storage adresse_salon;
                        
                        
                        while (!salon_trouve) {
                            sleep(2); 
                            printf("."); 
                            fflush(stdout);
                            
                            if (chess_client_get_assigned_game(&client, &adresse_salon)) {
                                printf("\n\n[+] ADVERSAIRE TROUVÉ !\n");
                                salon_trouve = true;
                                
                                // Extraction de l'IP et du Port
                                char salon_ip[INET_ADDRSTRLEN] = "";
                                int salon_port = 0;

                                if (adresse_salon.ss_family == AF_INET) {
                                    struct sockaddr_in *s = (struct sockaddr_in *)&adresse_salon;
                                    inet_ntop(AF_INET, &s->sin_addr, salon_ip, sizeof(salon_ip));
                                    salon_port = ntohs(s->sin_port);
                                }

                                printf("[ ] Redirection vers le salon de jeu sur %s:%d...\n", salon_ip, salon_port);
                                
                                // Connexion au salon
                                chessClient salon_client;
                                chess_client_init(&salon_client, salon_ip, salon_port);
                                // On transfère l'identité
                                salon_client.current_user_id = client.current_user_id;
                                strcpy(salon_client.current_username, client.current_username);

                                // Envoie de REQ_JOIN_GAME_ROOM
                                chessRequest join_req;
                                join_req.type = REQ_JOIN_GAME_ROOM;
                                join_req.content.join_game_content.user_id = client.current_user_id;
                                
                                chessResponse join_res;
                                if (send_request_and_get_response(&salon_client, &join_req, &join_res)) {
                                    if (join_res.type == RES_JOIN_GAME_ROOM && join_res.content.join_game_content.success) {
                                        int port_tchat = join_res.content.join_game_content.chat_udp_port;
                                        int port_plateau = join_res.content.join_game_content.board_udp_port;
                                        printf("[+] Connecté au salon !\n");
                                        printf("\n=======================================================\n");
                                        printf("POUR REJOINDRE LE TCHAT :\n");
                                        printf("   Ouvre un autre terminal et copie-colle cette commande :\n");
                                        printf("   ./build/client --chat %s %d %d %s\n", salon_ip, port_tchat, client.current_user_id, client.current_username);
                                        printf("=======================================================\n\n");
                                        
                                        // Initialisation UDP
                                        int udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
                                        struct sockaddr_in server_board_addr;
                                        memset(&server_board_addr, 0, sizeof(server_board_addr));
                                        server_board_addr.sin_family = AF_INET;
                                        server_board_addr.sin_port = htons(join_res.content.join_game_content.board_udp_port);
                                        inet_pton(AF_INET, salon_ip, &server_board_addr.sin_addr);

                                        // Envoi du paquet HELLO pour ouvrir le canal NAT côté serveur
                                        UdpHelloPacket hello_pkt = { .type = UDP_TYPE_HELLO, .user_id = client.current_user_id };
                                        sendto(udp_sock, &hello_pkt, sizeof(hello_pkt), 0, 
                                               (struct sockaddr*)&server_board_addr, sizeof(server_board_addr));
                                        printf("[ ] Paquet HELLO envoyé sur le canal UDP du plateau.\n");

                                        // Initialisation du jeu et des threads
                                        ChessBoard plateau_local; 
                                        board_setup_classic(&plateau_local);
                                        bool partie_en_cours = true;
                                        char coup_texte[10];
                                        
                                        pthread_mutex_t mutex_affichage;
                                        pthread_mutex_init(&mutex_affichage, NULL);

                                        // Lancement du thread qui écoute l'UDP
                                        ThreadArgsUDP thread_args = { udp_sock, &plateau_local, &mutex_affichage, &partie_en_cours };
                                        pthread_t udp_thread;
                                        pthread_create(&udp_thread, NULL, ecouter_plateau_udp, &thread_args);

                                        // Premier affichage du plateau
                                        pthread_mutex_lock(&mutex_affichage);
                                        printf("\n=== LA PARTIE COMMENCE ===\n");
                                        board_print(&plateau_local);
                                        pthread_mutex_unlock(&mutex_affichage);

                                        // Boucle principale de jeu
                                        while (partie_en_cours) {
                                            pthread_mutex_lock(&mutex_affichage);
                                            printf("\nÀ toi de jouer ! Coup (ex: e2e4) : ");
                                            fflush(stdout);
                                            pthread_mutex_unlock(&mutex_affichage);

                                            fgets(coup_texte, sizeof(coup_texte), stdin);
                                            enlever_saut_ligne(coup_texte);

                                            if (strcmp(coup_texte, "quit") == 0 || strcmp(coup_texte, "quitter") == 0) {
                                                printf("Tu as quitté la partie.\n");
                                                partie_en_cours = false;
                                                // TODO: Envoyer REQ_ABANDON_GAME au serveur
                                                break;
                                            }

                                            if (est_format_coup_valide(coup_texte)) {
                                                Move move_a_envoyer;
                                                
                                                // On verrouille pendant qu'on lit l'état du plateau pour construire le coup
                                                pthread_mutex_lock(&mutex_affichage);
                                                bool coup_construit = construire_move_depuis_texte(&plateau_local, coup_texte, &move_a_envoyer);
                                                pthread_mutex_unlock(&mutex_affichage);

                                                if (coup_construit) {
                                                    chessRequest move_req;
                                                    move_req.type = REQ_MOVE_PIECE;
                                                    move_req.content.move_piece_content.user_id = client.current_user_id;
                                                    move_req.content.move_piece_content.move = move_a_envoyer;
                                                    
                                                    chessResponse move_res;
                                                    if (send_request_and_get_response(&salon_client, &move_req, &move_res)) {
                                                        if (move_res.content.move_piece_content.success) {
                                                            // Le serveur a validé 
                                                            // Pas besoin de l'afficher ici : le serveur va le "broadcast" via UDP
                                                            // et le thread va le capter et l'afficher dans une fraction de seconde
                                                            printf("[+] Coup validé par le serveur ! Attente de la synchronisation...\n");
                                                        } else {
                                                            printf("[-] Coup refusé (Raison: %d)\n", move_res.content.move_piece_content.move_response);
                                                        }
                                                    } else {
                                                        printf("[-] Erreur de communication avec le salon.\n");
                                                    }
                                                }
                                            } else {
                                                printf("/!\\ Format invalide. (ex: 'e2e4').\n");
                                            }
                                        }

                                        // Nettoyage de fin de la partie
                                        partie_en_cours = false;
                                        pthread_cancel(udp_thread); // On force l'arrêt du thread bloqué sur recvfrom
                                        pthread_join(udp_thread, NULL);
                                        pthread_mutex_destroy(&mutex_affichage);
                                        close(udp_sock);
                                        
                                    } else {
                                        printf("[-] Le Worker a refusé l'accès au salon.\n");
                                    }
                                } else {
                                    printf("[-] Impossible de contacter le Worker.\n");
                                }
                            }
                        }
                        
                    } else {
                        printf("[-] Impossible de rejoindre ce tournoi.\n");
                    }
                    break;
                case 3:
                    printf("\n[ ] Rejoindre un salon spécifique... (En cours de développement)\n");
                    // TODO: Demander ID du salon, envoyer REQ_JOIN_GAME_ROOM au bon worker
                    break;
                case 4:
                    printf("\n[ ] Récupération de ton historique de parties...\n");
                    
                    chessRequest history_req;
                    history_req.type = REQ_GET_CHESS_HISTORY;
                    history_req.content.get_chess_history_content.user_id = client.current_user_id;

                    chessResponse history_res;
                    if (send_request_and_get_response(&client, &history_req, &history_res)) {
                        if (history_res.type == RES_GET_CHESS_HISTORY && history_res.content.get_chess_history_content.success) {
                            
                            int nb_parties = history_res.content.get_chess_history_content.count;
                            
                            if (nb_parties == 0) {
                                printf("\nTu n'as joué aucune partie pour le moment.\n");
                            } else {
                                printf("\n=== TON HISTORIQUE (%d dernières parties) ===\n", nb_parties);
                                
                                for (int i = 0; i < nb_parties; i++) {
                                    ChessHistory *h = &history_res.content.get_chess_history_content.history[i];
                                    printf("%d) [Blancs] %s (ID:%d)  VS  [Noirs] %s (ID:%d) - %d coups joués\n", 
                                           i + 1, 
                                           h->white_username, h->white_id, 
                                           h->black_username, h->black_id,
                                           h->count);
                                }
                                printf("=============================================\n");

                                // --- LOGIQUE DU REPLAY INTERACTIF ---
                                int choix_partie = 0;
                                printf("\nEntrez le numéro de la partie à revoir (0 pour retourner au menu) : ");
                                if (scanf("%d", &choix_partie) != 1) {
                                    while(getchar() != '\n'); // Vide le buffer
                                    choix_partie = 0;
                                }
                                while(getchar() != '\n'); // Consomme le \n

                                if (choix_partie > 0 && choix_partie <= nb_parties) {
                                    ChessHistory *h = &history_res.content.get_chess_history_content.history[choix_partie - 1];
                                    int current_move = 0;
                                    bool replay_actif = true;
                                    char action[10];

                                    while(replay_actif) {
                                        // Reconstruire le plateau depuis le début jusqu'au coup courant
                                        ChessBoard plateau_replay;
                                        board_setup_classic(&plateau_replay);
                                        for(int i = 0; i < current_move; i++) {
                                            board_apply_move(&plateau_replay, &h->moves[i]);
                                        }

                                        // Affichage
                                        printf("\n\n--- REPLAY : Coup %d / %d ---\n", current_move, h->count);
                                        // Affichage du dernier coup 
                                        if (current_move > 0) {
                                            Move *dernier_coup = &h->moves[current_move - 1];
                                            
                                            // Transformation des (x,y) en (lettre,chiffre)
                                            char col_dep = 'a' + dernier_coup->from.x;
                                            char lig_dep = '1' + dernier_coup->from.y;
                                            char col_arr = 'a' + dernier_coup->to.x;
                                            char lig_arr = '1' + dernier_coup->to.y;
                                            
                                            // Le coup 0 est Blanc, le coup 1 est Noir, le coup 2 est Blanc...
                                            const char* couleur = ((current_move - 1) % 2 == 0) ? "Blancs" : "Noirs";
                                            
                                            printf("Dernier coup : %s a joué %c%c -> %c%c\n", 
                                                   couleur, col_dep, lig_dep, col_arr, lig_arr);
                                        } else {
                                            printf("Dernier coup : (Plateau initial)\n");
                                        }
                                        board_print(&plateau_replay);

                                        // Navigation
                                        printf("\nAction : [S]uivant, [P]récédent, [Q]uitter : ");
                                        fgets(action, sizeof(action), stdin);
                                        enlever_saut_ligne(action);

                                        if (action[0] == 'q' || action[0] == 'Q') {
                                            replay_actif = false;
                                        } 
                                        else if ((action[0] == 's' || action[0] == 'S' || action[0] == '\0') && current_move < h->count) {
                                            // 's' ou juste Entrée vide fait avancer
                                            current_move++;
                                        } 
                                        else if ((action[0] == 'p' || action[0] == 'P') && current_move > 0) {
                                            current_move--;
                                        }
                                        else {
                                            printf("Action impossible ou limite atteinte.\n");
                                        }
                                    }
                                }
                                // ------------------------------------
                            }
                        } else {
                            printf("[-] Le serveur n'a pas pu récupérer l'historique.\n");
                        }
                    } else {
                        printf("[-] Erreur de communication avec le serveur.\n");
                    }
                    break;
                case 5:
                    printf("\n[ ] Récupération des statistiques...\n");
                    
                    chessRequest info_req;
                    info_req.type = REQ_GET_USER_INFO;
                    info_req.content.get_user_info_content.user_id = client.current_user_id;

                    chessResponse info_res;
                    if (send_request_and_get_response(&client, &info_req, &info_res)) {
                        if (info_res.type == RES_GET_USER_INFO && info_res.content.get_user_info_content.success) {
                            
                            printf("\n=== PROFIL DE %s ===\n", info_res.content.get_user_info_content.username);
                            printf("  Victoires : %d\n", info_res.content.get_user_info_content.wins);
                            printf("  Défaites  : %d\n", info_res.content.get_user_info_content.losses);
                            printf("  Nuls      : %d\n", info_res.content.get_user_info_content.draws);
                            printf("  Ratio (V/Total) : %.2f %%\n", info_res.content.get_user_info_content.ratio * 100.0f);
                            printf("=======================\n");

                        } else {
                            printf("[-] Le serveur n'a pas trouvé tes statistiques.\n");
                        }
                    } else {
                        printf("[-] Erreur de communication avec le serveur.\n");
                    }
                    break;
                case 6:
                    printf("\nDéconnexion en cours...\n");
                    // TODO: Prévenir le serv de la décoo
                    printf("À bientôt !\n");
                    online = false; // Fait sortir de la boucle et terminer le programme
                    break;
                default:
                    printf("\n/!\\ Choix invalide. Veuillez sélectionner une option entre 1 et 6.\n");
                    break;
            }
        }

    } else {
        printf("\nÉCHEC.\n");
    }

    return 0;
}