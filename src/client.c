#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <stdbool.h>

#define PORT 8080
#define SERVER_IP "127.0.0.1"
#define MAX_BUFFER 4096

// Global username for folder operations
char current_username[64] = {0};
bool is_logged_in = false;

static int read_line(int fd, char* buf, size_t maxlen) {
    size_t pos = 0;
    while (pos + 1 < maxlen) {
        char c;
        ssize_t n = read(fd, &c, 1);
        if (n == 0) {
            if (pos == 0) return 0;
            break;
        }
        if (n < 0) {
            return -1;
        }
        buf[pos++] = c;
        if (c == '\n') break;
    }
    buf[pos] = '\0';
    return (int)pos;
}

void ensure_user_dirs(const char* username) {
    char path[512];
    
    // Create username folder
    snprintf(path, sizeof(path), "%s", username);
    mkdir(path, 0777);
    
    // Create upload folder
    snprintf(path, sizeof(path), "%s/upload", username);
    mkdir(path, 0777);
    
    // Create downloaded folder
    snprintf(path, sizeof(path), "%s/downloaded", username);
    mkdir(path, 0777);
}

int main() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); exit(1); }
    
    struct sockaddr_in serv_addr = {0};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &serv_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("connect"); exit(1);
    }
    
    char buf[MAX_BUFFER];
    
    // Read welcome message
    int n = read_line(sock, buf, sizeof(buf));
    if (n > 0) {
        printf("Server: %s", buf);
        fflush(stdout);
    }
    
    printf("\n=== File Storage Client ===\n");
    printf("Commands:\n");
    printf("  SIGNUP <username> <password>\n");
    printf("  LOGIN <username> <password>\n");
    printf("  UPLOAD <filename>  (file must be in <username>/upload/ folder)\n");
    printf("  DOWNLOAD <filename>  (saves to <username>/downloaded/ folder)\n");
    printf("  DELETE <filename>\n");
    printf("  LIST\n");
    printf("  QUIT\n\n");
    
    while (fgets(buf, sizeof(buf), stdin)) {
        buf[strcspn(buf, "\n")] = '\0';
        
        if (strlen(buf) == 0) continue;
        
        // Parse command
        char cmd_copy[MAX_BUFFER];
        strncpy(cmd_copy, buf, sizeof(cmd_copy) - 1);
        cmd_copy[sizeof(cmd_copy) - 1] = '\0';
        
        char* cmd_tok = strtok(cmd_copy, " ");
        
        if (cmd_tok && strcmp(cmd_tok, "SIGNUP") == 0) {
            char* username = strtok(NULL, " ");
            if (username) {
                // Create user directories when signing up
                ensure_user_dirs(username);
            }
            
            // Send command to server
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read response
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) break;
            printf("Server: %s", buf);
            fflush(stdout);
            
        } else if (cmd_tok && strcmp(cmd_tok, "LOGIN") == 0) {
            char* username = strtok(NULL, " ");
            
            // Send command to server
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read response
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) break;
            printf("Server: %s", buf);
            fflush(stdout);
            
            // If login successful, save username
            if (strncmp(buf, "OK:", 3) == 0 && username) {
                strncpy(current_username, username, sizeof(current_username) - 1);
                current_username[sizeof(current_username) - 1] = '\0';
                is_logged_in = true;
                ensure_user_dirs(current_username);
                printf("Logged in as: %s\n", current_username);
            }
            
        } else if (cmd_tok && strcmp(cmd_tok, "UPLOAD") == 0) {
            if (!is_logged_in) {
                printf("ERROR: Please login first\n");
                continue;
            }
            
            char* filename = strtok(NULL, " ");
            if (!filename) {
                printf("Usage: UPLOAD <filename>\n");
                continue;
            }
            
            // Construct path to file in upload folder
            char filepath[512];
            snprintf(filepath, sizeof(filepath), "%s/upload/%s", current_username, filename);
            
            // Get file size
            struct stat st;
            if (stat(filepath, &st) != 0) {
                printf("ERROR: File not found in %s/upload/ folder\n", current_username);
                continue;
            }
            
            size_t file_size = st.st_size;
            
            // Send UPLOAD command with filename and size
            char upload_cmd[512];
            snprintf(upload_cmd, sizeof(upload_cmd), "UPLOAD %s %zu\n", filename, file_size);
            write(sock, upload_cmd, strlen(upload_cmd));
            
            // Wait for READY signal
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) {
                printf("Connection closed\n");
                break;
            }
            
            printf("Server: %s", buf);
            fflush(stdout);
            
            if (strncmp(buf, "READY", 5) == 0) {
                // Open and send file
                FILE* f = fopen(filepath, "rb");
                if (!f) {
                    printf("ERROR: Cannot open file %s\n", filepath);
                    continue;
                }
                
                char file_buf[4096];
                size_t total_sent = 0;
                size_t bytes_read;
                
                while ((bytes_read = fread(file_buf, 1, sizeof(file_buf), f)) > 0) {
                    write(sock, file_buf, bytes_read);
                    total_sent += bytes_read;
                }
                
                fclose(f);
                printf("Sent %zu bytes\n", total_sent);
                
                // Read response
                n = read_line(sock, buf, sizeof(buf));
                if (n > 0) {
                    printf("Server: %s", buf);
                    fflush(stdout);
                }
            }
            
        } else if (cmd_tok && strcmp(cmd_tok, "DOWNLOAD") == 0) {
            if (!is_logged_in) {
                printf("ERROR: Please login first\n");
                continue;
            }
            
            char* filename = strtok(NULL, " ");
            if (!filename) {
                printf("Usage: DOWNLOAD <filename>\n");
                continue;
            }
            
            // Send command
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read first response line
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) break;
            printf("Server: %s", buf);
            fflush(stdout);
            
            // If it's an error, continue
            if (strncmp(buf, "ERROR:", 6) == 0) {
                continue;
            }
            
            // Parse file size from response
            size_t file_size = 0;
            sscanf(buf, "OK: File found, size: %zu bytes", &file_size);
            
            if (file_size == 0) {
                printf("ERROR: Invalid file size\n");
                continue;
            }
            
            // Create path to save file in downloaded folder
            char save_path[512];
            snprintf(save_path, sizeof(save_path), "%s/downloaded/%s", current_username, filename);
            
            FILE* f = fopen(save_path, "wb");
            if (!f) {
                printf("ERROR: Cannot create file in downloaded folder\n");
                // Still need to read the data from socket to clear it
                char discard[4096];
                size_t remaining = file_size;
                while (remaining > 0) {
                    size_t to_read = remaining < sizeof(discard) ? remaining : sizeof(discard);
                    ssize_t m = read(sock, discard, to_read);
                    if (m <= 0) break;
                    remaining -= m;
                }
                // Read end marker
                read_line(sock, buf, sizeof(buf));
                continue;
            }
            
            // Read file content and save to file
            size_t total_received = 0;
            char file_buf[4096];
            
            while (total_received < file_size) {
                size_t to_read = file_size - total_received;
                if (to_read > sizeof(file_buf)) to_read = sizeof(file_buf);
                
                ssize_t m = read(sock, file_buf, to_read);
                if (m <= 0) break;
                
                fwrite(file_buf, 1, m, f);
                total_received += m;
            }
            
            fclose(f);
            printf("Downloaded %zu bytes to %s\n", total_received, save_path);
            fflush(stdout);
            
            // Read end marker line
            n = read_line(sock, buf, sizeof(buf));
            // The marker should be "---END OF FILE---\n", just consume it silently
            
        } else if (cmd_tok && strcmp(cmd_tok, "LIST") == 0) {
            // Send command
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read first response line
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) break;
            printf("Server: %s", buf);
            fflush(stdout);
            
            // Parse number of files
            int file_count = 0;
            if (sscanf(buf, "OK: %d files", &file_count) == 1 && file_count > 0) {
                for (int i = 0; i < file_count; ++i) {
                    n = read_line(sock, buf, sizeof(buf));
                    if (n <= 0) break;
                    printf("  - %s", buf);
                    fflush(stdout);
                }
            }
            
        } else if (cmd_tok && strcmp(cmd_tok, "QUIT") == 0) {
            // Send command
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read response
            n = read_line(sock, buf, sizeof(buf));
            if (n > 0) {
                printf("Server: %s", buf);
                fflush(stdout);
            }
            break;
            
        } else {
            // Normal command (DELETE, etc.)
            write(sock, buf, strlen(buf));
            write(sock, "\n", 1);
            
            // Read response
            n = read_line(sock, buf, sizeof(buf));
            if (n <= 0) break;
            printf("Server: %s", buf);
            fflush(stdout);
        }
    }
    
    close(sock);
    return 0;
}
