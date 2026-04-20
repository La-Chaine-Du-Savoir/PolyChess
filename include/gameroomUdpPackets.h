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
    UDP_TYPE_HELLO = 0,
    UDP_TYPE_CHAT_MSG = 1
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
} UdpBoardPacket;

#endif
