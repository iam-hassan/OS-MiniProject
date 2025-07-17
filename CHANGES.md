# Phase 1 Implementation - Changes Summary

## Overview
Restructured the file storage server to meet Phase 1 requirements with proper folder structure and file-based user management.

## Major Changes

### 1. User Management (user.c/user.h)
**Before**: In-memory array of users
**After**: File-based storage with text files

**Changes**:
- Each user has their own folder: `<username>/`
- User credentials stored in `<username>/user.txt`
- Format: `username\npassword\nused_bytes\n`
- All operations protected by global mutex
- Atomic read-modify-write for quota updates

**Folder structure created per user**:
```
<username>/
  ├── user.txt        # Credentials and quota
  ├── upload/         # Files to upload
  └── downloaded/     # Downloaded files
```

### 2. File Operations (file_ops.c/file_ops.h)
**Before**: Files stored in `storage/<username>/`
**After**: Centralized storage in `storage/uploaded/`

**Changes**:
- All uploaded files go to `storage/uploaded/`
- Downloads read from `storage/uploaded/`
- Deletes remove from `storage/uploaded/`
- LIST shows all files in `storage/uploaded/`

**Server folder structure**:
```
storage/
  ├── uploaded/       # All user files
  └── downloaded/     # Staging (future use)
```

### 3. Server (server.c)
**Changes**:
- Removed user directory creation (handled by user.c)
- Updated DELETE to use new file path
- Proper producer/consumer pattern maintained
- Client threads parse commands, workers execute

### 4. Client (client.c)
**Complete rewrite** with new features:

**Upload Flow**:
1. User places file in `<username>/upload/`
2. Client reads file from upload folder
3. Client sends filename and size to server
4. Client streams file content
5. Server saves to `storage/uploaded/`

**Download Flow**:
1. Client requests file
2. Server reads from `storage/uploaded/`
3. Server sends file content
4. Client saves to `<username>/downloaded/`

**Features**:
- Automatic folder creation on signup/login
- File existence checking before upload
- Progress feedback
- Error handling

### 5. Task Structure (task.c/task.h)
**No changes** - Already implements proper worker-to-client communication with condition variables

### 6. Queue (queue.c/queue.h)
**No changes** - Already thread-safe with mutex and condition variables

### 7. Threadpool (threadpool.c/threadpool.h)
**No changes** - Already implements proper threadpool pattern

## Key Architecture Features

### Producer/Consumer Pattern
1. **Accept thread** → pushes to **Client Queue**
2. **Client threads** → dequeue, parse commands, push to **Task Queue**
3. **Worker threads** → dequeue tasks, execute, signal completion

### No Busy Waiting (Bonus)
- Client threads wait on condition variables in task structure
- Queue dequeue blocks on condition variables
- CPU efficient

### Thread Safety
- **Client Queue**: Mutex + condition variable
- **Task Queue**: Mutex + condition variable
- **User data**: Global mutex for file operations
- **Task state**: Per-task mutex

### Worker-to-Client Communication
**Method**: Per-task condition variables

**Workflow**:
```
Client Thread:
1. Create task with mutex/condvar
2. Enqueue to task queue
3. Lock task mutex
4. Wait on task condvar
5. Wake up when signaled
6. Read result, respond to client
7. Destroy task

Worker Thread:
1. Dequeue task
2. Execute operation
3. Lock task mutex
4. Set completed=true, populate result
5. Signal task condvar
6. Unlock task mutex
```

## File List

### Modified Files
- `src/user.c` - File-based storage
- `src/user.h` - No changes needed
- `src/file_ops.c` - New folder paths
- `src/file_ops.h` - No changes needed
- `src/server.c` - Updated paths, removed directory creation
- `src/client.c` - Complete rewrite for new protocol
- `Makefile` - Added task.c to build

### New Files
- `src/task.c` - Task management
- `src/task.h` - Task structure
- `README.md` - Updated documentation
- `PHASE1_REPORT.md` - Design report
- `test_phase1.sh` - Test script

### Unchanged Files
- `src/queue.c` - Thread-safe queue
- `src/queue.h` - Queue interface
- `src/threadpool.c` - Thread pool
- `src/threadpool.h` - Thread pool interface
- `src/utils.c` - Utilities
- `src/utils.h` - Utility interface

## Testing

### Build
```bash
make clean
make all
```

### Run Server
```bash
./server
```

### Run Client (Interactive)
```bash
./client
```

### Example Session
```
SIGNUP alice password123
LOGIN alice password123

# In another terminal:
echo "Test content" > alice/upload/test.txt

# Back in client:
UPLOAD test.txt
LIST
DOWNLOAD test.txt
DELETE test.txt
QUIT

# Verify:
cat alice/downloaded/test.txt
```

### Memory Check
```bash
valgrind --leak-check=full ./server
# Run client in another terminal
# Check for leaks
```

### Race Condition Check
```bash
make clean
CC=gcc CFLAGS="-fsanitize=thread -g" LDFLAGS="-fsanitize=thread" make server
./server
# Run client and check for warnings
```

## Phase 1 Requirements Checklist

✅ Main accept loop pushes to Client Queue
✅ Client threadpool performs signup/login and parses commands  
✅ Client threads do NOT execute heavy operations directly
✅ Global Task Queue and Worker threadpool implemented
✅ Four basic commands: UPLOAD, DOWNLOAD, DELETE, LIST
✅ User metadata with quota accounting (file-based)
✅ Thread-safe queues with synchronization
✅ Makefile and build instructions
✅ README with test instructions
✅ Design report explaining choices
✅ **BONUS**: No busy waiting (condition variables used)

## Known Limitations (Phase 1 Scope)
- Single client session per user (multi-session in Phase 2)
- No file locking/conflict resolution
- Basic error handling
- No encryption/encoding
- No priority system

## Next Steps for Phase 2
- Multi-client per user support
- File locking mechanism
- Conflict resolution (concurrent operations)
- Comprehensive testing
- Encoding/decoding (bonus)
- Priority system (bonus)
