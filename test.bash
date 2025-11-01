#!/bin/bash

# Setup: create upload folders and test files for both users
mkdir -p user1/upload user2/upload
echo "Hello from user1" > user1/upload/testfile.txt
echo "Hello from user2" > user2/upload/testfile.txt
cp user1/upload/testfile.txt user1/upload/test.txt
cp user2/upload/testfile.txt user2/upload/test1.txt

# 1. Parallel uploads, downloads, deletes on the same file
for i in {1..20}; do
  printf "LOGIN user1 user12\nUPLOAD testfile.txt\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nUPLOAD testfile1.txt\nQUIT\n" | ./client &

  printf "LOGIN user1 user12\nDOWNLOAD testfile.txt\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nDOWNLOAD testfile1.txt\nQUIT\n" | ./client &

  printf "LOGIN user1 user12\nDELETE testfile.txt\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nDELETE testfile.txt\nQUIT\n" | ./client &

  # Simultaneous LIST
  printf "LOGIN user1 user12\nLIST\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nLIST\nQUIT\n" | ./client &

  # Upload and delete non-existent file
  printf "LOGIN user1 user12\nUPLOAD doesnotexist.txt\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nDELETE doesnotexist.txt\nQUIT\n" | ./client &

  # Download non-existent file
  printf "LOGIN user1 user12\nDOWNLOAD doesnotexist.txt\nQUIT\n" | ./client &
  printf "LOGIN user2 user12\nDOWNLOAD doesnotexist.txt\nQUIT\n" | ./client &

  # Wrong credentials
  printf "LOGIN user1 wrongpass\nLIST\nQUIT\n" | ./client &
  printf "LOGIN user2 wrongpass\nUPLOAD testfile1.txt\nQUIT\n" | ./client &
done
wait

# 2. Try LIST with no files (after deletes)
printf "LOGIN user1 user12\nLIST\nQUIT\n" | ./client
printf "LOGIN user2 user12\nLIST\nQUIT\n" | ./client

# 3. Try uploading a large file (if supported)
dd if=/dev/urandom of=user1/upload/largefile.bin bs=1M count=5 2>/dev/null
printf "LOGIN user1 user12\nUPLOAD largefile.bin\nQUIT\n" | ./client &
printf "LOGIN user1 user12\nDOWNLOAD largefile.bin\nQUIT\n" | ./client &
wait

# 4. Try concurrent signup (should fail if user exists)
for i in {1..5}; do
  printf "SIGNUP user1 user12\nQUIT\n" | ./client &
  printf "SIGNUP user2 user12\nQUIT\n" | ./client &
done
wait

echo "All concurrency and edge-case tests completed. Check server and client output and run under Helgrind for race/deadlock detection."