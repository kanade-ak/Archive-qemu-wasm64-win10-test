Module.locateFile = ((oldLocateFile) => (path, prefix) => {
    if (path === '/pack/libwasm64iconv.so') {
        return 'libwasm64iconv.so';
    }
    return oldLocateFile ? oldLocateFile(path, prefix) : `${prefix}${path}`;
})(Module.locateFile);

Module.dynamicLibraries = [
    '/pack/libwasm64iconv.so',
];

Module.arguments = [
    '-nographic', '-m', '512M',
    '-L', 'pack/',
    '-d', 'plugin',
    '-plugin', 'file=/pack/libwasm64iconv.so',
    '-nic', 'none',
    '-drive', 'if=virtio,format=raw,file=pack/rootfs.bin',
    '-kernel', 'pack/kernel.img',
    '-append', 'earlyprintk=ttyS0 console=ttyS0 root=/dev/vda loglevel=7',
];
