#!/usr/bin/env bash
set -euo pipefail

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "${script_dir}/../.." && pwd)
ldst="${repo_dir}/tcg/tcg-op-ldst.c"
matrix="${script_dir}/run-full-i128-memory-matrix.sh"
readiness="${script_dir}/check-full-i128-readiness.sh"
emscripten_cfg="${repo_dir}/configs/meson/emscripten.txt"
emscripten_gt4g_cfg="${repo_dir}/configs/meson/emscripten-memory64-gt4g.txt"

fail() {
    echo "[wasm64-full-i128-source-guards] $*" >&2
    exit 1
}

python3 - "$repo_dir" "$ldst" "$matrix" "$readiness" "$emscripten_cfg" "$emscripten_gt4g_cfg" <<'PY'
import pathlib
import re
import sys

repo = pathlib.Path(sys.argv[1])
ldst = pathlib.Path(sys.argv[2]).read_text()
matrix = pathlib.Path(sys.argv[3]).read_text()
readiness = pathlib.Path(sys.argv[4]).read_text()
emscripten_cfg = pathlib.Path(sys.argv[5]).read_text()
emscripten_gt4g_cfg = pathlib.Path(sys.argv[6]).read_text()
target_has = (repo / "tcg" / "wasm64" / "tcg-target-has.h").read_text()
getpc = (repo / "include" / "accel" / "tcg" / "getpc.h").read_text()

def fail(msg):
    print(f"[wasm64-full-i128-source-guards] {msg}", file=sys.stderr)
    raise SystemExit(1)

required_env = [
    'g_str_equal(env, "pair-safe")',
    'g_str_equal(env, "pair-safe-ld")',
    'g_str_equal(env, "pair-safe-st")',
    'g_str_equal(env, "helper")',
    'g_str_equal(env, "helper-ld")',
    'g_str_equal(env, "helper-st")',
]
for needle in required_env:
    if needle not in ldst:
        fail(f"missing explicit full gate mode: {needle}")

if "#define TCG_TARGET_HAS_qemu_ldst_i128 1" not in target_has:
    fail("wasm64 broad i128 target support must be enabled")

if "defined(CONFIG_TCG_INTERPRETER) || defined(__wasm64__)" not in getpc:
    fail("wasm64 helpers must use tci_tb_ptr GETPC fallback")

if 'g_str_equal(env, "all")' in ldst or 'g_str_equal(env, "1")' in ldst:
    fail("full gate must not accept broad all/1 modes")

full_func = re.search(
    r"static bool use_qemu_ldst_i128_full\(.*?\n\}(?=\n\nstatic void)",
    ldst,
    re.S,
)
if not full_func:
    fail("missing use_qemu_ldst_i128_full")
full_body = full_func.group(0)
for needle in [
    "WASM64_I128_FULL_PAIR_SAFE_LD",
    "return is_ld;",
    "WASM64_I128_FULL_PAIR_SAFE_ST",
    "return !is_ld;",
    "WASM64_I128_FULL_HELPER_LD",
    "return is_ld;",
    "WASM64_I128_FULL_HELPER_ST",
    "return !is_ld;",
    "WASM64_I128_FULL_HELPER",
    "return true;",
]:
    if needle not in full_body:
        fail(f"full gate missing helper/pair-safe branch: {needle}")
if "return use_two_i64_for_i128(mop);" in full_body:
    fail("full gate must not route non-pair-safe i128 through generic helper when enabled")

classifier = re.search(
    r"static bool use_two_i64_for_i128\(.*?\n\}(?=\n\ntypedef enum)",
    ldst,
    re.S,
)
if not classifier:
    fail("missing use_two_i64_for_i128")
classifier_body = classifier.group(0)
for atom in [
    "MO_ATOM_IFALIGN",
    "MO_ATOM_SUBALIGN",
    "MO_ATOM_WITHIN16",
    "MO_ATOM_WITHIN16_PAIR",
]:
    if atom not in classifier_body:
        fail(f"missing blocked atomicity class in classifier: {atom}")
if "QEMU_WASM64_I128_FORCE_ATOM" not in ldst:
    fail("full i128 forced atom probe gate is required")

