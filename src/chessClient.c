#include "chessClient.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>


bool send_request_and_get_response(const chessClient *client, const chessRequest *req, chessResponse *res) {
    // création de la socket TCP
    int sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Client: Erreur lors de la création du socket");
        return false;
    }

    // co au serveur en utilisant l'adresse configurée dans le client
    if (connect(sock, (struct sockaddr *)&client->server_addr, sizeof(client->server_addr)) < 0) {
        perror("Client: Échec de la connexion au serveur");
        close(sock); // On ferme la socket si on échoue la connexion
        return false;
    }

    // Envoi de la requête
    // on check la taille car si send a envoyé moins d'octets alors prbm réseau au milieu
    if (send(sock, req, sizeof(chessRequest), 0) != sizeof(chessRequest)) {
        perror("Client: Erreur lors de l'envoi de la requête");
        close(sock);
        return false;
    }

    // Réception de la réponse
    // le flag MSG_WAITALL permet d'attendre d'avoir reçu toute la structure
    ssize_t bytes_received = recv(sock, res, sizeof(chessResponse), MSG_WAITALL);
    if (bytes_received != sizeof(chessResponse)) {
        fprintf(stderr, "Client: Réponse incomplète ou serveur déconnecté.\n");
        close(sock);
        return false;
    }

    // Fermeture du socket
    close(sock);
    return true;
}

void chess_client_init(chessClient *client, const char *server_ip, int port) {
    // Init de l'état du joueur
    client->current_user_id = -1; // -1 = pas connecté
    memset(client->current_username, 0, sizeof(client->current_username));     // permet de clear les valeurs qu'il y avait avant

    // Préparation de l'adresse du serveur
    memset(&client->server_addr, 0, sizeof(client->server_addr));
    client->server_addr.sin_family = AF_INET;
    client->server_addr.sin_port = htons(port); 
    
    // Convertit l'IP texte en binaire
    if (inet_pton(AF_INET, server_ip, &client->server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Client: IP serveur invalide (%s)\n", server_ip);
    }
}

bool chess_client_login(chessClient *client, const char *username, const char *password, int *out_user_id) {
    chessRequest req;
    chessResponse res;

    // on clean la structure
    memset(&req, 0, sizeof(chessRequest));
    
    // préparation de la requête
    req.type = REQ_LOGIN;
    strncpy(req.content.login_content.username, username, sizeof(req.content.login_content.username) - 1);
    strncpy(req.content.login_content.password, password, sizeof(req.content.login_content.password) - 1);

    // envoi de la requête
    if (!send_request_and_get_response(client, &req, &res)) {
        printf("Erreur réseau");
        return false;
    }

    // Traitement de la réponse
    if (res.type == RES_LOGIN && res.content.login_content.success) {
        // Mise à jour de l'état du client
        client->current_user_id = res.content.login_content.user_id;
        strncpy(client->current_username, res.content.login_content.username, sizeof(client->current_username) - 1);
        
        // Si le pointeur a été fourni, on le remplit
        if (out_user_id != NULL) {
            *out_user_id = client->current_user_id;
        }
        return true;
    }

    return false; // Identifiants invalides
}

bool chess_client_register(chessClient *client, const char *username, const char *password, int *out_user_id) {
    chessRequest req;
    chessResponse res;

    //clean de la structure
    memset(&req, 0, sizeof(chessRequest));
    
    // Préparation de la requête
    req.type = REQ_REGISTER;
    strncpy(req.content.register_content.username, username, sizeof(req.content.register_content.username) - 1);
    strncpy(req.content.register_content.password, password, sizeof(req.content.register_content.password) - 1);

    // envoi de la requête
    if (!send_request_and_get_response(client, &req, &res)) {
        return false; // Échec réseau
    }

    // Traitement de la réponse
    if (res.type == RES_REGISTER && res.content.register_content.success) {
        // Mise à jour de l'état du client
        client->current_user_id = res.content.register_content.user_id;
        strncpy(client->current_username, res.content.register_content.username, sizeof(client->current_username) - 1);
        
        // Si le pointeur a été fourni, on le remplit
        if (out_user_id != NULL) {
            *out_user_id = client->current_user_id;
        }
        return true;
    }

    return false; // Pseudo déjà pris ou erreur serveur
}

bool chess_client_join_matchmaking(chessClient *client, PoolType pool_type, int pool_id) {
    chessRequest req;
    req.type = REQ_JOIN_MATCHMAKING;
    req.content.join_matchmaking_content.user_id = client->current_user_id;
    strncpy(req.content.join_matchmaking_content.username, client->current_username, 30);
    req.content.join_matchmaking_content.pool_type = pool_type;
    req.content.join_matchmaking_content.pool_id = pool_id; 

    chessResponse res;
    
    if (!send_request_and_get_response(client, &req, &res)) {
        printf("Erreur réseau lors de la demande de matchmaking.\n");
        return false;
    }

    return res.type == RES_JOIN_MATCHMAKING && res.content.join_matchmaking_content.success;
}

bool chess_client_get_assigned_game(chessClient *client, struct sockaddr_storage *out_worker_addr) {
    chessRequest req;
    req.type = REQ_GET_ASSIGNED_GAME;
    req.content.get_assigned_game_content.user_id = client->current_user_id;

    chessResponse res;
    
    if (!send_request_and_get_response(client, &req, &res)) {
        return false;
    }

    if (res.type == RES_GET_ASSIGNED_GAME && res.content.get_assigned_game_content.success) {
        if (out_worker_addr != NULL) {
            *out_worker_addr = res.content.get_assigned_game_content.game_room_address;
        }
        return true;
    }

    return false;
}

bool chess_client_create_tournament(chessClient *client, int player_count, int *out_tournament_id) {
    chessRequest req;
    memset(&req, 0, sizeof(chessRequest));

    req.type = REQ_CREATE_TOURNAMENT;
    req.content.create_tournament_content.user_id = client->current_user_id;
    req.content.create_tournament_content.player_count = player_count;

    chessResponse res;
    if (!send_request_and_get_response(client, &req, &res)) {
        printf("Erreur réseau lors de la création du tournoi.\n");
        return false;
    }

    if (res.type == RES_CREATE_TOURNAMENT && res.content.create_tournament_content.success) {
        if (out_tournament_id) {
            *out_tournament_id = res.content.create_tournament_content.tournament_id;
        }
        return true;
    }

    printf("Le serveur a refusé la création du tournoi.\n");
    return false;
}