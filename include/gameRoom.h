#ifndef GAME_ROOM_H
#define GAME_ROOM_H
#define GAMEROOM_CONNECTION_TIMEOUT 180 // 180 secondes max pour que les 2 joueurs se connectent

#include <sys/socket.h>
#include <netinet/in.h>
#include "chessBoard.h"
#include "chessRequest.h"
#include "chessResponse.h"
#include "list.h"

/**
 * @brief Représente un salon de jeu (GameRoom) gérant une partie d'échecs, 
 * les joueurs actifs et les spectateurs.
 */
typedef struct {
    int game_room_id;                        /**< Id du salon de jeu */
    int white_player_id;                     /**< Id du joueur blanc */
    int black_player_id;                     /**< Id du joueur noir */
    int winner_id;                           /**< Id du gagnant de la partie (-1 si en cours) */

    bool is_running;                         /**< Vaut true tant que la salle doit tourner. Synchronise l'arrêt des threads. */

    List viewers;                            /**< liste contenant tous les ids des joueurs présents dans le salon (joueurs + spectateurs) */
    ChessBoard *board;                       /**< Pointeur vers l'état actuel de l'échiquier */

    int socket;                              /**< Descripteur de socket TCP du salon */
    struct sockaddr_in address;              /**< Adresse réseau TCP du salon */

    int chat_udp_socket;                     /**< Descripteur de socket du chat UDP */
    struct sockaddr_in chat_broadcast_addr;  /**< Adresse réseau du chat UDP */

    int board_udp_socket;                    /**< Descripteur de socket de diffusion UDP du match en temps réel */
    struct sockaddr_in board_broadcast_addr; /**< Adresse réseau de la diffusion UDP */

    int player_connected_counter;            /**< compteur des joueurs connectés pour le timeout TCP */

    pthread_mutex_t mutex;                   /**< Mutex protégeant l'accès concurrent au plateau et à la liste */

} GameRoom;

/**
 * @brief Représente un joueur ou spectateur dans le salon et stocke
 * ses coordonnées réseau pour l'envoi de paquets UDP.
 */
typedef struct {
    int user_id;                          /**< Identifiant unique du joueur */

    struct sockaddr_in chat_udp_address;  /**< IP et Port public pour envoyer le chat */
    bool chat_ready;                      /**< true si le serveur a reçu le packet d'initialisation sur le port chat */

    struct sockaddr_in board_udp_address; /**< IP et Port public pour envoyer le plateau */
    bool board_ready;                     /**< true si le serveur a reçu le packet d'initialisation sur le port plateau */
} ViewerInfo;

/**
 * @brief Identifie le canal UDP concerné.
 */
typedef enum {
    CHANNEL_CHAT,
    CHANNEL_BOARD
} UdpChannel;

/**
 * @brief Structure du tout premier paquet envoyé par le client sur chaque port UDP
 * pour initialiser le routage NAT.
 */
typedef struct {
    int user_id;
} UdpHelloPacket;

/**
 * @brief Initialise un salon de jeu avec ses paramètres par défaut.
 * * @param game_room Pointeur vers le salon de jeu à initialiser.
 * @param white_player_id Id du joueur blanc
 * @param black_player_id Id du joueur noir
 */
void gameroom_init(GameRoom *game_room, int white_player_id, int black_player_id);

/**
 * @brief Ferme le salon de jeu, libère les ressources et envoie un signal au worker parent.
 * * @param game_room Pointeur vers le salon de jeu à terminer.
 */
void gameroom_terminate(GameRoom *game_room);

/**
 * @brief Ajoute un nouveau joueur à la liste globale du salon (en tant que spectateur par défaut).
 * * @param game_room Pointeur vers le salon de jeu.
 * * @param viewer_id Joueur à ajouter
 * @return True si l'opération a réussi, False sinon
 */
bool gameroom_add_viewer(GameRoom* game_room, const int* viewer_id);

/**
 * @brief Met à jour les informations d'un joueur existant dans la liste du salon.
 * * @param game_room Pointeur vers le salon de jeu.
 * @param updated_viewer Pointeur vers la structure ViewerInfo contenant les nouvelles données
 * @return True si le joueur a été trouvé et mis à jour, False s'il est introuvable ou en cas d'erreur.
 */
bool gameroom_update_viewer(GameRoom* game_room, ViewerInfo* updated_viewer);

/**
 * @brief Retire un joueur de la liste du salon et libère sa place.
 * * @param game_room Pointeur vers le salon de jeu.
 * * @param viewer_id Joueur à enlever
 * @return True si le joueur a été trouvé et supprimé, False s'il est introuvable ou en cas d'erreur.
 */
bool gameroom_remove_viewer(GameRoom* game_room, const int* viewer_id);

/**
 * @brief Attend une connexion client et lit la requête entrante.
 * * @param game_room Pointeur vers l'instance de salon de jeu.
 * @param req Pointeur vers la structure où stocker la requête lue.
 * @param client_addr Pointeur vers la structure contenant les informations sur l'adresse du client.
 * @param addr_len Pointeur vers la longueur de la structure d'adresse.
 * @return Le socket du client accepté (>= 0) en cas de succès, -1 en cas d'erreur.
 */
int gameroom_accept_request(GameRoom *game_room, chessRequest *req, struct sockaddr *client_addr, socklen_t *addr_len);

/**
 * Traite une requête d'échecs et génère la réponse correspondante au niveau du salon de jeu.
 * @param game_room Pointeur vers l'instance de salon de jeu.
 * @param req Pointeur constant vers la requête entrante (lecture seule).
 * @param res Pointeur vers la structure de réponse à remplir par la fonction.
 */
void gameroom_process_request(GameRoom *game_room, const chessRequest *req, chessResponse *res);

/**
 * @brief Enregistre les coordonnées réseau UDP d'un client dans le salon de jeu.
 * @param game_room Pointeur vers l'instance de salon de jeu.
 * @param user_id Identifiant du joueur.
 * @param client_addr Pointeur vers l'adresse source UDP du client.
 * @param channel Le canal UDP à initialiser (CHANNEL_CHAT ou CHANNEL_BOARD).
 */
void gameroom_register_udp_client(GameRoom *game_room, int user_id, struct sockaddr_in *client_addr, UdpChannel channel);


/**
 * @brief Diffuse un message de chat à tous les joueurs prêts dans le salon.
 * @param game_room Pointeur vers le salon.
 * @param msg Le message sous forme de chaîne de caractères (null-terminated).
 */
static void broadcast_message(GameRoom *game_room, char *msg);


/**
 * @brief Diffuse l'état actuel de l'échiquier à tous les joueurs prêts.
 * @param game_room Pointeur vers le salon.
 */
static void broadcast_board(GameRoom *game_room);


/**
 * @brief Cherche un joueur dans la liste du salon par son ID.
 * @param game_room Pointeur vers le salon.
 * @param viewer_id L'ID du joueur à chercher.
 * @return L'index du joueur dans la liste, ou -1 s'il est introuvable.
 */
int gameroom_index_of_viewer(GameRoom* game_room, int viewer_id);

/**
 * @brief Attend que les deux joueurs se connectent au salon.
 * @param game_room Pointeur vers le salon.
 * @return true si les deux joueurs sont connectés à temps, false en cas de timeout ou d'erreur.
 */
bool gameroom_wait_for_players(GameRoom *game_room);

/**
 * @brief Boucle principale de la partie une fois les joueurs présents.
 * @param game_room Pointeur vers le salon.
 * @return true si la partie s'est terminée avec un gagnant/égalité, false en cas d'erreur.
 */
bool gameroom_run(GameRoom *game_room);

#endif