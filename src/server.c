#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <dirent.h>
#include "queue.h"
#include "threadpool.h"
#include "user.h"
#include "file_ops.h"
#include "utils.h"
#include "task.h"
#include "lock_manager.h"
#include "shutdown.h"

#define PORT 8080
#define CLIENT_THREADS 4
#define WORKER_THREADS 4
#define MAX_BUFFER 4096
#define LOCK_BUCKETS 128

queue_t* client_queue;
queue_t* task_queue;
threadpool_t* client_pool;
threadpool_t* worker_pool;
lock_manager_t* lock_mgr;  // Global lock manager for per-user/per-file locking

void send_response(int client_fd, const char* msg) {
    write(client_fd, msg, strlen(msg));
}

// Worker thread function - processes tasks from task queue
void* worker_handler(void* arg) {
    task_t* task = (task_t*)arg;
    
    // Acquire per-user lock to serialize conflicting operations
    char user_key[300];
    snprintf(user_key, sizeof(user_key), "user:%s", task->username);
    pthread_mutex_t* user_lock = lock_manager_acquire_mutex(lock_mgr, user_key);
    pthread_mutex_lock(user_lock);
    
    // For file operations, also acquire per-file lock
    char file_key[300];
    pthread_rwlock_t* file_lock = NULL;
    if (task->type != TASK_LIST && task->filename[0] != '\0') {
        snprintf(file_key, sizeof(file_key), "file:%s", task->filename);
        file_lock = lock_manager_acquire_rwlock(lock_mgr, file_key);
        
        // Write lock for upload/delete, read lock for download
        if (task->type == TASK_DOWNLOAD) {
            pthread_rwlock_rdlock(file_lock);
        } else {
            pthread_rwlock_wrlock(file_lock);
        }
    }
    
    switch (task->type) {
        case TASK_UPLOAD: {
            // Check quota before upload
            if (!user_update_quota(task->username, task->data_size, true)) {
                task->success = false;
                snprintf(task->error_msg, sizeof(task->error_msg), "ERROR: Quota exceeded\n");
            } else {
                // Perform the upload
                if (file_upload(task->username, task->filename, task->data, task->data_size)) {
                    task->success = true;
                } else {
                    // Rollback quota if upload failed
                    user_update_quota(task->username, task->data_size, false);
                    task->success = false;
                    snprintf(task->error_msg, sizeof(task->error_msg), "ERROR: Could not upload file\n");
                }
            }
            break;
        }
        
        case TASK_DOWNLOAD: {
            void* data = NULL;
            size_t size = 0;
            if (file_download(task->username, task->filename, &data, &size)) {
                task->data = data;
                task->data_size = size;
                task->success = true;
            } else {
                task->success = false;
                snprintf(task->error_msg, sizeof(task->error_msg), "ERROR: File not found\n");
            }
            break;
        }
        
        case TASK_DELETE: {
            // Get file size before deletion for quota update
            char filepath[512];
            snprintf(filepath, sizeof(filepath), "storage/%s", task->filename);
            struct stat st;
            size_t file_size = 0;
            if (stat(filepath, &st) == 0) {
                file_size = st.st_size;
            }
            
            if (file_delete(task->username, task->filename)) {
                // Update quota after successful deletion
                user_update_quota(task->username, file_size, false);
                task->success = true;
            } else {
                task->success = false;
                snprintf(task->error_msg, sizeof(task->error_msg), "ERROR: Could not delete file\n");
            }
            break;
        }
        
        case TASK_LIST: {
            char** files = NULL;
            int count = 0;
            if (file_list(task->username, &files, &count)) {
                task->file_list = files;
                task->file_count = count;
                task->success = true;
            } else {
                task->file_count = 0;
                task->success = true; // Empty list is still success
            }
            break;
        }
    }
    
    // Release locks
    if (file_lock != NULL) {
        pthread_rwlock_unlock(file_lock);
        lock_manager_release(lock_mgr, file_key);
    }
    
    pthread_mutex_unlock(user_lock);
    lock_manager_release(lock_mgr, user_key);
    
    // Signal completion to client thread
    pthread_mutex_lock(&task->mutex);
    task->completed = true;
    pthread_cond_signal(&task->cond);
    pthread_mutex_unlock(&task->mutex);
    
    // Decrement reference count atomically
    task_destroy(task);
    
    return NULL;
}

