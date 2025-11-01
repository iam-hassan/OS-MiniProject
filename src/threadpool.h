#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <pthread.h>
#include <stdbool.h>
#include "queue.h"

typedef struct threadpool threadpool_t;

threadpool_t* threadpool_create(int thread_count, void* (*worker_func)(void*), queue_t* task_queue);
void threadpool_destroy(threadpool_t* pool);

#endif // THREADPOOL_H