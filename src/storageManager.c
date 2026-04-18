#include "storageManager.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <errno.h>
#include "utils.h"

static bool lock_mutex(pthread_mutex_t *mutex, const char *context) {
    int rc = pthread_mutex_lock(mutex);
    if (rc != 0) {
        LOG("%s: pthread_mutex_lock failed (%d)", context, rc);
        return false;
    }
    return true;
}

static bool unlock_mutex(pthread_mutex_t *mutex, const char *context) {
    int rc = pthread_mutex_unlock(mutex);
    if (rc != 0) {
        LOG("%s: pthread_mutex_unlock failed (%d)", context, rc);
        return false;
    }
    return true;
}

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
    if (!lock_mutex(&sm->users_mutex, "storage_manager_init/users")) {
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }
    FILE* fu = fopen(sm->users_file_path, "ab");
    if (fu) {
        if (fclose(fu) != 0) {
            LOG("storage_manager_init: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
            fu = NULL;
        }
    }
    else LOG("storage_manager_init: unable to open/create file '%s'", sm->users_file_path);
    if (!unlock_mutex(&sm->users_mutex, "storage_manager_init/users")) {
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }

    if (!lock_mutex(&sm->histories_mutex, "storage_manager_init/histories")) {
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }
    FILE* fh = fopen(sm->history_file_path, "ab");
    if (fh) {
        if (fclose(fh) != 0) {
            LOG("storage_manager_init: failed to close file '%s': %s", sm->history_file_path, strerror(errno));
            fh = NULL;
        }
    }
    else LOG("storage_manager_init: unable to open/create file '%s'", sm->history_file_path);
    if (!unlock_mutex(&sm->histories_mutex, "storage_manager_init/histories")) {
        free(sm->users_file_path);
        free(sm->history_file_path);
        return false;
    }

    return (fu != NULL) && (fh != NULL);
}

