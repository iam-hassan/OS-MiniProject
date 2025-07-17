#include "queue.h"
#include <stdlib.h>
#include <pthread.h>

queue_t* queue_create() {
    queue_t* queue = malloc(sizeof(queue_t));
    if (!queue) return NULL;
    queue->head = NULL;
    queue->tail = NULL;
    queue->size = 0;
    pthread_mutex_init(&queue->mutex, NULL);
    pthread_cond_init(&queue->cond, NULL);
    return queue;
}

void queue_destroy(queue_t* queue) {
    if (!queue) return;
    pthread_mutex_lock(&queue->mutex);
    queue_node_t* current = queue->head;
    while (current) {
        queue_node_t* next = current->next;
        free(current);
        current = next;
    }
    pthread_mutex_unlock(&queue->mutex);
    pthread_mutex_destroy(&queue->mutex);
    pthread_cond_destroy(&queue->cond);
    free(queue);
}

bool queue_enqueue(queue_t* queue, void* data) {
    if (!queue) return false;
    queue_node_t* new_node = malloc(sizeof(queue_node_t));
    if (!new_node) return false;
    new_node->data = data;
    new_node->next = NULL;
    pthread_mutex_lock(&queue->mutex);
    if (queue->tail) {
        queue->tail->next = new_node;
    } else {
        queue->head = new_node;
    }
    queue->tail = new_node;
    queue->size++;
    pthread_cond_signal(&queue->cond);
    pthread_mutex_unlock(&queue->mutex);
    return true;
}

void* queue_dequeue(queue_t* queue) {
    if (!queue) return NULL;
    pthread_mutex_lock(&queue->mutex);
    while (queue->size == 0) {
        pthread_cond_wait(&queue->cond, &queue->mutex);
    }
    queue_node_t* node = queue->head;
    void* data = node->data;
    queue->head = node->next;
    if (!queue->head) {
        queue->tail = NULL;
    }
    queue->size--;
    free(node);
    pthread_mutex_unlock(&queue->mutex);
    return data;
}

bool queue_is_empty(queue_t* queue) {
    if (!queue) return true;
    pthread_mutex_lock(&queue->mutex);
    bool empty = (queue->size == 0);
    pthread_mutex_unlock(&queue->mutex);
    return empty;
}

int queue_size(queue_t* queue) {
    if (!queue) return 0;
    pthread_mutex_lock(&queue->mutex);
    int size = queue->size;
    pthread_mutex_unlock(&queue->mutex);
    return size;
}