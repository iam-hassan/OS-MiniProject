#ifndef TASK_H
#define TASK_H

#include <stddef.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdatomic.h>

#define MAX_FILENAME 256

typedef enum {
    TASK_UPLOAD,
    TASK_DOWNLOAD,
    TASK_DELETE,
    TASK_LIST
} task_type_t;

typedef struct {
    task_type_t type;
    int client_fd;
    char username[64];
    char filename[MAX_FILENAME];
    void* data;
    size_t data_size;
    
    // For worker-to-client communication
    bool completed;
    bool success;
    char error_msg[256];
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    
    // For LIST operation
    char** file_list;
    int file_count;
    
    // Atomic reference counting for safe cleanup
    atomic_int ref_count;
} task_t;

task_t* task_create(task_type_t type, int client_fd, const char* username, const char* filename);
void task_destroy(task_t* task);

#endif // TASK_H
