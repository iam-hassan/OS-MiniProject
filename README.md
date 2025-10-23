# OS Mini Project — Concurrent File Server

![C](https://img.shields.io/badge/C-11-00599C?logo=c&logoColor=white)
![Threads](https://img.shields.io/badge/Concurrency-POSIX%20threads-4B8BBE)
![Sockets](https://img.shields.io/badge/Network-TCP%20sockets-0F766E)

A multi-threaded client/server file system written in C for an Operating Systems course. Clients sign up, log in, and upload, download, or delete files; the server handles many connections at once with a thread pool, per-user storage directories, and a striped lock manager.

## Features

- **Accounts:** `SIGNUP <username> <password>` and `LOGIN <username> <password>`
- **File operations:** `UPLOAD <filename> <size>`, `DOWNLOAD <filename>`, `DELETE <filename>`
- **Per-user directories** created under the server root (`user1/`, `user2/`, …)
- **Fixed-size worker pool** — 4 client threads and 4 worker threads (`CLIENT_THREADS`, `WORKER_THREADS`)
- **Task queue** between connection handling and file processing
- **Striped lock manager** (128 buckets) so operations on different users/files do not block each other
- **Clean shutdown** module that drains work and joins threads
- **Interactive client** for exploring files without memorising the protocol

## Architecture

```text
            TCP :8080
 clients ──────────────► server
                         ├─ accept loop
                         ├─ client handler threads (parse commands, reply)
                         ├─ task queue
                         ├─ worker thread pool (file ops)
                         ├─ lock manager (128 striped mutexes)
                         └─ per-user directories (upload/ and downloaded/)
```

Source modules:

| File | Responsibility |
| --- | --- |
| `src/server.c` | Socket setup, accept loop, command dispatch |
| `src/client.c` | Menu-driven client that speaks the text protocol |
| `src/threadpool.c` | Worker pool and job queue |
| `src/queue.c` | Bounded task queue primitives |
| `src/task.c` | Task payload construction and execution |
| `src/lock_manager.c` | Striped locking for concurrent file access |
| `src/file_ops.c` | Upload, download, delete implementations |
| `src/user.c` | Signup/login and user directory management |
| `src/shutdown.c` | Graceful shutdown coordination |
| `src/utils.c` | Shared helpers |

## Build

Requires `gcc` and `make` on Linux, WSL, or macOS.

```sh
make
```

This produces two binaries: `server` and `client`. Clean with `make clean`.

## Run

Open two terminals from the repository root.

**Terminal 1 — start the server:**

```sh
./server
# Server listening on port 8080...
```

**Terminal 2 — start a client:**

```sh
./client
```

Then use the menu, for example:

```text
SIGNUP hassan secret123
LOGIN hassan secret123
UPLOAD notes.txt
DOWNLOAD notes.txt
DELETE notes.txt
```

## Configuration

The defaults are compile-time constants at the top of `server.c` and `client.c`:

| Constant | Value |
| --- | --- |
| `PORT` | `8080` |
| `SERVER_IP` (client) | `127.0.0.1` |
| `CLIENT_THREADS` | `4` |
| `WORKER_THREADS` | `4` |
| `LOCK_BUCKETS` | `128` |
| `MAX_BUFFER` | `4096` |

## Project structure

```text
OS-MiniProject/
├── Makefile
├── src/          # server, client, and support modules
├── client/       # sample client files
├── server/       # server-side sample data
├── user1/        # example user directory with upload/ and downloaded/
└── user2/
```

## Notes

- Sample `user1`/`user2` folders are included so you can inspect the on-disk layout before creating accounts.
- Built with `-Wall -Wextra -std=c11 -pthread -g -D_XOPEN_SOURCE=700`.