if not re.search(r"if \(memop & MO_BSWAP\).*?make_memop_idx\(memop & ~MO_BSWAP", ldst, re.S):
    fail("load/store full gate must strip MO_BSWAP before qemu_ld2/qemu_st2")
if "tcg_gen_bswap64_i64(lo" not in ldst or "tcg_gen_bswap64_i64(hi" not in ldst:
    fail("full gate byte-swap path must bswap both lanes")

for needle in [
    "helper_ld16_mmu",
    "helper_st16_mmu",
    "gen_func_type_qemu_ld16",
    "gen_func_type_qemu_st16",
    "wasm64_qemu_ldst_i128_pair_safe",
    "INDEX_op_qemu_ld2",
    "INDEX_op_qemu_st2",
]:
    if needle not in (repo / "tcg" / "wasm64" /
                      "tcg-target.c.inc").read_text():
        fail(f"wasm64 target missing i128 helper fallback marker: {needle}")

target = (repo / "tcg" / "wasm64" / "tcg-target.c.inc").read_text()
for needle in [
    "tcg_wasm64_record_out_op(INDEX_op_qemu_ld2)",
    "tcg_wasm64_record_out_op(INDEX_op_qemu_st2)",
]:
    if needle not in target:
        fail(f"wasm64 target missing helper fallback op-stats marker: {needle}")

wasm64_c = (repo / "tcg" / "wasm64.c").read_text()
for needle in [
    "tci_qemu_ld16",
    "tci_qemu_st16",
    "case INDEX_op_qemu_ld2:",
    "case INDEX_op_qemu_st2:",
]:
    if needle not in wasm64_c:
        fail(f"wasm64 TCI missing i128 helper fallback marker: {needle}")

for entry in [
    "atom-ifalign",
    "atom-subalign",
    "atom-within16",
    "atom-within16-pair",
    "byteswap-load-store",
    "byteswap-s390x",
    "byteswap-ppc64",
    "mmio-fallback",
    "plugin-callbacks",
]:
    if entry not in matrix:
        fail(f"matrix missing inventory entry: {entry}")

if "ready: covered by byteswap-s390x and byteswap-ppc64 self-check entries" not in matrix:
    fail("matrix must mark byte-swap as covered by executable guest probes")
if "ready: s390x LPQ/STPQ parallel probe proves helper-routed IFALIGN" not in matrix:
    fail("matrix must mark atom-ifalign as covered by the parallel s390x probe")
if "QEMU_WASM64_INSTANTIATE_NUM=0" not in matrix:
    fail("parallel IFALIGN probe must force wasm TB instantiation")
if "ready: forced AArch64 parallel probe proves helper-routed SUBALIGN" not in matrix:
    fail("matrix must mark atom-subalign as covered by a forced parallel probe")
if "ready: forced AArch64 parallel probe proves helper-routed scalar WITHIN16" not in matrix:
    fail("matrix must mark atom-within16 as covered by a forced parallel probe")
for needle in ["QEMU_WASM64_I128_FORCE_ATOM=subalign",
               "QEMU_WASM64_I128_FORCE_ATOM=within16",
               "memop=0x864", "memop=0x464"]:
    if needle not in matrix:
        fail(f"matrix missing forced atom probe marker: {needle}")
if "check-full-i128-natural-atom-sources.sh" not in readiness:
    fail("readiness must execute the natural atom source audit")
if "QEMU_WASM64_I128_FORCE_ATOM_SERIAL=1" not in matrix:
    fail("matrix must have an explicit serial forced-atom helper fault probe")
if "ready: aarch64 initramfs serial forced-atom smoke proves helper page-crossing fault order" not in matrix:
    fail("matrix must mark helper page-crossing fault-order entries as executable")
if "ready: aarch64 baremetal PL011 probe proves helper-routed MMIO fallback" not in matrix:
    fail("matrix must mark mmio-fallback as executable")
for needle in ["QEMU_WASM64_TRACE_I128_MMIO=1",
               "[wasm64-i128-mmio] op=ld16",
               "[wasm64-i128-mmio] op=st16"]:
    if needle not in matrix:
        fail(f"matrix missing i128 MMIO trace marker: {needle}")
if "ready: source guard proves i128 plugin callback low/high value equivalence" not in matrix:
    fail("matrix must mark plugin-callbacks as source-validated")
