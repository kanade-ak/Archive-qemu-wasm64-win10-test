#!/usr/bin/env python3
#
# Build the Emscripten MAIN_MODULE=2 export list needed by browser plugins.
#
# SPDX-License-Identifier: GPL-2.0-or-later

import re
import sys


WASM64_BROWSER_PLUGIN_EXTRA_EXPORTS = [
    "emscripten_builtin_memalign",
    "close",
    "closedir",
    "clock_gettime",
    "g_ascii_strtoull",
    "g_hash_table_destroy",
    "g_hash_table_foreach",
    "g_hash_table_get_values",
    "g_hash_table_insert",
    "g_hash_table_lookup",
    "g_hash_table_new",
    "g_hash_table_size",
    "g_list_free",
    "g_list_sort_with_data",
    "g_malloc0",
    "g_mutex_lock",
    "g_mutex_unlock",
    "g_strcmp0",
    "g_string_append_printf",
    "g_string_free",
    "g_string_new",
    "g_strfreev",
    "g_strsplit",
    "iconv",
    "iconv_close",
    "iconv_open",
    "getcwd",
    "getenv",
    "mkdir",
    "memcmp",
    "memset",
    "opendir",
    "pthread_self",
    "open",
    "read",
    "readdir",
    "fclose",
    "fflush",
    "fgetc",
    "fgets",
    "fopen",
    "fiprintf",
    "fprintf",
    "fputs",
    "fputc",
    "fread",
    "fwrite",
    "setlocale",
    "setenv",
    "snprintf",
    "socket",
    "stat",
    "strcspn",
    "system",
    "time",
    "unlink",
    "write",
    "connect",
]


def main() -> None:
    syms = ["_main", "_malloc", "_free"]

    with open(sys.argv[1], encoding="utf-8") as file:
        for line in file:
            match = re.match(r"\s*(qemu_\w+)\s*;", line)
            if match:
                syms.append("_" + match.group(1))

    syms.extend("_" + sym for sym in WASM64_BROWSER_PLUGIN_EXTRA_EXPORTS)
    print("[" + ",".join(repr(sym) for sym in dict.fromkeys(syms)) + "]")


if __name__ == "__main__":
    main()
