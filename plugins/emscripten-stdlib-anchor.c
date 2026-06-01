/*
 * Keep the libc entry points used by browser SIDE_MODULE plugins linked into
 * the Emscripten MAIN_MODULE=2 QEMU binary.
 */

#include <dirent.h>
#include <fcntl.h>
#include <iconv.h>
#include <locale.h>
#include <sys/socket.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern int fiprintf(FILE *, const char *, ...);

static int (*volatile anchor_close)(int) __attribute__((used)) = close;
static int (*volatile anchor_closedir)(DIR *) __attribute__((used)) = closedir;
static int (*volatile anchor_clock_gettime)(clockid_t, struct timespec *)
    __attribute__((used)) = clock_gettime;
static int (*volatile anchor_connect)(int, const struct sockaddr *, socklen_t)
    __attribute__((used)) = connect;
static char *(*volatile anchor_fgets)(char *, int, FILE *) __attribute__((used)) = fgets;
static int (*volatile anchor_fclose)(FILE *) __attribute__((used)) = fclose;
static int (*volatile anchor_fflush)(FILE *) __attribute__((used)) = fflush;
static int (*volatile anchor_fgetc)(FILE *) __attribute__((used)) = fgetc;
static FILE *(*volatile anchor_fopen)(const char *, const char *) __attribute__((used)) = fopen;
static int (*volatile anchor_fiprintf)(FILE *, const char *, ...)
    __attribute__((used)) = fiprintf;
static int (*volatile anchor_fprintf)(FILE *, const char *, ...)
    __attribute__((used)) = fprintf;
static int (*volatile anchor_fputs)(const char *, FILE *) __attribute__((used)) = fputs;
static int (*volatile anchor_fputc)(int, FILE *) __attribute__((used)) = fputc;
static size_t (*volatile anchor_fread)(void *, size_t, size_t, FILE *)
    __attribute__((used)) = fread;
static size_t (*volatile anchor_fwrite)(const void *, size_t, size_t, FILE *)
    __attribute__((used)) = fwrite;
static void (*volatile anchor_free)(void *) __attribute__((used)) = free;
static size_t (*volatile anchor_iconv)(iconv_t, char **, size_t *, char **,
                                       size_t *) __attribute__((used)) = iconv;
static int (*volatile anchor_iconv_close)(iconv_t) __attribute__((used)) =
    iconv_close;
static iconv_t (*volatile anchor_iconv_open)(const char *, const char *)
    __attribute__((used)) = iconv_open;
static char *(*volatile anchor_getcwd)(char *, size_t) __attribute__((used)) =
    getcwd;
static char *(*volatile anchor_getenv)(const char *) __attribute__((used)) =
    getenv;
static int (*volatile anchor_mkdir)(const char *, mode_t) __attribute__((used)) =
    mkdir;
static DIR *(*volatile anchor_opendir)(const char *) __attribute__((used)) =
    opendir;
static int (*volatile anchor_memcmp)(const void *, const void *, size_t)
    __attribute__((used)) = memcmp;
static void *(*volatile anchor_memset)(void *, int, size_t)
    __attribute__((used)) = memset;
static void *(*volatile anchor_malloc)(size_t) __attribute__((used)) = malloc;
static int (*volatile anchor_open)(const char *, int, ...) __attribute__((used)) = open;
static ssize_t (*volatile anchor_read)(int, void *, size_t) __attribute__((used)) = read;
static struct dirent *(*volatile anchor_readdir)(DIR *) __attribute__((used)) =
    readdir;
static char *(*volatile anchor_setlocale)(int, const char *) __attribute__((used)) =
    setlocale;
static int (*volatile anchor_setenv)(const char *, const char *, int)
    __attribute__((used)) = setenv;
static int (*volatile anchor_snprintf)(char *, size_t, const char *, ...)
    __attribute__((used)) = snprintf;
static int (*volatile anchor_socket)(int, int, int) __attribute__((used)) =
    socket;
static int (*volatile anchor_stat)(const char *, struct stat *)
    __attribute__((used)) = stat;
static size_t (*volatile anchor_strcspn)(const char *, const char *)
    __attribute__((used)) = strcspn;
static int (*volatile anchor_system)(const char *) __attribute__((used)) = system;
static time_t (*volatile anchor_time)(time_t *) __attribute__((used)) = time;
static int (*volatile anchor_unlink)(const char *) __attribute__((used)) = unlink;
static ssize_t (*volatile anchor_write)(int, const void *, size_t)
    __attribute__((used)) = write;