if "check-full-i128-plugin-callbacks.sh" not in matrix:
    fail("matrix must execute the i128 plugin callback source guard")
if "ready: aarch64 -cpu max LSE2 probe proves helper-routed WITHIN16_PAIR" not in matrix:
    fail("matrix must mark atom-within16-pair as covered by the LSE2 probe")
if "memop=0x664" not in matrix:
    fail("matrix must require the parallel WITHIN16_PAIR memop marker")
if "QEMU_WASM64_TRACE_I128_PAIR_OPS_MAX" not in ldst:
    fail("limited i128 trace output is required for memop-specific smoke probes")
if "wasm64-aarch64-init: i128-asimd-q PASS" not in matrix:
    fail("matrix must require the aarch64 ASIMD Q guest marker")

for name, text in [
    ("emscripten.txt", emscripten_cfg),
    ("emscripten-memory64-gt4g.txt", emscripten_gt4g_cfg),
]:
    if "-sUSE_OFFSET_CONVERTER=1" in text:
        fail(f"{name} must not use removed Emscripten USE_OFFSET_CONVERTER")

initramfs = (repo / "contrib" / "wasm64-browser" /
             "mk-aarch64-initramfs.sh").read_text()
for needle in [
    "wasm64_asimd_q_probe",
    "i128-asimd-q PASS",
    "i128-helper-fault-order PASS",
    "wasm64_i128_helper_fault=1",
    "ldr q0, [x0]",
    "str q0, [x1]",
]:
    if needle not in initramfs:
        fail(f"aarch64 initramfs missing ASIMD Q probe marker: {needle}")

module_max = (repo / "contrib" / "wasm64-browser" /
              "module-aarch64-virt-baremetal-max-mt-smp2.js").read_text()
for needle in ["'-cpu', 'max'", "'-smp', '2'", "tcg,thread=multi"]:
    if needle not in module_max:
        fail(f"aarch64 parallel max module missing marker: {needle}")

module_s390x_ifalign = (repo / "contrib" / "wasm64-browser" /
                        "module-s390x-i128-ifalign-parallel-probe.js").read_text()
for needle in ["'-cpu', 'max'", "'-smp', '2'", "tcg,thread=multi"]:
    if needle not in module_s390x_ifalign:
        fail(f"s390x parallel IFALIGN module missing marker: {needle}")

module_helper_fault = (repo / "contrib" / "wasm64-browser" /
                       "module-aarch64-virt-initramfs-helper-fault.js").read_text()
if "wasm64_i128_helper_fault=1" not in module_helper_fault:
    fail("aarch64 helper fault module must pass the helper-fault cmdline marker")

probe_runner = (repo / "contrib" / "wasm64-browser" /
                "run-i128-softmmu-probe.sh").read_text()
if "--env KEY=VALUE" not in probe_runner:
    fail("softmmu probe runner must support extra env values")

probe_js = (repo / "contrib" / "wasm64-browser" / "probe.js").read_text()
for needle in ["combinedText", "logs.join", "opts.expectTexts.filter"]:
    if needle not in probe_js:
        fail(f"browser probe must validate expected text against terminal+console logs: {needle}")

plugin_guard = (repo / "contrib" / "wasm64-browser" /
                "check-full-i128-plugin-callbacks.sh").read_text()
for needle in ["plugin_mem_value_low", "plugin_mem_value_high",
               "QEMU_PLUGIN_MEM_VALUE_U128",
               "u128_lanes[0] = GUINT64_TO_LE(value.data.u128.low)",
               "u128_lanes[0] = GUINT64_TO_BE(value.data.u128.high)",
               "source-equivalence PASS"]:
    if needle not in plugin_guard:
        fail(f"plugin callback guard missing marker: {needle}")

plugin_meson = (repo / "contrib" / "plugins" / "meson.build").read_text()
plugin_atomic = (repo / "contrib" / "plugins" / "wasm64atomic.c").read_text()
module_atomic = (repo / "contrib" / "wasm64-browser" /
                 "module-x86_64-plugin-wasm64atomic.js").read_text()
plugin_iconv = (repo / "contrib" / "plugins" / "wasm64iconv.c").read_text()
module_iconv = (repo / "contrib" / "wasm64-browser" /
                "module-x86_64-plugin-wasm64iconv.js").read_text()
