#ifndef FILE_OPS_H
#define FILE_OPS_H

#include <stdbool.h>
#include <stddef.h>

bool file_upload(const char* username, const char* filename, const void* data, size_t size);
bool file_download(const char* username, const char* filename, void** data, size_t* size);
bool file_delete(const char* username, const char* filename);
bool file_list(const char* username, char*** files, int* count);
void file_list_free(char** files, int count);

#endif // FILE_OPS_H 