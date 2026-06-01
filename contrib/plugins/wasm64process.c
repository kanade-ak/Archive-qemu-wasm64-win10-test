/*
 * Browser wasm64 plugin process-spawn boundary probe.
 *
 * Browser Emscripten builds cannot spawn host processes.  This side module
 * validates that the libc system() entry point resolves from the QEMU
 * MAIN_MODULE and reports the browser unsupported boundary without aborting
 * QEMU or the plugin loader.
 */

#include <stdio.h>
#include <stdlib.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-process] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    int ret;

    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    ret = system(NULL);
    if (ret != 0) {
        emit("system-null", "unexpected-shell");
        return 1;
    }
    emit("system-null", "no-shell");

    ret = system("true");
    if (ret != -1) {
        emit("system-command", "unexpected-success");
        return 1;
    }

    emit("system-command", "unsupported");
    emit("install", "ok");
    return 0;
}
