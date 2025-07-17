#ifndef LOCK_MANAGER_H
#define LOCK_MANAGER_H

#include <pthread.h>
#include <stdbool.h>

// Per-user and per-file lock manager for concurrency control
typedef struct lock_entry {
    char resource_key[256];  // "user:username" or "file:filename"
    pthread_mutex_t mutex;
    pthread_rwlock_t rwlock;
    int ref_count;
    struct lock_entry* next;
} lock_entry_t;

typedef struct {
    lock_entry_t** buckets;
    int num_buckets;
    pthread_mutex_t table_mutex;
} lock_manager_t;

// Initialize lock manager
lock_manager_t* lock_manager_create(int num_buckets);

// Acquire lock for a resource (user or file)
pthread_mutex_t* lock_manager_acquire_mutex(lock_manager_t* lm, const char* resource_key);

// Acquire read/write lock for a resource
pthread_rwlock_t* lock_manager_acquire_rwlock(lock_manager_t* lm, const char* resource_key);

// Release lock for a resource
void lock_manager_release(lock_manager_t* lm, const char* resource_key);

// Destroy lock manager
void lock_manager_destroy(lock_manager_t* lm);

#endif // LOCK_MANAGER_H