plugin_libc = (repo / "contrib" / "plugins" / "wasm64libc.c").read_text()
module_libc = (repo / "contrib" / "wasm64-browser" /
               "module-x86_64-plugin-wasm64libc.js").read_text()
plugin_misc = (repo / "contrib" / "plugins" / "wasm64misc.c").read_text()
module_misc = (repo / "contrib" / "wasm64-browser" /
               "module-x86_64-plugin-wasm64misc.js").read_text()
plugin_process = (repo / "contrib" / "plugins" / "wasm64process.c").read_text()
module_process = (repo / "contrib" / "wasm64-browser" /
                  "module-x86_64-plugin-wasm64process.js").read_text()
plugin_socket = (repo / "contrib" / "plugins" / "wasm64socket.c").read_text()
module_socket = (repo / "contrib" / "wasm64-browser" /
                 "module-x86_64-plugin-wasm64socket.js").read_text()
plugin_stdio = (repo / "contrib" / "plugins" / "wasm64stdio.c").read_text()
module_stdio = (repo / "contrib" / "wasm64-browser" /
                "module-x86_64-plugin-wasm64stdio.js").read_text()
plugin_exports = (repo / "scripts" / "qemu-plugin-emscripten-exports.py").read_text()
plugin_anchor = (repo / "plugins" / "emscripten-stdlib-anchor.c").read_text()
for needle in ["wasm64atomic.c", "wasm64iconv.c", "wasm64load.c", "wasm64probe.c",
               "wasm64u128mem.c", "wasm64libc.c", "wasm64misc.c",
               "wasm64process.c", "wasm64socket.c", "wasm64stdio.c",
               "hotblocks.c"]:
    if needle not in plugin_meson:
        fail(f"emscripten plugin allowlist missing marker: {needle}")
for needle in ["_Atomic uint64_t tb_trans_count",
               "atomic_fetch_add_explicit",
               "atomic_compare_exchange_strong_explicit",
               "[wasm64-plugin-atomic]"]:
    if needle not in plugin_atomic:
        fail(f"atomic plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64atomic.so", "-plugin",
               "file=/pack/libwasm64atomic.so"]:
    if needle not in module_atomic:
        fail(f"atomic plugin browser module missing marker: {needle}")
for needle in ['iconv_open("UTF-8", "UTF-8")',
               "iconv(cd, &inbuf, &inleft, &outbuf, &outleft)",
               "[wasm64-plugin-iconv]"]:
    if needle not in plugin_iconv:
        fail(f"iconv plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64iconv.so", "-plugin",
               "file=/pack/libwasm64iconv.so"]:
    if needle not in module_iconv:
        fail(f"iconv plugin browser module missing marker: {needle}")
for needle in ["setlocale(LC_ALL, \"C\")",
               "open(\"/tmp/wasm64-plugin-libc.txt\"",
               "payload[] = \"libc-fs-ok\\n\"",
               "write(fd, payload",
               "[wasm64-plugin-libc]"]:
    if needle not in plugin_libc:
        fail(f"libc plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64libc.so", "-plugin",
               "file=/pack/libwasm64libc.so"]:
    if needle not in module_libc:
        fail(f"libc plugin browser module missing marker: {needle}")
for needle in ["setenv(\"QEMU_WASM64_PLUGIN_MISC\"",
               "clock_gettime(CLOCK_MONOTONIC",
               "mkdir(\"/tmp/wasm64-plugin-misc\"",
               "opendir(\"/tmp/wasm64-plugin-misc\")",
               "readdir(dir)",
               "[wasm64-plugin-misc]"]:
    if needle not in plugin_misc:
        fail(f"misc libc plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64misc.so", "-plugin",
               "file=/pack/libwasm64misc.so"]:
    if needle not in module_misc:
        fail(f"misc libc plugin browser module missing marker: {needle}")
for needle in ["system(NULL)", "system(\"true\")",
               "system-command\", \"unsupported",
               "[wasm64-plugin-process]"]:
    if needle not in plugin_process:
        fail(f"process plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64process.so", "-plugin",
               "file=/pack/libwasm64process.so"]:
    if needle not in module_process:
        fail(f"process plugin browser module missing marker: {needle}")
