#ifndef SHUTDOWN_H
#define SHUTDOWN_H

#include <stdbool.h>
#include <signal.h>

// Global shutdown flag
extern volatile sig_atomic_t shutdown_requested;

// Initialize shutdown handler
void shutdown_init(void);

// Check if shutdown is requested
bool should_shutdown(void);

// Request shutdown
void request_shutdown(void);

#endif // SHUTDOWN_H
