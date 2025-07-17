#include "lock_manager.h"
#include <stdlib.h>
#include <string.h>

// Simple hash function for resource keys
static unsigned int hash(const char* str, int num_buckets) {
    unsigned int hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c;
    return hash % num_buckets;
}

lock_manager_t* lock_manager_create(int num_buckets) {
    lock_manager_t* lm = malloc(sizeof(lock_manager_t));
    if (!lm) return NULL;
    
    lm->num_buckets = num_buckets;
    lm->buckets = calloc(num_buckets, sizeof(lock_entry_t*));
    if (!lm->buckets) {
        free(lm);
        return NULL;
    }
    
    pthread_mutex_init(&lm->table_mutex, NULL);
    return lm;
}

pthread_mutex_t* lock_manager_acquire_mutex(lock_manager_t* lm, const char* resource_key) {
    unsigned int bucket = hash(resource_key, lm->num_buckets);
    
    pthread_mutex_lock(&lm->table_mutex);
    
    // Find or create lock entry
    lock_entry_t* entry = lm->buckets[bucket];
    while (entry != NULL) {
        if (strcmp(entry->resource_key, resource_key) == 0) {
            entry->ref_count++;
            pthread_mutex_unlock(&lm->table_mutex);
            return &entry->mutex;
        }
        entry = entry->next;
    }
    
    // Create new entry
    entry = malloc(sizeof(lock_entry_t));
    strncpy(entry->resource_key, resource_key, sizeof(entry->resource_key) - 1);
    entry->resource_key[sizeof(entry->resource_key) - 1] = '\0';
    pthread_mutex_init(&entry->mutex, NULL);
    pthread_rwlock_init(&entry->rwlock, NULL);
    entry->ref_count = 1;
    entry->next = lm->buckets[bucket];
    lm->buckets[bucket] = entry;
    
    pthread_mutex_unlock(&lm->table_mutex);
    return &entry->mutex;
}

pthread_rwlock_t* lock_manager_acquire_rwlock(lock_manager_t* lm, const char* resource_key) {
    unsigned int bucket = hash(resource_key, lm->num_buckets);
    
    pthread_mutex_lock(&lm->table_mutex);
    
    // Find or create lock entry
    lock_entry_t* entry = lm->buckets[bucket];
    while (entry != NULL) {
        if (strcmp(entry->resource_key, resource_key) == 0) {
            entry->ref_count++;
            pthread_mutex_unlock(&lm->table_mutex);
            return &entry->rwlock;
        }
        entry = entry->next;
    }
    
    // Create new entry
    entry = malloc(sizeof(lock_entry_t));
    strncpy(entry->resource_key, resource_key, sizeof(entry->resource_key) - 1);
    entry->resource_key[sizeof(entry->resource_key) - 1] = '\0';
    pthread_mutex_init(&entry->mutex, NULL);
    pthread_rwlock_init(&entry->rwlock, NULL);
    entry->ref_count = 1;
    entry->next = lm->buckets[bucket];
    lm->buckets[bucket] = entry;
    
    pthread_mutex_unlock(&lm->table_mutex);
    return &entry->rwlock;
}

void lock_manager_release(lock_manager_t* lm, const char* resource_key) {
    unsigned int bucket = hash(resource_key, lm->num_buckets);
    
    pthread_mutex_lock(&lm->table_mutex);
    
    lock_entry_t* entry = lm->buckets[bucket];
    lock_entry_t* prev = NULL;
    
    while (entry != NULL) {
        if (strcmp(entry->resource_key, resource_key) == 0) {
            entry->ref_count--;
            if (entry->ref_count == 0) {
                // Remove entry
                if (prev == NULL) {
                    lm->buckets[bucket] = entry->next;
                } else {
                    prev->next = entry->next;
                }
                pthread_mutex_destroy(&entry->mutex);
                pthread_rwlock_destroy(&entry->rwlock);
                free(entry);
            }
            pthread_mutex_unlock(&lm->table_mutex);
            return;
        }
        prev = entry;
        entry = entry->next;
    }
    
    pthread_mutex_unlock(&lm->table_mutex);
}

void lock_manager_destroy(lock_manager_t* lm) {
    if (!lm) return;
    
    for (int i = 0; i < lm->num_buckets; i++) {
        lock_entry_t* entry = lm->buckets[i];
        while (entry != NULL) {
            lock_entry_t* next = entry->next;
            pthread_mutex_destroy(&entry->mutex);
            pthread_rwlock_destroy(&entry->rwlock);
            free(entry);
            entry = next;
        }
    }
    
    free(lm->buckets);
    pthread_mutex_destroy(&lm->table_mutex);
    free(lm);
}