bool storage_manager_free(StorageManager *sm) {
    if (!sm) {
        LOG("storage_manager_free: invalid parameter (sm is NULL)");
        return false;
    }

    if (pthread_mutex_destroy(&sm->users_mutex) != 0) {
        LOG("storage_manager_free: failed to destroy users_mutex");
        return false;
    }

    if (pthread_mutex_destroy(&sm->histories_mutex) != 0) {
        LOG("storage_manager_free: failed to destroy histories_mutex");
        return false;
    }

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

    if (!lock_mutex(&sm->users_mutex, "storage_manager_create_user")) {
        return false;
    }
    
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
        LOG("storage_manager_create_user: unable to open file '%s'", sm->users_file_path);
        unlock_mutex(&sm->users_mutex, "storage_manager_create_user"); 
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
        if (fclose(f) != 0) {
            LOG("storage_manager_create_user: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
        }
        unlock_mutex(&sm->users_mutex, "storage_manager_create_user");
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
    
    if (fseek(f, 0, SEEK_END) != 0) {
        LOG("storage_manager_create_user: fseek failed for file '%s': %s", sm->users_file_path, strerror(errno));
        fclose(f);
        unlock_mutex(&sm->users_mutex, "storage_manager_create_user");
        return false;
    }
    
    size_t written = fwrite(out, sizeof(User), 1, f);

    if (fclose(f) != 0) {
        LOG("storage_manager_create_user: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
        unlock_mutex(&sm->users_mutex, "storage_manager_create_user");
        return false;
    }
    if (!unlock_mutex(&sm->users_mutex, "storage_manager_create_user")) {
        return false;
    }
    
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

    if (!lock_mutex(&sm->users_mutex, "storage_manager_update_user")) {
        return false;
    }
    FILE* f = fopen(sm->users_file_path, "rb+");
    if (!f) {
    LOG("storage_manager_update_user: unable to open file '%s'", sm->users_file_path);
    unlock_mutex(&sm->users_mutex, "storage_manager_update_user");
        return false;
    }

    User temp;
    bool found = false;
    while (!found && fread(&temp, sizeof(User), 1, f)) {
        if (temp.id == user->id) {
            if (fseek(f, -(long)sizeof(User), SEEK_CUR) != 0) {
                LOG("storage_manager_update_user: fseek failed for user ID %d: %s", user->id, strerror(errno));
                break;
            }
            if (fwrite(user, sizeof(User), 1, f) != 1) {
                LOG("storage_manager_update_user: failed to write user ID %d", user->id);
                break;
            }
            found = true;
        }
    }

    if (fclose(f) != 0) {
        LOG("storage_manager_update_user: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
        found = false;
    }
    if (!unlock_mutex(&sm->users_mutex, "storage_manager_update_user")) {
        return false;
    }
    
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

    if (!lock_mutex(&sm->users_mutex, "storage_manager_get_user_by_id")) {
        return false;
    }
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
    LOG("storage_manager_get_user_by_id: unable to open file '%s'", sm->users_file_path);
    unlock_mutex(&sm->users_mutex, "storage_manager_get_user_by_id");
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (out->id == id) {
            found = true;
        }
    }

    bool close_ok = true;
    if (fclose(f) != 0) {
        LOG("storage_manager_get_user_by_id: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
        close_ok = false;
    }
    if (!unlock_mutex(&sm->users_mutex, "storage_manager_get_user_by_id")) {
        return false;
    }
    if (!close_ok) {
        return false;
    }
    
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

    if (!lock_mutex(&sm->users_mutex, "storage_manager_get_user_by_pseudo")) {
        return false;
    }
    FILE* f = fopen(sm->users_file_path, "rb");
    if (!f) {
    LOG("storage_manager_get_user_by_pseudo: unable to open file '%s'", sm->users_file_path);
    unlock_mutex(&sm->users_mutex, "storage_manager_get_user_by_pseudo");
        return false;
    }

    bool found = false;
    while (!found && fread(out, sizeof(User), 1, f)) {
        if (strcmp(out->username, pseudo) == 0) {
            found = true;
        }
    }

    bool close_ok = true;
    if (fclose(f) != 0) {
        LOG("storage_manager_get_user_by_pseudo: failed to close file '%s': %s", sm->users_file_path, strerror(errno));
        close_ok = false;
    }
    if (!unlock_mutex(&sm->users_mutex, "storage_manager_get_user_by_pseudo")) {
        return false;
    }
    if (!close_ok) {
        return false;
    }
    
    if (!found) {
        LOG("storage_manager_get_user_by_pseudo: user '%s' not found", pseudo);
    }
    
    return found;
}

bool storage_manager_add_history(StorageManager *sm, const ChessHistory *h) {
    if (!sm || !h) return false;

    if (!lock_mutex(&sm->histories_mutex, "storage_manager_add_history")) {
        return false;
    }
    FILE *f = fopen(sm->history_file_path, "ab");
    if (!f) {
        LOG("storage_manager_add_history: unable to open file '%s'", sm->history_file_path);
        unlock_mutex(&sm->histories_mutex, "storage_manager_add_history");
        return false;
    }

    size_t written = fwrite(h, sizeof(ChessHistory), 1, f);
    if (fclose(f) != 0) {
        LOG("storage_manager_add_history: failed to close file '%s': %s", sm->history_file_path, strerror(errno));
        unlock_mutex(&sm->histories_mutex, "storage_manager_add_history");
        return false;
    }
    if (!unlock_mutex(&sm->histories_mutex, "storage_manager_add_history")) {
        return false;
    }

    if (written != 1) {
        LOG("storage_manager_add_history: failed to write history for users %d vs %d", h->white_id, h->black_id);
        return false;
    }
    return true;
}

int storage_manager_get_last_histories_by_user(StorageManager *sm, int user_id, ChessHistory *out_buffer, int max) {
    if (!sm || !out_buffer || max <= 0) return -1;

    if (!lock_mutex(&sm->histories_mutex, "storage_manager_get_last_histories_by_user")) {
        return -1;
    }
    FILE *f = fopen(sm->history_file_path, "rb");
    if (!f) {
        LOG("storage_manager_get_last_histories_by_user: unable to open file '%s'", sm->history_file_path);
        unlock_mutex(&sm->histories_mutex, "storage_manager_get_last_histories_by_user");
        return -1;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        LOG("storage_manager_get_last_histories_by_user: fseek end failed: %s", strerror(errno));
        fclose(f);
        unlock_mutex(&sm->histories_mutex, "storage_manager_get_last_histories_by_user");
        return -1;
    }

    long file_size = ftell(f);
    if (file_size < 0) {
        LOG("storage_manager_get_last_histories_by_user: ftell failed: %s", strerror(errno));
        fclose(f);
        unlock_mutex(&sm->histories_mutex, "storage_manager_get_last_histories_by_user");
        return -1;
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

    if (fclose(f) != 0) {
        LOG("storage_manager_get_last_histories_by_user: failed to close file '%s': %s", sm->history_file_path, strerror(errno));
        return found;
    }
    if (!unlock_mutex(&sm->histories_mutex, "storage_manager_get_last_histories_by_user")) {
        return found;
    }

    return found;
}