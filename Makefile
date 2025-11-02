CC=gcc
CFLAGS=-Wall -Wextra -std=c11 -pthread -g -D_XOPEN_SOURCE=700
LDFLAGS=-pthread

all: server client

server: src/server.c src/queue.c src/threadpool.c src/user.c src/file_ops.c src/utils.c src/task.c src/lock_manager.c src/shutdown.c
	$(CC) $(CFLAGS) -o server src/server.c src/queue.c src/threadpool.c src/user.c src/file_ops.c src/utils.c src/task.c src/lock_manager.c src/shutdown.c $(LDFLAGS)

client: src/client.c
	$(CC) $(CFLAGS) -o client src/client.c $(LDFLAGS)

clean:
	rm -f server client src/*.o

test-single: server client
	@echo "Run ./server in one terminal, ./client in another."
