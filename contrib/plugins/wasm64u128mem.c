/*
 * Browser wasm64 U128 plugin memory callback probe.
 *
 * Keep this side module independent from GLib, stdio, allocation, and
 * plugin-side atomics.  It validates that browser-loaded plugins can receive
 * real i128 memory callbacks and read QEMU_PLUGIN_MEM_VALUE_U128 high/low
 * lanes through qemu_plugin_mem_get_value().
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static bool saw_tb_trans;
static bool saw_load_u128;
static bool saw_store_u128;

static char *append_str(char *p, const char *s)
{
    while (*s) {
        *p++ = *s++;
    }
    return p;
}

static char *append_hex64(char *p, uint64_t v)
{
    static const char hex[] = "0123456789abcdef";
    int i;

    for (i = 15; i >= 0; i--) {
        *p++ = hex[(v >> (i * 4)) & 0xf];
    }
    return p;
}

static void wasm64u128mem_emit(const char *kind, qemu_plugin_meminfo_t meminfo,
                               qemu_plugin_mem_value value)
{
    char out[160];
    char *p = out;

    p = append_str(p, "[wasm64-plugin-u128mem] ");
    p = append_str(p, kind);
    p = append_str(p, "-u128 high=0x");
    p = append_hex64(p, value.data.u128.high);
    p = append_str(p, " low=0x");
    p = append_hex64(p, value.data.u128.low);
    p = append_str(p, " be=");
    *p++ = qemu_plugin_mem_is_big_endian(meminfo) ? '1' : '0';
    *p++ = '\n';
    *p = 0;

    qemu_plugin_outs(out);
}

static void wasm64u128mem_mem(unsigned int vcpu_index,
                              qemu_plugin_meminfo_t meminfo,
                              uint64_t vaddr, void *userdata)
{
    qemu_plugin_mem_value value;
    bool is_store;

    (void)vcpu_index;
    (void)vaddr;
    (void)userdata;

    if (qemu_plugin_mem_size_shift(meminfo) != 4) {
        return;
    }

    value = qemu_plugin_mem_get_value(meminfo);
    if (value.type != QEMU_PLUGIN_MEM_VALUE_U128) {
        return;
    }

    is_store = qemu_plugin_mem_is_store(meminfo);
    if (is_store && !saw_store_u128) {
        saw_store_u128 = true;
        wasm64u128mem_emit("store", meminfo, value);
    } else if (!is_store && !saw_load_u128) {
        saw_load_u128 = true;
        wasm64u128mem_emit("load", meminfo, value);
    }
}

static void wasm64u128mem_tb_trans(qemu_plugin_id_t id,
                                   struct qemu_plugin_tb *tb)
{
    size_t n = qemu_plugin_tb_n_insns(tb);
    size_t i;

    (void)id;

    if (!saw_tb_trans) {
        saw_tb_trans = true;
        qemu_plugin_outs("[wasm64-plugin-u128mem] tb-trans\n");
    }

    if (saw_load_u128 && saw_store_u128) {
        return;
    }

    for (i = 0; i < n; i++) {
        struct qemu_plugin_insn *insn = qemu_plugin_tb_get_insn(tb, i);

        qemu_plugin_register_vcpu_mem_cb(insn, wasm64u128mem_mem,
                                         QEMU_PLUGIN_CB_NO_REGS,
                                         QEMU_PLUGIN_MEM_RW, NULL);
    }
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    (void)info;
    (void)argc;
    (void)argv;

    qemu_plugin_outs("[wasm64-plugin-u128mem] install\n");
    qemu_plugin_register_vcpu_tb_trans_cb(id, wasm64u128mem_tb_trans);
    return 0;
}
