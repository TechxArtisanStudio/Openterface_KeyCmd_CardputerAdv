/* Minimal hand-written config for ESP32-S3 / Arduino (no OS sockets used:
   the app installs LIBSSH2_CALLBACK_SEND / LIBSSH2_CALLBACK_RECV). */
#ifndef LIBSSH2_CONFIG_H
#define LIBSSH2_CONFIG_H
#define HAVE_SNPRINTF 1
#define HAVE_GETTIMEOFDAY 1
#define HAVE_SYS_TIME_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_SYS_UIO_H 1
#include <stddef.h>
struct iovec { void *iov_base; size_t iov_len; };
#include <stddef.h>
struct iovec { void *iov_base; size_t iov_len; };
#define HAVE_STRTOLL 1
#endif