for needle in ["socket(AF_UNIX, SOCK_STREAM, 0)",
               "connect(-1, (const struct sockaddr *)&addr, sizeof(addr))",
               "connect(fd, (const struct sockaddr *)&addr, sizeof(addr))",
               "[wasm64-plugin-socket]"]:
    if needle not in plugin_socket:
        fail(f"socket plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64socket.so", "-plugin",
               "file=/pack/libwasm64socket.so"]:
    if needle not in module_socket:
        fail(f"socket plugin browser module missing marker: {needle}")
for needle in ["fprintf(file, \"line:%d:%s\\n\"",
               "fputc('Z', file)",
               "fflush(file)",
               "fgetc(file)",
               "fread(readback",
               "[wasm64-plugin-stdio]"]:
    if needle not in plugin_stdio:
        fail(f"stdio plugin source missing marker: {needle}")
for needle in ["/pack/libwasm64stdio.so", "-plugin",
               "file=/pack/libwasm64stdio.so"]:
    if needle not in module_stdio:
        fail(f"stdio plugin browser module missing marker: {needle}")
for needle in ['"setlocale"', '"open"', '"read"', '"write"', '"close"',
               '"snprintf"', '"strcspn"', '"iconv_open"', '"iconv"',
               '"iconv_close"', '"setenv"', '"getenv"', '"clock_gettime"',
               '"time"', '"getcwd"', '"mkdir"', '"stat"', '"opendir"',
               '"readdir"', '"closedir"', '"unlink"', '"system"',
               '"fprintf"', '"fiprintf"', '"fputc"', '"fflush"', '"fgetc"',
               '"fread"', '"memcmp"', '"memset"', '"socket"', '"connect"']:
    if needle not in plugin_exports:
        fail(f"Emscripten plugin export list missing libc marker: {needle}")
for needle in ["anchor_setlocale", "anchor_open", "anchor_read",
               "anchor_write", "anchor_close", "anchor_fwrite",
               "anchor_iconv_open", "anchor_iconv", "anchor_iconv_close",
               "anchor_setenv", "anchor_getenv", "anchor_clock_gettime",
               "anchor_time", "anchor_getcwd", "anchor_mkdir",
               "anchor_stat", "anchor_opendir", "anchor_readdir",
               "anchor_closedir", "anchor_unlink", "anchor_system",
               "anchor_fprintf", "anchor_fiprintf", "anchor_fputc",
               "anchor_fflush", "anchor_fgetc", "anchor_fread",
               "anchor_memcmp", "anchor_memset", "anchor_socket",
               "anchor_connect"]:
    if needle not in plugin_anchor:
        fail(f"Emscripten stdlib anchor missing marker: {needle}")

baremetal = (repo / "contrib" / "wasm64-browser" /
             "mk-aarch64-baremetal.sh").read_text()
for needle in ["stp x12, x13", "ldp x14, x15", "0x09000018",
               "0x09000030", "ldxp x20, x21, [x19]",
               "stxp w22, x20, x21, [x19]"]:
    if needle not in baremetal:
        fail(f"aarch64 baremetal missing i128 pair lane/order marker: {needle}")

cputlb = (repo / "accel" / "tcg" / "cputlb.c").read_text()
for needle in ["QEMU_WASM64_TRACE_I128_MMIO", "wasm64_trace_i128_mmio(\"ld16\"",
               "wasm64_trace_i128_mmio(\"st16\""]:
    if needle not in cputlb:
        fail(f"cputlb missing i128 MMIO trace marker: {needle}")

s390x = (repo / "target" / "s390x" / "tcg" / "translate.c").read_text()
ppc = (repo / "target" / "ppc" / "translate.c").read_text()
if "tcg_gen_qemu_ld_i128(t, o->addr1, get_mem_index(s), MO_BE | MO_128)" not in s390x:
    fail("s390x LPQ probe must continue to lower as MO_BE | MO_128")
if "DEF_MEMOP(MO_128 | MO_ALIGN)" not in ppc:
    fail("ppc64 LQ probe must continue to lower as aligned MO_128")

print("[wasm64-full-i128-source-guards] PASS")
PY
