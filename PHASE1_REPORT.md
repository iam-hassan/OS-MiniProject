# Phase 1 Design Report

## Project: Multi-Threaded File Storage Server

### 1. Threadpool Design

**Client Threadpool (4 threads)**
- **Purpose**: Handle client connections, authentication, and command parsing
- **Responsibilities**:
  - Dequeue socket descriptors from Client Queue
  - Perform user authentication (SIGNUP/LOGIN)
  - Parse textual commands (UPLOAD, DOWNLOAD, DELETE, LIST)
  - Create task structures for file operations
  - Submit tasks to Task Queue
  - Wait for task completion and send results to client
- **Key Decision**: Client threads do NOT perform heavy I/O operations directly

**Worker Threadpool (4 threads)**
- **Purpose**: Execute file operations and heavy I/O tasks
- **Responsibilities**:
  - Dequeue tasks from Task Queue
  - Perform file I/O (read, write, delete)
  - Check and update user quotas
  - Signal task completion to waiting client threads
- **Key Decision**: All file operations and quota management centralized in workers

### 2. Queue Synchronization

**Implementation**: Both queues use identical thread-safe design with:
- **Mutex**: Protects queue data structure (head, tail, size)
- **Condition Variable**: Efficient blocking/waking mechanism
- **FIFO Ordering**: Tasks processed in order of arrival

**Synchronization Strategy**:
```
enqueue():
  - Lock mutex
  - Add item to tail
  - Signal condition variable (wake one waiting thread)
  - Unlock mutex

dequeue():
  - Lock mutex
  - While queue is empty: wait on condition variable
  - Remove item from head
  - Unlock mutex
  - Return item
```

**Benefits**:
- No busy waiting (threads block on condition variables)
- Thread-safe concurrent access
- Minimal lock contention (short critical sections)

### 3. Worker-to-Client Communication Mechanism

**Chosen Approach**: Per-Task Condition Variables

**Design**:
Each task structure contains:
- `pthread_mutex_t mutex` - Protects task state
- `pthread_cond_t cond` - Signals completion
- `bool completed` - Completion flag
- `bool success` - Operation result
- `char error_msg[256]` - Error details
- Result data (file content, file list, etc.)

**Workflow**:
1. Client thread creates task with mutex and condition variable
2. Client enqueues task to Task Queue
3. Client locks task mutex and waits on condition variable
4. Worker dequeues task
5. Worker locks task mutex, performs operation, updates state
6. Worker sets `completed=true` and signals condition variable
7. Client thread wakes up, reads result, sends response to client
8. Client thread destroys task

**Justification**:

*Advantages*:
- **Low Latency**: Client threads wake immediately when their task completes
- **No Result Mismatch**: Direct 1:1 mapping between task and waiting thread
- **Simple & Correct**: Clear ownership and synchronization boundaries
- **Resource Efficient**: No additional queues or threads needed
- **Fair**: Tasks processed in FIFO order from queue

*Alternatives Considered*:
1. **Response Queue**: Worker pushes results to response queue, client polls
   - Rejected: Higher latency, more complex matching logic
   
2. **Callback Functions**: Worker calls function pointer with result
   - Rejected: More complex synchronization, harder to debug
   
3. **Thread-per-Task**: Spawn worker thread for each task
   - Rejected: Poor scalability, resource overhead

**Concurrency Safety**:
- User data protected by global mutex (file-based storage with atomic updates)
- Queue operations fully synchronized
- Task state protected by per-task mutex
- No shared mutable state between tasks

### 4. File and User Management

**User Storage**: Text file-based (`<username>/user.txt`)
- Format: `username\npassword\nused_bytes\n`
- Protected by global user_mutex for atomic read-modify-write

**File Storage Structure**:
```
Client side:
  <username>/
    user.txt
    upload/ (files to upload)
    downloaded/ (downloaded files)

Server side:
  storage/
    uploaded/ (all uploaded files)
    downloaded/ (staging for downloads)
```

**Quota Management**:
- Checked BEFORE upload (prevents quota violation)
- Updated atomically with file creation/deletion
- Rolled back on operation failure
- Thread-safe with mutex protection

### 5. Memory Safety

**Strategies**:
- All malloc() calls paired with free() in task_destroy()
- File descriptors closed after use
- Thread resources cleaned up in threadpool_destroy()
- No static buffers shared between threads (stack-allocated per-thread)

**Validation**:
- Valgrind for leak detection
- ThreadSanitizer for race conditions
- Careful resource ownership tracking

### 6. Phase 1 Achievements

✓ Producer/consumer architecture with accept loop → client queue  
✓ Client threadpool for authentication and command parsing  
✓ Task queue and worker threadpool for file operations  
✓ All four file operations (UPLOAD, DOWNLOAD, DELETE, LIST)  
✓ Thread-safe queues with mutexes and condition variables  
✓ File-based user storage with quota accounting  
✓ No busy waiting (bonus achievement)  
✓ Clean separation: client threads parse, workers execute  

**Current Scope**: Single client session per user (Phase 2 will handle concurrent sessions per user)
