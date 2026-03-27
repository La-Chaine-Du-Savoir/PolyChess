#include "chessClient.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>


static bool send_request_and_get_response(const chessClient *client, const chessRequest *req, chessResponse *res) {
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