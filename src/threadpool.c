#include "threadpool.h"
#include <stdlib.h>
#include <pthread.h>
#include <stdbool.h>

struct threadpool {
    pthread_t* threads;
    int thread_count;
    queue_t* task_queue;
    void* (*worker_func)(void*);
    bool shutdown;
};

static void* threadpool_worker(void* arg) {
    threadpool_t* pool = (threadpool_t*)arg;
    while (!pool->shutdown) {
        void* task = queue_dequeue(pool->task_queue);
        if (task && pool->worker_func) {
            pool->worker_func(task);
        }
    }
    return NULL;
}

threadpool_t* threadpool_create(int thread_count, void* (*worker_func)(void*), queue_t* task_queue) {
    threadpool_t* pool = malloc(sizeof(threadpool_t));
    if (!pool) return NULL;
    pool->threads = malloc(sizeof(pthread_t) * thread_count);
    pool->thread_count = thread_count;
    pool->task_queue = task_queue;
    pool->worker_func = worker_func;
    pool->shutdown = false;
    for (int i = 0; i < thread_count; ++i) {
        pthread_create(&pool->threads[i], NULL, threadpool_worker, pool);
    }
    return pool;
}

void threadpool_destroy(threadpool_t* pool) {
    if (!pool) return;
    pool->shutdown = true;
    for (int i = 0; i < pool->thread_count; ++i) {
        pthread_cond_broadcast(&pool->task_queue->cond);
    }
    for (int i = 0; i < pool->thread_count; ++i) {
        pthread_join(pool->threads[i], NULL);
    }
    free(pool->threads);
    free(pool);
} 