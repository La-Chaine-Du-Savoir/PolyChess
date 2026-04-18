#ifndef GAME_REGISTRY
#define GAME_REGISTRY

#include "list.h"
#include "poolType.h"
#include <netinet/in.h>
#include <pthread.h>

typedef struct {
    int id;
    int white_id;
    char white_username[30];
    int black_id;
    char black_username[30];
    struct sockaddr_storage game_room_address;
    int pool_id;
    PoolType pool_type;
} Game;

typedef struct {
    List games;
    pthread_mutex_t mutex;
    pthread_mutex_t id_mutex;
    int next_id;
} GameRegistry;


bool game_registry_init(GameRegistry *gm);

bool game_registry_add_game(GameRegistry *gm, Game game);

bool game_registry_remove_by_id(GameRegistry *gm, Game *out_game, int id);

bool game_registry_get_by_id(GameRegistry *gm, Game *out_game, int id);

bool game_registry_get_by_player_id(GameRegistry *gm, Game *out_game, int player_id);

int game_registry_get_n_lasts(GameRegistry *gm, Game *buffer_games, size_t n);

void game_registry_free(GameRegistry *gm);

int game_registry_get_next_id(GameRegistry *gm);

#endif