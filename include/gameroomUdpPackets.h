#ifndef GAMEROOM_UDP_PACKETS_H
#define GAMEROOM_UDP_PACKETS_H

/**
 * @brief Identifie le canal UDP concerné.
 */
typedef enum {
    CHANNEL_CHAT,
    CHANNEL_BOARD
} UdpChannel;

/**
 * @brief Identifiant de type pour savoir ce qu'on reçoit
 */
typedef enum {
    UDP_TYPE_HELLO,
    UDP_TYPE_CHAT_MSG,
    UDP_TYPE_BOARD_PACKET,
    UDP_TYPE_SERVER_ABANDON
} UdpPacketType;

/**
 * @brief Le paquet envoyé par le client pour ouvrir le canal NAT
 */
typedef struct {
    UdpPacketType type; // UDP_TYPE_HELLO
    int user_id;
} UdpHelloPacket;

/**
 * @brief Le paquet de message envoyé par le client (et redistribué par le serveur)
 */
typedef struct {
    UdpPacketType type; // UDP_TYPE_CHAT_MSG
    int sender_id;
    char text[256];
} UdpChatPacket;

/**
 * @brief Le paquet de plateau envoyé par le worker
 */
typedef struct {
    uint32_t hash;      // La signature unique du plateau
    ChessBoard board;   // Le plateau en lui-même
} UdpBoardPayload;

/**
 * @brief Le paquet d'abandon envoyé par le worker
 */
typedef struct {
    int quitter_id;     // L'ID du joueur qui a abandonné
    Color quitter_color;// La couleur (COLOR_WHITE ou COLOR_BLACK)
} UdpAbandonPayload;


/**
 * @brief Packet envoyé sur le port de plateau
 */
typedef struct {
    UdpPacketType type; // En-tête de type
    union {
        UdpBoardPayload board_state;
        UdpAbandonPayload abandon_payload;
    } payload; // Données réelles du packet UDP
} UdpBoardChannelPacket;

#endif
