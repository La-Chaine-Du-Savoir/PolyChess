#include "storageManager.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include "utils.h"

bool storage_manager_init(StorageManager *sm, const char* users_file_path, const char* history_file_path) {
    if (!sm || !users_file_path || !history_file_path) {
        LOG("storage_manager_init: invalid parameters (NULL)");
        return false;
    }

    sm->users_file_path = CHECK_NULL(
        malloc(strlen(users_file_path) + 1),
        "Failed to allocate memory for users_file_path in storage_manager_init"
    );
    strcpy(sm->users_file_path, users_file_path);

    sm->history_file_path = CHECK_NULL(
        malloc(strlen(history_file_path) + 1),
        "Failed to allocate memory for history_file_path in storage_manager_init"
    );
    strcpy(sm->history_file_path, history_file_path);

    /* Initialisation des mutex séparés pour users et histories */
    if (pthread_mutex_init(&sm->users_mutex, NULL) != 0) {
        LOG("storage_manager_init: failed to initialize users_mutex");
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }

    if (pthread_mutex_init(&sm->histories_mutex, NULL) != 0) {
        LOG("storage_manager_init: failed to initialize histories_mutex");
        pthread_mutex_destroy(&sm->users_mutex);
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }

    /* Crée les fichiers si nécessaire (mode append binaire) */
    pthread_mutex_lock(&sm->users_mutex);
    FILE* fu = fopen(sm->users_file_path, "ab");
    if (fu) fclose(fu);
    else LOG("storage_manager_init: unable to open/create file '%s'", sm->users_file_path);
    pthread_mutex_unlock(&sm->users_mutex);

    pthread_mutex_lock(&sm->histories_mutex);
    FILE* fh = fopen(sm->history_file_path, "ab");
    if (fh) fclose(fh);
    else LOG("storage_manager_init: unable to open/create file '%s'", sm->history_file_path);
    pthread_mutex_unlock(&sm->histories_mutex);

    return (fu != NULL) && (fh != NULL);
}

bool storage_manager_free(StorageManager *sm) {
    if (!sm) {
        LOG("storage_manager_free: invalid parameter (sm is NULL)");
        return false;
    }

    pthread_mutex_destroy(&sm->users_mutex);
    pthread_mutex_destroy(&sm->histories_mutex);

    if (sm->users_file_path) {
        free(sm->users_file_path);
        sm->users_file_path = NULL;
    }

    if (sm->history_file_path) {
        free(sm->history_file_path);
        sm->history_file_path = NULL;
    }

    return true;
}

bool storage_manager_create_user(StorageManager *sm, const char* username, const char* password, User* out) {
    if (!sm) {
        LOG("storage_manager_create_user: invalid parameter (sm is NULL)");
        return false;
    }

    pthread_mutex_lock(&sm->users_mutex);
    
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
        LOG("storage_manager_create_user: unable to open file '%s'", sm->users_file_path);
        pthread_mutex_unlock(&sm->users_mutex); 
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
        LOG("storage_manager_create_user: user '%s' already exists", username);
        fclose(f);
        pthread_mutex_unlock(&sm->users_mutex);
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
    pthread_mutex_unlock(&sm->users_mutex);
    
    if (written != 1) {
        LOG("storage_manager_create_user: failed to write user '%s'", username);
        return false;
    }
    
    return true;
}

bool storage_manager_update_user(StorageManager *sm, const User* user) {
    if (!sm || !user) {
        LOG("storage_manager_update_user: invalid parameters");
        return false;
    }

    pthread_mutex_lock(&sm->users_mutex);
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
    LOG("storage_manager_update_user: unable to open file '%s'", sm->users_file_path);
    pthread_mutex_unlock(&sm->users_mutex);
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
    pthread_mutex_unlock(&sm->users_mutex);
    
    if (!found) {
        LOG("storage_manager_update_user: user ID %d not found", user->id);
    }
    
    return found;
}

bool storage_manager_get_user_by_id(StorageManager *sm, int id, User* out) {
    if (!sm || !out) {
        LOG("storage_manager_get_user_by_id: invalid parameters");
        return false;
    }

    pthread_mutex_lock(&sm->users_mutex);
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
    LOG("storage_manager_get_user_by_id: unable to open file '%s'", sm->users_file_path);
    pthread_mutex_unlock(&sm->users_mutex);
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (out->id == id) {
            found = true;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->users_mutex);
    
    if (!found) {
        LOG("storage_manager_get_user_by_id: user ID %d not found", id);
    }
    
    return found;
}

bool storage_manager_get_user_by_pseudo(StorageManager *sm, const char* pseudo, User* out) {
    if (!sm || !out || !pseudo) {
        LOG("storage_manager_get_user_by_pseudo: invalid parameters");
        return false;
    }

    pthread_mutex_lock(&sm->users_mutex);
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
    LOG("storage_manager_get_user_by_pseudo: unable to open file '%s'", sm->users_file_path);
    pthread_mutex_unlock(&sm->users_mutex);
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (strcmp(out->username, pseudo) == 0) {
            found = true;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->users_mutex);
    
    if (!found) {
        LOG("storage_manager_get_user_by_pseudo: user '%s' not found", pseudo);
    }
    
    return found;
}

bool storage_manager_add_history(StorageManager *sm, const ChessHistory *h) {
    if (!sm || !h) return false;

    pthread_mutex_lock(&sm->histories_mutex);
    FILE *f = fopen(sm->history_file_path, "ab");
    if (!f) {
        LOG("storage_manager_add_history: unable to open file '%s'", sm->history_file_path);
        pthread_mutex_unlock(&sm->histories_mutex);
        return false;
    }

    size_t written = fwrite(h, sizeof(ChessHistory), 1, f);
    fclose(f);
    pthread_mutex_unlock(&sm->histories_mutex);

    if (written != 1) {
        LOG("storage_manager_add_history: failed to write history for users %d vs %d", h->white_id, h->black_id);
        return false;
    }
    return true;
}

int storage_manager_get_last_histories_by_user(StorageManager *sm, int user_id, ChessHistory *out_buffer, int max) {
    if (!sm || !out_buffer || max <= 0) return 0;

    pthread_mutex_lock(&sm->histories_mutex);
    FILE *f = fopen(sm->history_file_path, "rb");
    if (!f) {
        LOG("storage_manager_get_last_histories_by_user: unable to open file '%s'", sm->history_file_path);
        pthread_mutex_unlock(&sm->histories_mutex);
        return 0;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        pthread_mutex_unlock(&sm->histories_mutex);
        return 0;
    }

    long file_size = ftell(f);
    if (file_size < 0) {
        fclose(f);
        pthread_mutex_unlock(&sm->histories_mutex);
        return 0;
    }

    long entry_size = (long)sizeof(ChessHistory);
    long total = file_size / entry_size;
    int found = 0;

    /* Read entries from the end to get the most recent histories first */
    for (long idx = total - 1; idx >= 0 && found < max; idx--) {
        if (fseek(f, idx * entry_size, SEEK_SET) != 0) break;
        ChessHistory tmp;
        if (fread(&tmp, sizeof(ChessHistory), 1, f) != 1) break;
        if (tmp.white_id == user_id || tmp.black_id == user_id) {
            out_buffer[found++] = tmp;
        }
    }

    fclose(f);
    pthread_mutex_unlock(&sm->histories_mutex);

    return found;
}