#define _GNU_SOURCE
#include "file_ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>

#define STORAGE_DIR "storage"

static void ensure_storage_dirs() {
    mkdir(STORAGE_DIR, 0777);
}

bool file_upload(const char* username, const char* filename, const void* data, size_t size) {
    (void)username; // Unused parameter
    ensure_storage_dirs();
    
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);
    
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    
    fwrite(data, 1, size, f);
    fclose(f);
    return true;
}

bool file_download(const char* username, const char* filename, void** data, size_t* size) {
    (void)username; // Unused parameter
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);
    
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    *data = malloc(*size);
    if (!*data) {
        fclose(f);
        return false;
    }
    
    fread(*data, 1, *size, f);
    fclose(f);
    return true;
}

bool file_delete(const char* username, const char* filename) {
    (void)username; // Unused parameter
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", STORAGE_DIR, filename);
    return remove(path) == 0;
}

bool file_list(const char* username, char*** files, int* count) {
    (void)username; // Unused parameter
    char path[512];
    snprintf(path, sizeof(path), "%s", STORAGE_DIR);
    
    DIR* dir = opendir(path);
    if (!dir) {
        *files = NULL;
        *count = 0;
        return true; // Empty list is valid
    }
    
    struct dirent* entry;
    int cap = 16;
    *files = malloc(sizeof(char*) * cap);
    *count = 0;
    
    while ((entry = readdir(dir))) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        
        if (*count >= cap) {
            cap *= 2;
            *files = realloc(*files, sizeof(char*) * cap);
        }
        (*files)[*count] = strdup(entry->d_name);
        (*count)++;
    }
    
    closedir(dir);
    return true;
}

void file_list_free(char** files, int count) {
    for (int i = 0; i < count; ++i) free(files[i]);
    free(files);
} 