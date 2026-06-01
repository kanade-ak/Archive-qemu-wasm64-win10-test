/*
 * Browser wasm64 plugin libc/filesystem import probe.
 *
 * This side module deliberately exercises a small libc surface beyond the
 * plugin ABI: malloc/free, snprintf, setlocale, and POSIX filesystem calls.
 * The browser smoke verifies that these imports resolve against the QEMU
 * MAIN_MODULE and operate on Emscripten's packed filesystem.
 */

#include <fcntl.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-libc] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    int fd;
    char *buf;
    char readback[32] = { 0 };
    const char *locale;
    const char payload[] = "libc-fs-ok\n";

    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    locale = setlocale(LC_ALL, "C");
    if (!locale) {
        emit("setlocale", "fail");
        return 1;
    }

    buf = malloc(64);
    if (!buf) {
        emit("malloc", "fail");
        return 1;
    }
    snprintf(buf, 64, "locale=%s", locale);
    emit("malloc", buf);

    fd = open("/tmp/wasm64-plugin-libc.txt",
              O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (fd < 0) {
        free(buf);
        emit("open-write", "fail");
        return 1;
    }
    if (write(fd, payload, strlen(payload)) != (ssize_t)strlen(payload)) {
        close(fd);
        free(buf);
        emit("write", "fail");
        return 1;
    }
    close(fd);

    fd = open("/tmp/wasm64-plugin-libc.txt", O_RDONLY);
    if (fd < 0) {
        free(buf);
        emit("open-read", "fail");
        return 1;
    }
    if (read(fd, readback, sizeof(readback) - 1) <= 0) {
        close(fd);
        free(buf);
        emit("read", "fail");
        return 1;
    }
    close(fd);
    readback[strcspn(readback, "\n")] = 0;

    emit("filesystem", readback);
    free(buf);
    emit("install", "ok");
    return 0;
}
