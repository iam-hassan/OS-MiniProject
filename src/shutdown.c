#include "shutdown.h"
#include <stdio.h>

volatile sig_atomic_t shutdown_requested = 0;

static void signal_handler(int signum) {
    (void)signum;  // Suppress unused parameter warning
    shutdown_requested = 1;
    printf("\nShutdown signal received. Cleaning up...\n");
}

void shutdown_init(void) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
}

bool should_shutdown(void) {
    return shutdown_requested != 0;
}

void request_shutdown(void) {
    shutdown_requested = 1;
}