// Client thread function - handles authentication and command parsing
void* client_handler(void* arg) {
    int client_fd = *(int*)arg;
    free(arg);
    
    char buffer[MAX_BUFFER];
    char username[64] = {0};
    bool authenticated = false;
    
    send_response(client_fd, "Connected to file server. Commands: SIGNUP, LOGIN, UPLOAD, DOWNLOAD, DELETE, LIST, QUIT\n");
    
    while (1) {
        memset(buffer, 0, sizeof(buffer));
        int n = read(client_fd, buffer, sizeof(buffer) - 1);
        if (n <= 0) break;
        
        buffer[n] = '\0';
        
        // Remove trailing newline
        char* newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        
        char cmd_copy[MAX_BUFFER];
        strncpy(cmd_copy, buffer, sizeof(cmd_copy) - 1);
        cmd_copy[sizeof(cmd_copy) - 1] = '\0';
        
        char* cmd = strtok(buffer, " ");
        if (!cmd) continue;
        
        if (strcmp(cmd, "QUIT") == 0) {
            send_response(client_fd, "Goodbye!\n");
            break;
        }
        else if (strcmp(cmd, "SIGNUP") == 0) {
            char* user = strtok(NULL, " ");
            char* pass = strtok(NULL, " ");
            if (user && pass) {
                if (user_signup(user, pass)) {
                    send_response(client_fd, "OK: User created\n");
                } else {
                    send_response(client_fd, "ERROR: User already exists\n");
                }
            } else {
                send_response(client_fd, "ERROR: Usage: SIGNUP username password\n");
            }
        }
        else if (strcmp(cmd, "LOGIN") == 0) {
            char* user = strtok(NULL, " ");
            char* pass = strtok(NULL, " ");
            if (user && pass) {
                if (user_login(user, pass)) {
                    strncpy(username, user, sizeof(username) - 1);
                    username[sizeof(username) - 1] = '\0';
                    authenticated = true;
                    
                    send_response(client_fd, "OK: Logged in\n");
                } else {
                    send_response(client_fd, "ERROR: Invalid credentials\n");
                }
            } else {
                send_response(client_fd, "ERROR: Usage: LOGIN username password\n");
            }
        }
        else if (strcmp(cmd, "UPLOAD") == 0) {
            if (!authenticated) {
                send_response(client_fd, "ERROR: Not logged in\n");
                continue;
            }
            
            char* filename = strtok(NULL, " ");
            if (!filename) {
                send_response(client_fd, "ERROR: Usage: UPLOAD filename size\n");
                continue;
            }
            
            char* size_str = strtok(NULL, " ");
            if (!size_str) {
                send_response(client_fd, "ERROR: Usage: UPLOAD filename size\n");
                continue;
            }
            
            size_t file_size = atol(size_str);
            if (file_size == 0 || file_size > 100 * 1024 * 1024) { // Max 100MB per file
                send_response(client_fd, "ERROR: Invalid file size\n");
                continue;
            }
            
            // Send ready signal
            send_response(client_fd, "READY\n");
            
            // Read file data
            char* file_data = malloc(file_size);
            if (!file_data) {
                send_response(client_fd, "ERROR: Memory allocation failed\n");
                continue;
            }
            
            size_t total_read = 0;
            while (total_read < file_size) {
                ssize_t bytes_read = read(client_fd, file_data + total_read, file_size - total_read);
                if (bytes_read <= 0) {
                    free(file_data);
                    send_response(client_fd, "ERROR: Failed to receive file data\n");
                    goto upload_cleanup;
                }
                total_read += bytes_read;
            }
            
            // Create task and submit to worker queue
            task_t* task = task_create(TASK_UPLOAD, client_fd, username, filename);
            if (!task) {
                free(file_data);
                send_response(client_fd, "ERROR: Failed to create task\n");
                continue;
            }
            
            task->data = file_data;
            task->data_size = file_size;
            
            // Enqueue task
            queue_enqueue(task_queue, task);
            
            // Wait for worker to complete
            pthread_mutex_lock(&task->mutex);
            while (!task->completed) {
                pthread_cond_wait(&task->cond, &task->mutex);
            }
            pthread_mutex_unlock(&task->mutex);
            
            // Send result to client
            if (task->success) {
                send_response(client_fd, "OK: File uploaded\n");
            } else {
                send_response(client_fd, task->error_msg);
            }
            
            task_destroy(task);
            
upload_cleanup:
            continue;
        }
        else if (strcmp(cmd, "DOWNLOAD") == 0) {
            if (!authenticated) {
                send_response(client_fd, "ERROR: Not logged in\n");
                continue;
            }
            
            char* filename = strtok(NULL, " ");
            if (!filename) {
                send_response(client_fd, "ERROR: Usage: DOWNLOAD filename\n");
                continue;
            }
            
            // Create task and submit to worker queue
            task_t* task = task_create(TASK_DOWNLOAD, client_fd, username, filename);
            if (!task) {
                send_response(client_fd, "ERROR: Failed to create task\n");
                continue;
            }
            
            // Enqueue task
            queue_enqueue(task_queue, task);
            
            // Wait for worker to complete
            pthread_mutex_lock(&task->mutex);
            while (!task->completed) {
                pthread_cond_wait(&task->cond, &task->mutex);
            }
            pthread_mutex_unlock(&task->mutex);
            
            // Send result to client
            if (task->success) {
                char response[1024];
                snprintf(response, sizeof(response), "OK: File found, size: %zu bytes\n", task->data_size);
                send_response(client_fd, response);
                
                // Send file content
                write(client_fd, task->data, task->data_size);
                // Send end marker on a new line
                send_response(client_fd, "---END OF FILE---\n");
            } else {
                send_response(client_fd, task->error_msg);
            }
            
            task_destroy(task);
        }
        else if (strcmp(cmd, "DELETE") == 0) {
            if (!authenticated) {
                send_response(client_fd, "ERROR: Not logged in\n");
                continue;
            }
            
            char* filename = strtok(NULL, " ");
            if (!filename) {
                send_response(client_fd, "ERROR: Usage: DELETE filename\n");
                continue;
            }
            
            // Create task and submit to worker queue
            task_t* task = task_create(TASK_DELETE, client_fd, username, filename);
            if (!task) {
                send_response(client_fd, "ERROR: Failed to create task\n");
                continue;
            }
            
            // Enqueue task
            queue_enqueue(task_queue, task);
            
            // Wait for worker to complete
            pthread_mutex_lock(&task->mutex);
            while (!task->completed) {
                pthread_cond_wait(&task->cond, &task->mutex);
            }
            pthread_mutex_unlock(&task->mutex);
            
            // Send result to client
            if (task->success) {
                send_response(client_fd, "OK: File deleted\n");
            } else {
                send_response(client_fd, task->error_msg);
            }
            
            task_destroy(task);
        }
        else if (strcmp(cmd, "LIST") == 0) {
            if (!authenticated) {
                send_response(client_fd, "ERROR: Not logged in\n");
                continue;
            }
            
            // Create task and submit to worker queue
            task_t* task = task_create(TASK_LIST, client_fd, username, NULL);
            if (!task) {
                send_response(client_fd, "ERROR: Failed to create task\n");
                continue;
            }
            
            // Enqueue task
            queue_enqueue(task_queue, task);
            
            // Wait for worker to complete
            pthread_mutex_lock(&task->mutex);
            while (!task->completed) {
                pthread_cond_wait(&task->cond, &task->mutex);
            }
            pthread_mutex_unlock(&task->mutex);
            
            // Send result to client
            char response[1024];
            snprintf(response, sizeof(response), "OK: %d files\n", task->file_count);
            send_response(client_fd, response);
            
            if (task->file_count > 0) {
                for (int i = 0; i < task->file_count; i++) {
                    snprintf(response, sizeof(response), "%s\n", task->file_list[i]);
                    send_response(client_fd, response);
                }
            }
            
            task_destroy(task);
        }
        else {
            send_response(client_fd, "ERROR: Unknown command\n");
        }
    }
    
    close(client_fd);
    return NULL;
}

