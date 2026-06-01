/*
 * Browser wasm64 plugin-side atomic operation probe.
 *
 * This side module keeps the same small dependency surface as wasm64probe but
 * deliberately uses C11 atomics from plugin code. It validates that browser
 * side modules can execute their own atomic RMW/CAS operations and still
 * receive translated-block callbacks from QEMU.
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static _Atomic uint64_t tb_trans_count;
static _Atomic uint64_t tb_exec_count;
static _Atomic uint64_t cas_cell;
static bool saw_tb_trans;
static bool saw_tb_exec;

static char *append_str(char *p, const char *s)
{
    while (*s) {
        *p++ = *s++;
    }
    return p;
}

static char *append_dec64(char *p, uint64_t v)
{
    char tmp[21];
    int i = 0;

    if (v == 0) {
        *p++ = '0';
        return p;
    }

    while (v != 0) {
        tmp[i++] = '0' + v % 10;
        v /= 10;
    }
    while (i > 0) {
        *p++ = tmp[--i];
    }
    return p;
}

static void wasm64atomic_emit(const char *kind, uint64_t value)
{
    char out[96];
    char *p = out;

    p = append_str(p, "[wasm64-plugin-atomic] ");
    p = append_str(p, kind);
    p = append_str(p, " count=");
    p = append_dec64(p, value);
    *p++ = '\n';
    *p = 0;

    qemu_plugin_outs(out);
}

static void wasm64atomic_tb_exec(unsigned int vcpu_index, void *userdata)
{
    uint64_t value;
    uint64_t expected = 0;

    (void)vcpu_index;
    (void)userdata;

    value = atomic_fetch_add_explicit(&tb_exec_count, 1,
                                      memory_order_acq_rel) + 1;
    atomic_compare_exchange_strong_explicit(&cas_cell, &expected, value,
                                            memory_order_acq_rel,
                                            memory_order_acquire);
    if (!saw_tb_exec) {
        saw_tb_exec = true;
        wasm64atomic_emit("tb-exec", value);
    }
}

static void wasm64atomic_tb_trans(qemu_plugin_id_t id, struct qemu_plugin_tb *tb)
{
    uint64_t value;

    (void)id;

    value = atomic_fetch_add_explicit(&tb_trans_count, 1,
                                      memory_order_acq_rel) + 1;
    if (!saw_tb_trans) {
        saw_tb_trans = true;
        wasm64atomic_emit("tb-trans", value);
    }

    if (!saw_tb_exec) {
        qemu_plugin_register_vcpu_tb_exec_cb(tb, wasm64atomic_tb_exec,
                                             QEMU_PLUGIN_CB_NO_REGS, NULL);
    }
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    uint64_t expected = 0;

    (void)info;
    (void)argc;
    (void)argv;

    atomic_store_explicit(&tb_trans_count, 0, memory_order_release);
    atomic_store_explicit(&tb_exec_count, 0, memory_order_release);
    atomic_store_explicit(&cas_cell, 0, memory_order_release);
    atomic_compare_exchange_strong_explicit(&cas_cell, &expected, 1,
                                            memory_order_acq_rel,
                                            memory_order_acquire);

    wasm64atomic_emit("install", atomic_load_explicit(&cas_cell,
                                                      memory_order_acquire));
    qemu_plugin_register_vcpu_tb_trans_cb(id, wasm64atomic_tb_trans);
    return 0;
}
