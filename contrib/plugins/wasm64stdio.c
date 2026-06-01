/*
 * Browser wasm64 plugin stdio import probe.
 *
 * This side module validates FILE based output paths used by contrib plugins
 * such as bbv, drcov, and uftrace.  It intentionally covers formatted text,
 * character I/O, flushing, and binary read/write through the browser packed
 * filesystem.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-stdio] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

static int check_text_stdio(void)
{
    FILE *file;
    char line[64];
    int ch;

    file = fopen("/tmp/wasm64-plugin-stdio.txt", "w");
    if (!file) {
        emit("fopen-write", "fail");
        return 1;
    }
    if (fprintf(file, "line:%d:%s\n", 42, "stdio") < 0) {
        fclose(file);
        emit("fprintf", "fail");
        return 1;
    }
    if (fputc('Z', file) == EOF || fputc('\n', file) == EOF) {
        fclose(file);
        emit("fputc", "fail");
        return 1;
    }
    if (fflush(file) != 0) {
        fclose(file);
        emit("fflush", "fail");
        return 1;
    }
    fclose(file);

    file = fopen("/tmp/wasm64-plugin-stdio.txt", "r");
    if (!file) {
        emit("fopen-read", "fail");
        return 1;
    }
    if (!fgets(line, sizeof(line), file)) {
        fclose(file);
        emit("fgets", "fail");
        return 1;
    }
    line[strcspn(line, "\n")] = 0;
    if (strcmp(line, "line:42:stdio") != 0) {
        fclose(file);
        emit("fgets", line);
        return 1;
    }
    ch = fgetc(file);
    fclose(file);
    if (ch != 'Z') {
        emit("fgetc", "fail");
        return 1;
    }

    emit("text", "line:42:stdio");
    emit("fgetc", "ok");
    return 0;
}

static int check_binary_stdio(void)
{
    static const uint8_t payload[] = { 0x51, 0x45, 0x4d, 0x55 };
    uint8_t readback[sizeof(payload)] = { 0 };
    FILE *file;

    file = fopen("/tmp/wasm64-plugin-stdio.bin", "wb");
    if (!file) {
        emit("fopen-bin-write", "fail");
        return 1;
    }
    if (fwrite(payload, 1, sizeof(payload), file) != sizeof(payload)) {
        fclose(file);
        emit("fwrite", "fail");
        return 1;
    }
    fclose(file);

    file = fopen("/tmp/wasm64-plugin-stdio.bin", "rb");
    if (!file) {
        emit("fopen-bin-read", "fail");
        return 1;
    }
    if (fread(readback, 1, sizeof(readback), file) != sizeof(readback)) {
        fclose(file);
        emit("fread", "fail");
        return 1;
    }
    fclose(file);
    if (memcmp(payload, readback, sizeof(payload)) != 0) {
        emit("fread", "mismatch");
        return 1;
    }

    emit("binary", "QEMU");
    return 0;
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    if (check_text_stdio() || check_binary_stdio()) {
        return 1;
    }

    emit("install", "ok");
    return 0;
}
