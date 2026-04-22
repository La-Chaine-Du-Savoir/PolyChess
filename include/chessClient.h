#ifndef CHESS_CLIENT_H
#define CHESS_CLIENT_H

#include <stdbool.h>
#include <arpa/inet.h>
#include "chessRequest.h"
#include "chessResponse.h"
#include <netinet/in.h>
#include <sys/socket.h>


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

// Demande au serveur de rejoindre une file d'attente (Matchmaking)
// Id de la pool = 0 si partie rapide
// return true ssi la requête a été accepté par le serveur
bool chess_client_join_matchmaking(chessClient *client, PoolType pool_type, int pool_id);

// Demande au serveur si une partie nous a été assignée
// True si une partie a été trouvée et assignée, False sinon
bool chess_client_get_assigned_game(chessClient *client, struct sockaddr_storage *out_worker_addr);

// Demande au serveur de créer un tournoi
// Renvoie true si le tournoi a été créé avec succès
bool chess_client_create_tournament(chessClient *client, int player_count, int *out_tournament_id);

// Envoie une requête réseau générique et attend la réponse
bool send_request_and_get_response(const chessClient *client, const chessRequest *req, chessResponse *res);
#endif