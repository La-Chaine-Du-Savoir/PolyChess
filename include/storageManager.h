#ifndef STORAGE_MANAGER
#define STORAGE_MANAGER

typedef struct {
    int id;
    char pseudo[30];
    char password[50];
} User;

typedef struct {
    
} StorageManager;


bool storage_manager_insert_user(User *user);

bool storage_manager_get_user_by_id(int id);

bool storage_manager_get_user_by_pseudo(char *pseudo);

bool storage_manager_update_user(User *user);

bool storage_manager_insert_historique(char *historique);

#endif