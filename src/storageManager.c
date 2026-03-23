#include "storageManager.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include "utils.h"

bool storage_manager_init(StorageManager *sm, const char* users_file_path) {
    if (!sm || !users_file_path) {
        LOG("storage_manager_init: Parametres invalides (sm ou users_file_path est NULL)");
        return false;
    }

    sm->users_file_path = CHECK_NULL(
        malloc(strlen(users_file_path) + 1),
        "Failed to allocate memory for users_file_path in storage_manager_init"
    );
    
    strcpy(sm->users_file_path, users_file_path);

    // Initialisation du mutex
    if (pthread_mutex_init(&sm->mutex, NULL) != 0) {
        LOG("storage_manager_init: Echec de l'initialisation du mutex");
        free(sm->users_file_path);
        return false;
    }

    pthread_mutex_lock(&sm->mutex);

    // Vérification de l'existence du fichier ou création s'il n'existe pas
    FILE* f = fopen(sm->users_file_path, "ab");
    if (f) {
        fclose(f);
    } else {
        LOG("storage_manager_init: Impossible d'ouvrir/creer le fichier '%s'", sm->users_file_path);
    }
    
    pthread_mutex_unlock(&sm->mutex);

    return (f != NULL);
}

bool storage_manager_free(StorageManager *sm) {
    if (!sm) {
        LOG("storage_manager_free: Parametre invalide (sm est NULL)");
        return false;
    }

    pthread_mutex_destroy(&sm->mutex);

    if (sm->users_file_path) {
        free(sm->users_file_path);
        sm->users_file_path = NULL;
    }

    return true;
}

bool storage_manager_create_user(StorageManager *sm, const char* username, const char* password, User* out) {
    if (!sm) {
        LOG("storage_manager_create_user: Parametre invalide (sm est NULL)");
        return false;
    }

    pthread_mutex_lock(&sm->mutex);
    
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
        LOG("storage_manager_create_user: Impossible d'ouvrir le fichier '%s'", sm->users_file_path);
        pthread_mutex_unlock(&sm->mutex); 
        return false; 
    }

    User temp;
    bool exists = false;
    int max_id = 0;

    while (!exists && fread(&temp, sizeof(User), 1, f)) {
        if (strcmp(temp.username, username) == 0) {
            exists = true;
        }
        if (temp.id > max_id) {
            max_id = temp.id;
        }
    }

    if (exists) {
        LOG("storage_manager_create_user: L'utilisateur '%s' existe deja", username);
        fclose(f);
        pthread_mutex_unlock(&sm->mutex);
        return false;
    }

    const int next_id = max_id + 1;

    // Initialisation de la structure
    memset(out, 0, sizeof(User));
    out->id = next_id;
    strncpy(out->username, username, 29);
    strncpy(out->password, password, 49);
    out->wins = 0;
    out->losses = 0;
    out->draws = 0;
    out->ratio = 0.0f;
    
    fseek(f, 0, SEEK_END);
    
    size_t written = fwrite(out, sizeof(User), 1, f);

    fclose(f);
    pthread_mutex_unlock(&sm->mutex);
    
    if (written != 1) {
        LOG("storage_manager_create_user: Echec de l'ecriture de l'utilisateur '%s'", username);
        return false;
    }
    
    return true;
}

bool storage_manager_update_user(StorageManager *sm, const User* user) {
    if (!sm || !user) {
        LOG("storage_manager_update_user: Parametres invalides");
        return false;
    }

    pthread_mutex_lock(&sm->mutex);
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
        LOG("storage_manager_update_user: Impossible d'ouvrir le fichier '%s'", sm->users_file_path);
        pthread_mutex_unlock(&sm->mutex);
        return false;
    }

    User temp;
    bool found = false;
    while (!found && fread(&temp, sizeof(User), 1, f)) {
        if (temp.id == user->id) {
            fseek(f, -(long)sizeof(User), SEEK_CUR);
            fwrite(user, sizeof(User), 1, f);
            found = true;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->mutex);
    
    if (!found) {
        LOG("storage_manager_update_user: Utilisateur ID %d non trouve", user->id);
    }
    
    return found;
}

bool storage_manager_get_user_by_id(StorageManager *sm, int id, User* out) {
    if (!sm || !out) {
        LOG("storage_manager_get_user_by_id: Parametres invalides");
        return false;
    }

    pthread_mutex_lock(&sm->mutex);
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
        LOG("storage_manager_get_user_by_id: Impossible d'ouvrir le fichier '%s'", sm->users_file_path);
        pthread_mutex_unlock(&sm->mutex);
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (out->id == id) {
            found = true;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->mutex);
    
    if (!found) {
        LOG("storage_manager_get_user_by_id: Utilisateur ID %d non trouve", id);
    }
    
    return found;
}

bool storage_manager_get_user_by_pseudo(StorageManager *sm, const char* pseudo, User* out) {
    if (!sm || !out || !pseudo) {
        LOG("storage_manager_get_user_by_pseudo: Parametres invalides");
        return false;
    }

    pthread_mutex_lock(&sm->mutex);
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
        LOG("storage_manager_get_user_by_pseudo: Impossible d'ouvrir le fichier '%s'", sm->users_file_path);
        pthread_mutex_unlock(&sm->mutex);
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (strcmp(out->username, pseudo) == 0) {
            found = true;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->mutex);
    
    if (!found) {
        LOG("storage_manager_get_user_by_pseudo: Utilisateur '%s' non trouve", pseudo);
    }
    
    return found;
}