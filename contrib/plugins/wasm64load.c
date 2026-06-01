/*
 * Minimal Emscripten side-module plugin used by the wasm64 browser smoke.
 *
 * Keep this independent from GLib, stdio, and main-module callbacks so it
 * validates QEMU's browser plugin loader path without also exercising wasm64
 * function-pointer calls across the dynamic-link boundary.
 */

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    return 0;
}
