//
// Created by dantas on 17/07/21.
//
#include "posix_file_system.h"
#include <cstdarg>
#include <cstring>
#include <fcntl.h>
#include <iostream>

int open(const char *path, int flags, ...) {
  if (flags & O_CREAT) {
    va_list args;

    va_start(args, flags);
    mode_t mode = va_arg(args, int);
    va_end(args);

    return monarch.open(path, flags, mode);
  } else {
    return monarch.open(path, flags);
  }
}

int open64(const char *path, int flags, ...) {
  if (flags & O_CREAT) {
    va_list args;

    va_start(args, flags);
    mode_t mode = va_arg(args, int);
    va_end(args);

    return monarch.open64(path, flags, mode);
  } else {
    return monarch.open64(path, flags);
  }
}

/*int openat(int dirfd, const char *path, int flags, ...) {
  if (flags & O_CREAT) {
    va_list args;

    va_start(args, flags);
    mode_t mode = va_arg(args, int);
    va_end(args);

    return monarch.openat(dirfd, path, flags, mode);
  } else {
    return monarch.openat(dirfd, path, flags);
  }
}*/

/*int creat(const char *path, mode_t mode) {
  return monarch.open(path, O_CREAT|O_WRONLY|O_TRUNC, mode);
}*/

int fclose(FILE *stream) {
  return monarch.fclose(stream);
}

FILE *fopen(const char *path, const char *mode) {
  return monarch.fopen(path, mode);
}

FILE *fdopen(int fd, const char *mode) {
  return monarch.fdopen(fd, mode);
}

FILE *freopen(const char *path, const char * mode, FILE *stream) {
  return monarch.freopen(path, mode, stream);
}

size_t fread(void *ptr, size_t size, size_t n, FILE *stream) {
  return monarch.fread(ptr, size, n, stream);
}

/*size_t fwrite(const void *ptr, size_t size, size_t n, FILE *stream) {
  return monarch.fwrite(ptr, size, n, stream);
}*/

ssize_t read(int fd, void *buf, size_t count) {
  return monarch.read(fd, buf, count);
}

// pread call. (...)
ssize_t pread(int fd, void *buf, size_t size, off_t offset) {
  return monarch.pread(fd, buf, size, offset);
}

// pread64 call. (...)
ssize_t pread64(int fd, void *buf, size_t size, off_t offset) {
  return monarch.pread64(fd, buf, size, offset);
}

// close call. (...)
int close(int fd) { return monarch.close(fd); }

void *mmap(void *addr, size_t length, int prot, int flags, int fd,
           off_t offset) {
  return monarch.mmap(addr, length, prot, flags, fd, offset);
}

/*
int munmap(void *addr, size_t length)
{
    return monarch.munmap(addr, length);
}


int mprotect(void *addr, size_t len, int prot)
{
    return monarch.mprotect(addr, len, prot);
}
*/
