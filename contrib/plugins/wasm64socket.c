/*
 * Browser wasm64 plugin socket import boundary probe.
 *
 * lockstep uses AF_UNIX socket/connect.  Browser builds should resolve those
 * side-module imports, but actual socket communication is expected to be
 * unsupported in the browser runtime.
 */

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static void emit(const char *kind, const char *detail)
{
    char out[160];

    snprintf(out, sizeof(out), "[wasm64-plugin-socket] %s %s\n", kind, detail);
    qemu_plugin_outs(out);
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           const qemu_info_t *info,
                                           int argc, char **argv)
{
    struct sockaddr_un addr;
    int fd;
    int ret;

    (void)id;
    (void)info;
    (void)argc;
    (void)argv;

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/wasm64-lockstep.sock");

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        ret = connect(-1, (const struct sockaddr *)&addr, sizeof(addr));
        emit("socket", "unsupported");
        emit("connect", ret < 0 ? "bad-fd" : "unexpected-ok");
        emit("install", "ok");
        return 0;
    }

    ret = connect(fd, (const struct sockaddr *)&addr, sizeof(addr));
    close(fd);
    emit("socket", "opened");
    emit("connect", ret < 0 ? "unsupported" : "unexpected-ok");
    emit("install", ret < 0 ? "ok" : "unexpected-ok");

    return ret < 0 ? 0 : 1;
}