int main() {
    // Initialize shutdown handler
    shutdown_init();
    
    // Create lock manager for per-user/per-file concurrency control
    lock_mgr = lock_manager_create(LOCK_BUCKETS);
    if (!lock_mgr) {
        fprintf(stderr, "Failed to create lock manager\n");
        return 1;
    }
    
    // Create queues
    client_queue = queue_create();
    task_queue = queue_create();
    
    // Create thread pools
    client_pool = threadpool_create(CLIENT_THREADS, client_handler, client_queue);
    worker_pool = threadpool_create(WORKER_THREADS, worker_handler, task_queue);

    // Setup server socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) die("socket");
    
    // Set socket options to reuse address
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);
    
    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) die("bind");
    if (listen(server_fd, 16) < 0) die("listen");
    
    printf("Server listening on port %d...\n", PORT);
    printf("Client threads: %d, Worker threads: %d\n", CLIENT_THREADS, WORKER_THREADS);
    printf("Press Ctrl+C for graceful shutdown\n");

    // Main accept loop with shutdown support
    while (!should_shutdown()) {
        struct timeval tv = {1, 0};  // 1 second timeout
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        
        int ready = select(server_fd + 1, &readfds, NULL, NULL, &tv);
        if (ready < 0) {
            if (should_shutdown()) break;
            continue;
        }
        if (ready == 0) continue;  // Timeout
        
        int* client_fd = malloc(sizeof(int));
        *client_fd = accept(server_fd, NULL, NULL);
        if (*client_fd < 0) {
            free(client_fd);
            continue;
        }
        printf("New client connected: fd=%d\n", *client_fd);
        queue_enqueue(client_queue, client_fd);
    }

    // Graceful cleanup
    printf("\nShutting down server...\n");
    exit(0);
    close(server_fd);
    
    printf("Destroying thread pools...\n");
    threadpool_destroy(client_pool);
    threadpool_destroy(worker_pool);
    
    printf("Cleaning up queues...\n");
    queue_destroy(client_queue);
    queue_destroy(task_queue);
    
    printf("Cleaning up lock manager...\n");
    lock_manager_destroy(lock_mgr);
    
    printf("Server shutdown complete.\n");
    return 0;
}
