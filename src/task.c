#include "task.h"
#include <stdlib.h>
#include <string.h>

task_t* task_create(task_type_t type, int client_fd, const char* username, const char* filename) {
    task_t* task = malloc(sizeof(task_t));
    if (!task) return NULL;
    
    task->type = type;
    task->client_fd = client_fd;
    strncpy(task->username, username, sizeof(task->username) - 1);
    task->username[sizeof(task->username) - 1] = '\0';
    
    if (filename) {
        strncpy(task->filename, filename, sizeof(task->filename) - 1);
        task->filename[sizeof(task->filename) - 1] = '\0';
    } else {
        task->filename[0] = '\0';
    }
    
    task->data = NULL;
    task->data_size = 0;
    task->completed = false;
    task->success = false;
    task->error_msg[0] = '\0';
    task->file_list = NULL;
    task->file_count = 0;
    atomic_init(&task->ref_count, 2);  // One for client, one for worker
    
    pthread_mutex_init(&task->mutex, NULL);
    pthread_cond_init(&task->cond, NULL);
    
    return task;
}

void task_destroy(task_t* task) {
    if (!task) return;
    
    // Atomically decrement and get the new value
    int old_ref = atomic_fetch_sub(&task->ref_count, 1);
    
    // If we were the last reference (old value was 1, now it's 0)
    if (old_ref == 1) {
        if (task->data) {
            free(task->data);
        }
        
        if (task->file_list) {
            for (int i = 0; i < task->file_count; i++) {
                free(task->file_list[i]);
            }
            free(task->file_list);
        }
        
        pthread_mutex_destroy(&task->mutex);
        pthread_cond_destroy(&task->cond);
        free(task);
    }
}
