/*
 * Browser wasm64 plugin misc libc/POSIX import probe.
 *
 * This side module covers common plugin imports that are broader than the
 * minimal callback ABI but still valid inside the browser Emscripten runtime:
 * environment, time, cwd, stat, and directory traversal.
 */

#include <dirent.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static bool streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-misc] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    const char payload[] = "misc-ok\n";
    const char *env;
    char cwd[128];
    struct timespec ts;
    struct stat st;
    DIR *dir;
    struct dirent *ent;
    bool found = false;
    int fd;

    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    if (setenv("QEMU_WASM64_PLUGIN_MISC", "env-ok", 1) != 0) {
        emit("setenv", "fail");
        return 1;
    }
    env = getenv("QEMU_WASM64_PLUGIN_MISC");
    if (!env || !streq(env, "env-ok")) {
        emit("getenv", "fail");
        return 1;
    }
    emit("env", "ok");

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0 || time(NULL) == (time_t)-1) {
        emit("time", "fail");
        return 1;
    }
    emit("time", "ok");

    if (!getcwd(cwd, sizeof(cwd))) {
        emit("getcwd", "fail");
        return 1;
    }

    if (mkdir("/tmp/wasm64-plugin-misc", 0700) != 0) {
        emit("mkdir", "fail");
        return 1;
    }
    fd = open("/tmp/wasm64-plugin-misc/probe.txt",
              O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (fd < 0) {
        emit("open", "fail");
        return 1;
    }
    if (write(fd, payload, sizeof(payload) - 1) != (ssize_t)(sizeof(payload) - 1)) {
        close(fd);
        emit("write", "fail");
        return 1;
    }
    close(fd);

    if (stat("/tmp/wasm64-plugin-misc/probe.txt", &st) != 0 ||
        st.st_size != (off_t)(sizeof(payload) - 1)) {
        emit("stat", "fail");
        return 1;
    }
    emit("stat", "ok");

    dir = opendir("/tmp/wasm64-plugin-misc");
    if (!dir) {
        emit("opendir", "fail");
        return 1;
    }
    while ((ent = readdir(dir)) != NULL) {
        if (streq(ent->d_name, "probe.txt")) {
            found = true;
            break;
        }
    }
    closedir(dir);
    if (!found) {
        emit("readdir", "fail");
        return 1;
    }

    if (unlink("/tmp/wasm64-plugin-misc/probe.txt") != 0) {
        emit("unlink", "fail");
        return 1;
    }
    emit("dirent", "ok");
    emit("install", "ok");
    return 0;
}
