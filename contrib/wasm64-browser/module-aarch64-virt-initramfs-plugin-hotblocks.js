Module.locateFile = ((oldLocateFile) => (path, prefix) => {
    if (path === '/pack/libhotblocks.so') {
        return 'libhotblocks.so';
    }
    return oldLocateFile ? oldLocateFile(path, prefix) : `${prefix}${path}`;
})(Module.locateFile);

Module.dynamicLibraries = [
    '/pack/libhotblocks.so',
];

Module.arguments = [
    '-nic', 'none',
    '-machine', 'virt',
    '-cpu', 'cortex-a53',
    '-nographic',
    '-m', '256M',
    '-accel', 'tcg,tb-size=500',
    '-icount', 'shift=3',
    '-d', 'plugin',
    '-plugin', 'file=/pack/libhotblocks.so,limit=4,wasm64-marker=true',
    '-kernel', 'pack/Image',
    '-initrd', 'pack/initramfs.cpio',
    '-append', 'earlycon console=ttyAMA0,115200 rdinit=/init loglevel=7',
];
