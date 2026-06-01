/*
 * Browser wasm64 plugin ABI probe.
 *
 * This plugin intentionally avoids GLib, stdio, allocation, and plugin-side
 * atomics.  It validates the dynamic-link path that matters for browser QEMU:
 * the side module calls exported QEMU plugin APIs and QEMU later calls back
 * into side-module functions from vCPU translation and execution paths.
 */

#include <stdbool.h>
#include <stdint.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static bool saw_tb_trans;
static bool saw_tb_exec;

static void wasm64probe_out(const char *s)
{
    qemu_plugin_outs(s);
}

static void wasm64probe_tb_exec(unsigned int vcpu_index, void *userdata)
{
    (void)vcpu_index;
    (void)userdata;

    if (!saw_tb_exec) {
        saw_tb_exec = true;
        wasm64probe_out("[wasm64-plugin-probe] tb-exec\n");
    }
}

static void wasm64probe_tb_trans(qemu_plugin_id_t id, struct qemu_plugin_tb *tb)
{
    (void)id;

    if (!saw_tb_trans) {
        saw_tb_trans = true;
        wasm64probe_out("[wasm64-plugin-probe] tb-trans\n");
    }

    if (!saw_tb_exec) {
        qemu_plugin_register_vcpu_tb_exec_cb(tb, wasm64probe_tb_exec,
                                             QEMU_PLUGIN_CB_NO_REGS, NULL);
    }
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    (void)info;
    (void)argc;
    (void)argv;

    wasm64probe_out("[wasm64-plugin-probe] install\n");
    qemu_plugin_register_vcpu_tb_trans_cb(id, wasm64probe_tb_trans);
    return 0;
}
