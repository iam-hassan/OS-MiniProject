#ifndef QUEUE_H
#define QUEUE_H

#include <pthread.h>
#include <stdbool.h>

typedef struct queue_node {
    void* data;
    struct queue_node* next;
} queue_node_t;

typedef struct {
    queue_node_t* head;
    queue_node_t* tail;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int size;
} queue_t;

queue_t* queue_create();
void queue_destroy(queue_t* queue);
bool queue_enqueue(queue_t* queue, void* data);
void* queue_dequeue(queue_t* queue);
bool queue_is_empty(queue_t* queue);
int queue_size(queue_t* queue);

#endif // QUEUE_H
