#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chessClient.h"

void enlever_saut_ligne(char *chaine) {
    chaine[strcspn(chaine, "\n")] = 0;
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
        printf("-> État interne du client mis à jour : Pseudo = '%s', ID = %d\n", 
               client.current_username, client.current_user_id);
    } else {
        printf("\nÉCHEC.\n");
        printf("Causes possibles : Mauvais mot de passe, pseudo déjà pris (pour l'inscription), ou serveur éteint.\n");
    }

    return 0;
}