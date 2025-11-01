CC=gcc
CFLAGS=-Wall -Wextra -std=c11 -pthread
LDFLAGS=-pthread

all: server client

server: src/server.c src/queue.c src/threadpool.c src/user.c src/file_ops.c src/utils.c src/task.c
	$(CC) $(CFLAGS) -o server src/server.c src/queue.c src/threadpool.c src/user.c src/file_ops.c src/utils.c src/task.c $(LDFLAGS)

client: src/client.c
	$(CC) $(CFLAGS) -o client src/client.c $(LDFLAGS)

clean:
	rm -f server client src/*.o

test-single: server client
	@echo "Run ./server in one terminal, ./client in another."
