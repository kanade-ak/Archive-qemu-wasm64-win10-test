/*
 * Browser wasm64 plugin iconv import probe.
 *
 * This side module validates that reviewed iconv libc entry points resolve
 * from the QEMU MAIN_MODULE and operate from browser plugin code.
 */

#include <iconv.h>
#include <stdio.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-iconv] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    iconv_t cd;
    char input[] = "iconv-ok";
    char output[32] = { 0 };
    char *inbuf = input;
    char *outbuf = output;
    size_t inleft = sizeof(input) - 1;
    size_t outleft = sizeof(output) - 1;
    size_t ret;

    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    cd = iconv_open("UTF-8", "UTF-8");
    if (cd == (iconv_t)-1) {
        emit("iconv-open", "fail");
        return 1;
    }

    ret = iconv(cd, &inbuf, &inleft, &outbuf, &outleft);
    if (ret == (size_t)-1 || inleft != 0) {
        iconv_close(cd);
        emit("iconv", "fail");
        return 1;
    }
    iconv_close(cd);

    emit("converted", output);
    emit("install", "ok");
    return 0;
}
