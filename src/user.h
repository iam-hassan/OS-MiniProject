#ifndef USER_H
#define USER_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_USERNAME 64
#define MAX_PASSWORD 64
#define MAX_USERS 128
#define USER_QUOTA_BYTES (10*1024*1024) // 10 MB per user

typedef struct {
    char username[MAX_USERNAME];
    char password[MAX_PASSWORD];
    size_t used_bytes;
} user_t;

bool user_signup(const char* username, const char* password);
bool user_login(const char* username, const char* password);
user_t* user_get(const char* username);
bool user_update_quota(const char* username, size_t bytes, bool add);

#endif // USER_H 