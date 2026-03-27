#ifndef CHESS_CLIENT_H
#define CHESS_CLIENT_H

#include <stdbool.h>
#include <arpa/inet.h>
#include "chessRequest.h"
#include "chessResponse.h"
#include <netinet/in.h>


// Structure qui contient les infos de connexion au serveur
// Comme le serveur ferme la connexion après chaque requête, on stocke que l'IP et le port, pas le socket lui-même
typedef struct {
    struct sockaddr_in server_addr;
    int current_user_id; // -1 si personne co
    char current_username[30];
} chessClient;


// init de la structure du client avec IP et port du serveur
void chess_client_init(chessClient *client, const char *server_ip, int port);


// Envoie une requête LOGIN
// Renvoie true ssi la connexion est réussie
bool chess_client_login(chessClient *client, const char *username, const char *password, int *out_user_id);

// envoie une requête REGISTER
// renvoie true ssi l'inscription est réussie
bool chess_client_register(chessClient *client, const char *username, const char *password, int *out_user_id);

#endif