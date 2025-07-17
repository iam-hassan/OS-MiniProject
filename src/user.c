#include "user.h"
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>

static pthread_mutex_t user_mutex = PTHREAD_MUTEX_INITIALIZER;

// Helper function to create user directory structure
static bool create_user_directories(const char* username) {
    char path[512];
    
    // Create user folder
    snprintf(path, sizeof(path), "%s", username);
    mkdir(path, 0777);
    
    // Create upload folder
    snprintf(path, sizeof(path), "%s/upload", username);
    mkdir(path, 0777);
    
    // Create downloaded folder
    snprintf(path, sizeof(path), "%s/downloaded", username);
    mkdir(path, 0777);
    
    return true;
}

// Helper function to get user file path
static void get_user_file_path(const char* username, char* path, size_t path_size) {
    snprintf(path, path_size, "%s/user.txt", username);
}

bool user_signup(const char* username, const char* password) {
    pthread_mutex_lock(&user_mutex);
    
    char filepath[512];
    get_user_file_path(username, filepath, sizeof(filepath));
    
    // Check if user already exists
    FILE* f = fopen(filepath, "r");
    if (f) {
        fclose(f);
        pthread_mutex_unlock(&user_mutex);
        return false; // User already exists
    }
    
    // Create user directories
    create_user_directories(username);
    
    // Create user file with credentials
    f = fopen(filepath, "w");
    if (!f) {
        pthread_mutex_unlock(&user_mutex);
        return false;
    }
    
    fprintf(f, "%s\n%s\n0\n", username, password); // username, password, used_bytes
    fclose(f);
    
    pthread_mutex_unlock(&user_mutex);
    return true;
}

bool user_login(const char* username, const char* password) {
    pthread_mutex_lock(&user_mutex);
    
    char filepath[512];
    get_user_file_path(username, filepath, sizeof(filepath));
    
    FILE* f = fopen(filepath, "r");
    if (!f) {
        pthread_mutex_unlock(&user_mutex);
        return false; // User doesn't exist
    }
    
    char stored_username[MAX_USERNAME];
    char stored_password[MAX_PASSWORD];
    
    if (fscanf(f, "%63s\n%63s\n", stored_username, stored_password) != 2) {
        fclose(f);
        pthread_mutex_unlock(&user_mutex);
        return false;
    }
    
    fclose(f);
    
    bool match = (strcmp(username, stored_username) == 0 && 
                  strcmp(password, stored_password) == 0);
    
    pthread_mutex_unlock(&user_mutex);
    return match;
}

user_t* user_get(const char* username) {
    pthread_mutex_lock(&user_mutex);
    
    char filepath[512];
    get_user_file_path(username, filepath, sizeof(filepath));
    
    FILE* f = fopen(filepath, "r");
    if (!f) {
        pthread_mutex_unlock(&user_mutex);
        return NULL;
    }
    
    static user_t user; // Static to persist after function returns
    
    size_t used_bytes;
    if (fscanf(f, "%63s\n%63s\n%zu\n", user.username, user.password, &used_bytes) != 3) {
        fclose(f);
        pthread_mutex_unlock(&user_mutex);
        return NULL;
    }
    
    user.used_bytes = used_bytes;
    fclose(f);
    
    pthread_mutex_unlock(&user_mutex);
    return &user;
}

bool user_update_quota(const char* username, size_t bytes, bool add) {
    pthread_mutex_lock(&user_mutex);
    
    char filepath[512];
    get_user_file_path(username, filepath, sizeof(filepath));
    
    FILE* f = fopen(filepath, "r");
    if (!f) {
        pthread_mutex_unlock(&user_mutex);
        return false;
    }
    
    char stored_username[MAX_USERNAME];
    char stored_password[MAX_PASSWORD];
    size_t used_bytes;
    
    if (fscanf(f, "%63s\n%63s\n%zu\n", stored_username, stored_password, &used_bytes) != 3) {
        fclose(f);
        pthread_mutex_unlock(&user_mutex);
        return false;
    }
    fclose(f);
    
    // Update quota
    if (add) {
        if (used_bytes + bytes > USER_QUOTA_BYTES) {
            pthread_mutex_unlock(&user_mutex);
            return false; // Quota exceeded
        }
        used_bytes += bytes;
    } else {
        if (used_bytes < bytes) {
            used_bytes = 0;
        } else {
            used_bytes -= bytes;
        }
    }
    
    // Write updated data back
    f = fopen(filepath, "w");
    if (!f) {
        pthread_mutex_unlock(&user_mutex);
        return false;
    }
    
    fprintf(f, "%s\n%s\n%zu\n", stored_username, stored_password, used_bytes);
    fclose(f);
    
    pthread_mutex_unlock(&user_mutex);
    return true;
} 